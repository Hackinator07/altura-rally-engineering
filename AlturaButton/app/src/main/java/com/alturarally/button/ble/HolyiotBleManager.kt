package com.alturarally.button.ble

import android.annotation.SuppressLint
import android.bluetooth.*
import android.bluetooth.le.BluetoothLeScanner
import android.bluetooth.le.ScanCallback
import android.bluetooth.le.ScanResult
import android.bluetooth.le.ScanSettings
import android.content.BroadcastReceiver
import android.content.Context
import android.content.Intent
import android.content.IntentFilter
import android.os.Build
import android.os.Handler
import android.os.Looper
import android.os.ParcelUuid
import androidx.core.content.ContextCompat
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.asStateFlow
import kotlinx.coroutines.flow.update
import java.util.concurrent.ConcurrentHashMap
import java.util.concurrent.ConcurrentLinkedQueue

data class ScannedBeacon(
    val address: String,
    val name: String,
    val rssi: Int,
    val batteryPercent: Int?,
    val isHolyiot: Boolean = false,
    val frame: BeaconFrame? = null,
    val eddystone: Boolean = false,
    val intervalStep: Int? = null,
    val txStep: Int? = null,
    /** v2.9.4: elapsed-time clock when this device was last heard, for the "not heard" note. */
    val lastSeenMs: Long = 0L
) {
    val frameMode: BeaconFrameMode? get() = if (eddystone && frame == null) BeaconFrameMode.EDDYSTONE else frame?.mode
}

enum class ConnectionState { DISCONNECTED, CONNECTING, AUTHENTICATING, READY }
enum class CommandResult { PENDING, OK, REJECTED, NO_ANSWER, NOT_SENT }

/** Why a connection ended without the user asking for it. */
data class BleError(val passwordRejected: Boolean, val message: String)

data class MonitorField(val label: String, val bytes: ByteArray, val changed: Set<Int>)
data class MonitorEvent(val timeMs: Long, val text: String)
data class MonitorState(
    val address: String,
    val name: String,
    val fields: List<MonitorField> = emptyList(),
    val lastSeenMs: Long = 0L,
    val rssi: Int? = null,
    val packetsPerSecond: Float = 0f,
    val changeCount: Int = 0,
    val differsNow: Boolean = false,
    val buttonKnown: Boolean = false,
    val pressed: Boolean = false,
    val pressCount: Int = 0,
    val events: List<MonitorEvent> = emptyList()
)

@SuppressLint("MissingPermission")
class HolyiotBleManager(private val context: Context) {
    companion object {
        const val UNKNOWN_NAME = "Unknown device"
        private const val LOGIN_TIMEOUT_MS = 6000L
        private const val COMMAND_TIMEOUT_MS = 4000L
        private const val MONITOR_GAP_MS = 1500L
        private const val PRESS_LOCKOUT_MS = 300L // same as the rally computer firmware (BTN_LOCKOUT_MS)
        // v2.9.4: a busy service park can put hundreds of adverts a second through here, and the list
        // was rebuilt and re-sorted on every one of them. A new device still shows at once; it is only
        // the refresh of ones already listed that waits.
        private const val LIST_REFRESH_MS = 250L
    }

    private val bluetoothManager = context.getSystemService(Context.BLUETOOTH_SERVICE) as BluetoothManager
    private val bluetoothAdapter: BluetoothAdapter? = bluetoothManager.adapter
    private val scanner: BluetoothLeScanner? get() = bluetoothAdapter?.bluetoothLeScanner
    private val mainHandler = Handler(Looper.getMainLooper())

    private val _scannedBeacons = MutableStateFlow<List<ScannedBeacon>>(emptyList())
    val scannedBeacons: StateFlow<List<ScannedBeacon>> = _scannedBeacons.asStateFlow()

    private val _isScanning = MutableStateFlow(false)
    val isScanning: StateFlow<Boolean> = _isScanning.asStateFlow()

    private val _connectionState = MutableStateFlow(ConnectionState.DISCONNECTED)
    val connectionState: StateFlow<ConnectionState> = _connectionState.asStateFlow()

    private val _connectedAddress = MutableStateFlow<String?>(null)
    val connectedAddress: StateFlow<String?> = _connectedAddress.asStateFlow()

    private val _batteryPercent = MutableStateFlow<Int?>(null)
    val batteryPercent: StateFlow<Int?> = _batteryPercent.asStateFlow()

    private val _logs = MutableStateFlow<List<String>>(emptyList())
    val logs: StateFlow<List<String>> = _logs.asStateFlow()

    /** Last answer of the beacon per command byte (cleared on every connect). */
    private val _results = MutableStateFlow<Map<Int, CommandResult>>(emptyMap())
    val results: StateFlow<Map<Int, CommandResult>> = _results.asStateFlow()

    private val _lastError = MutableStateFlow<BleError?>(null)
    val lastError: StateFlow<BleError?> = _lastError.asStateFlow()

    private val _monitor = MutableStateFlow<MonitorState?>(null)
    val monitor: StateFlow<MonitorState?> = _monitor.asStateFlow()

    /** Called on the main thread for every parsed answer of the beacon. */
    var onReply: ((BeaconReply) -> Unit)? = null

    /** Called on the main thread when a command got no answer (timeout, or the link dropped first). */
    var onNoAnswer: ((Int) -> Unit)? = null

    /** Called on the main thread when Android refused the write: nothing reached the beacon. */
    var onNotSent: ((Int) -> Unit)? = null

    /** Called on the main thread when scanning cannot work, with a message for the user. */
    var onScanProblem: ((String) -> Unit)? = null

    /**
     * v2.9.5: called on the main thread when a scan actually starts. A reason scanning could not work
     * - most often "Bluetooth is off" at launch - used to stay on the status card after the radio was
     * switched on and the scan was running, with the button listed and its bars live underneath it.
     */
    var onScanStarted: (() -> Unit)? = null

    @Volatile private var generation = 0 // bumped on every connect / disconnect; stale timeouts check it
    private val cmdSeq = ConcurrentHashMap<Int, Int>()

    private val beaconMap = LinkedHashMap<String, ScannedBeacon>()
    private var listDueAt = 0L
    private var listPostPending = false
    private val txQueue = ConcurrentLinkedQueue<ByteArray>()
    private var isWriting = false
    private var pendingPasswordHex: String = HolyiotProtocol.DEFAULT_PASSWORD_HEX
    private var gatt: BluetoothGatt? = null
    private var rxCharacteristic: BluetoothGattCharacteristic? = null
    private var txCharacteristic: BluetoothGattCharacteristic? = null

    private var monitorAddress: String? = null
    private val monBaseline = LinkedHashMap<String, ByteArray>()
    private val monTimes = ArrayDeque<Long>()
    private var monLastDiff = ""
    private var monLastSeen = 0L
    private var monChanges = 0
    private var monEvents = listOf<MonitorEvent>()
    private var monButtonKnown = false
    private var monPressed = false
    private var monPressCount = 0
    private var monLastPressMs = 0L

    private val loginTimeout = Runnable {
        if (_connectionState.value == ConnectionState.AUTHENTICATING || _connectionState.value == ConnectionState.CONNECTING) {
            teardown(BleError(false, "The button did not answer. Move closer and try again."))
        }
    }

    private fun log(msg: String) { _logs.update { (it + msg).takeLast(120) } }

    /** Bluetooth switched off under us: Android gives the scan no callback for that, so watch the adapter state. */
    private val btStateReceiver = object : BroadcastReceiver() {
        override fun onReceive(c: Context?, intent: Intent?) {
            val state = intent?.getIntExtra(BluetoothAdapter.EXTRA_STATE, BluetoothAdapter.ERROR) ?: return
            if (state != BluetoothAdapter.STATE_TURNING_OFF && state != BluetoothAdapter.STATE_OFF) return
            if (_isScanning.value) {
                _isScanning.value = false
                scanProblem("Bluetooth was turned off. Turn it on, then scan again.")
            }
            if (_connectionState.value != ConnectionState.DISCONNECTED) teardown(BleError(false, "Bluetooth was turned off"))
        }
    }

    init {
        ContextCompat.registerReceiver(
            context, btStateReceiver, IntentFilter(BluetoothAdapter.ACTION_STATE_CHANGED), ContextCompat.RECEIVER_NOT_EXPORTED
        )
    }

    /** Call when the owner goes away for good. */
    fun release() {
        try { context.unregisterReceiver(btStateReceiver) } catch (e: IllegalArgumentException) { /* not registered */ }
    }

    fun clearError() { _lastError.value = null }

    /** True when the phone's Bluetooth radio is switched on. */
    fun isBluetoothOn(): Boolean = bluetoothAdapter?.isEnabled == true

    // ------------------------------------------------------------------ scanning

    fun startScan(clearList: Boolean = true) {
        val s = scanner
        if (bluetoothAdapter?.isEnabled != true || s == null) {
            scanProblem("Bluetooth is off. Turn it on, then scan again."); return
        }
        if (_isScanning.value) return
        if (!locationEnabled()) scanProblem("Location is turned off on this phone. Android only shows beacons while Location is on.")
        if (clearList) {
            beaconMap.clear()
            _scannedBeacons.value = emptyList()
        }
        try {
            val settings = ScanSettings.Builder().setScanMode(ScanSettings.SCAN_MODE_LOW_LATENCY).build()
            s.startScan(null, settings, scanCallback)
            _isScanning.value = true
            log("Scanning...")
            mainHandler.post { onScanStarted?.invoke() }
        } catch (e: SecurityException) {
            scanProblem("Bluetooth permission is missing. Allow it for this app, then scan again.")
        }
    }

    private fun scanProblem(message: String) {
        log(message)
        mainHandler.post { onScanProblem?.invoke(message) }
    }

    private fun locationEnabled(): Boolean {
        val lm = context.getSystemService(Context.LOCATION_SERVICE) as? android.location.LocationManager ?: return true
        return try {
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.P) lm.isLocationEnabled
            else lm.isProviderEnabled(android.location.LocationManager.GPS_PROVIDER) ||
                lm.isProviderEnabled(android.location.LocationManager.NETWORK_PROVIDER)
        } catch (e: Exception) { true }
    }

    fun stopScan() {
        if (_isScanning.value) {
            try { scanner?.stopScan(scanCallback) } catch (e: SecurityException) { /* permission revoked */ }
            _isScanning.value = false
            log("Scan stopped")
        }
    }

    private val scanCallback = object : ScanCallback() {
        override fun onScanResult(callbackType: Int, result: ScanResult) = handleScanResult(result)
        override fun onBatchScanResults(results: List<ScanResult>) = results.forEach(::handleScanResult)
        override fun onScanFailed(errorCode: Int) {
            _isScanning.value = false
            scanProblem("Scan failed (code $errorCode). Wait a few seconds and try again.")
        }
    }

    private fun handleScanResult(result: ScanResult) {
        val address = result.device?.address ?: return
        val record = result.scanRecord
        val prev = beaconMap[address]
        // v2.6.5: the Complete Local Name is advertised padded to 12 bytes with 00, and Android hands
        // those NULs back inside the String. Left in, the config screen's own Name value failed its own
        // validator ("plain letters only") the moment the dialog opened, with Send dead.
        val advertised = record?.deviceName?.replace("\u0000", "")?.trim()?.takeIf { it.isNotEmpty() }
        val name = advertised ?: prev?.name ?: UNKNOWN_NAME
        val status = HolyiotProtocol.parseStatus5242(record?.getServiceData(ParcelUuid(HolyiotProtocol.HOLYIOT_SERVICE_DATA_UUID)))

        var frame = prev?.frame
        record?.manufacturerSpecificData?.let { msd ->
            for (i in 0 until msd.size()) {
                HolyiotProtocol.parseBeaconFrame(msd.keyAt(i), msd.valueAt(i))?.let { frame = it }
            }
        }
        val eddystone = prev?.eddystone == true ||
            record?.serviceUuids?.contains(ParcelUuid(HolyiotProtocol.EDDYSTONE_SERVICE_UUID)) == true
        val isHolyiot = prev?.isHolyiot == true || status != null || name.startsWith("holy", ignoreCase = true)

        beaconMap[address] = ScannedBeacon(
            address = address,
            lastSeenMs = android.os.SystemClock.elapsedRealtime(),
            name = name,
            rssi = result.rssi,
            batteryPercent = status?.batteryPercent ?: prev?.batteryPercent,
            isHolyiot = isHolyiot,
            frame = frame,
            eddystone = eddystone,
            intervalStep = status?.intervalStep ?: prev?.intervalStep,
            txStep = status?.txStep ?: prev?.txStep
        )
        publishList(isNew = prev == null)
        if (address == monitorAddress) handleMonitorPacket(result)
    }

    /**
     * Stable order (first heard first, Holyiot beacons on top) so cards do not swap places under a
     * finger. A device heard for the first time is published at once; the rest are coalesced.
     */
    private fun publishList(isNew: Boolean) {
        val now = android.os.SystemClock.elapsedRealtime()
        if (isNew || now >= listDueAt) {
            listDueAt = now + LIST_REFRESH_MS
            _scannedBeacons.value = beaconMap.values.sortedByDescending { it.isHolyiot }
            return
        }
        if (listPostPending) return
        listPostPending = true
        mainHandler.postDelayed({
            listPostPending = false
            listDueAt = android.os.SystemClock.elapsedRealtime() + LIST_REFRESH_MS
            _scannedBeacons.value = beaconMap.values.sortedByDescending { it.isHolyiot }
        }, listDueAt - now)
    }

    // ------------------------------------------------------------------ button test (broadcast monitor)

    fun startMonitor(address: String, name: String) {
        monitorAddress = address
        resetMonitorState()
        _monitor.value = MonitorState(address, name)
        startScan(clearList = false)
    }

    fun resetMonitorBaseline() {
        val m = _monitor.value ?: return
        resetMonitorState()
        _monitor.value = MonitorState(m.address, m.name)
    }

    fun stopMonitor() {
        monitorAddress = null
        _monitor.value = null
    }

    private fun resetMonitorState() {
        monBaseline.clear(); monTimes.clear()
        monLastDiff = ""; monLastSeen = 0L; monChanges = 0; monEvents = emptyList()
        monButtonKnown = false; monPressed = false; monPressCount = 0; monLastPressMs = 0L
    }

    private fun addMonitorEvent(now: Long, text: String) { monEvents = (monEvents + MonitorEvent(now, text)).takeLast(40) }

    private fun adLabel(type: Int): String = when (type) {
        0x01 -> "Flags"
        0x09, 0x08 -> "Name"
        0x16 -> "Service data"
        0xFF -> "Manufacturer data"
        else -> "Type 0x%02X".format(type)
    }

    /** Splits a raw advert (+ scan response) into its AD structures, keyed by type and occurrence. */
    private fun parseAdStructures(raw: ByteArray): LinkedHashMap<String, ByteArray> {
        val out = LinkedHashMap<String, ByteArray>()
        val counts = HashMap<Int, Int>()
        var i = 0
        while (i < raw.size) {
            val len = raw[i].toInt() and 0xFF
            if (len == 0 || i + 1 + len > raw.size) break
            val type = raw[i + 1].toInt() and 0xFF
            val n = counts[type] ?: 0
            counts[type] = n + 1
            var data = raw.copyOfRange(i + 2, i + 1 + len)
            var base = adLabel(type)
            if (type == 0x16 && data.size >= 2) {
                // Drop the 16-bit UUID so byte numbers match the rally computer firmware (button pair at 10 / 11).
                base = "Service data %02X%02X".format(data[1].toInt() and 0xFF, data[0].toInt() and 0xFF)
                data = data.copyOfRange(2, data.size)
            }
            val label = base + if (n > 0) " ${n + 1}" else ""
            out[label] = data
            i += 1 + len
        }
        return out
    }

    private fun hexOrNone(b: Byte?): String = if (b == null) "--" else "%02X".format(b.toInt() and 0xFF)

    private fun handleMonitorPacket(result: ScanResult) {
        val current = _monitor.value ?: return
        val raw = result.scanRecord?.bytes ?: return
        val now = System.currentTimeMillis()
        if (monLastSeen != 0L && now - monLastSeen > MONITOR_GAP_MS) {
            addMonitorEvent(now, "Broadcast resumed after %.1f s of silence".format(java.util.Locale.US, (now - monLastSeen) / 1000f))
        }
        monLastSeen = now
        monTimes.addLast(now)
        while (monTimes.isNotEmpty() && monTimes.first() < now - 2000L) monTimes.removeFirst()

        // Press detection exactly as the rally computer does it: 06 01 in the 0x5242 service data, rising edge, one per 300 ms.
        val button = HolyiotProtocol.parseButtonPressed(
            result.scanRecord?.getServiceData(ParcelUuid(HolyiotProtocol.HOLYIOT_SERVICE_DATA_UUID))
        )
        if (button != null) {
            val wasKnown = monButtonKnown
            monButtonKnown = true
            if (button && wasKnown && !monPressed && now - monLastPressMs >= PRESS_LOCKOUT_MS) {
                monPressCount++
                monLastPressMs = now
                addMonitorEvent(now, "PRESS $monPressCount")
            }
            monPressed = button
        }

        val fields = ArrayList<MonitorField>()
        val diffs = ArrayList<String>()
        for ((label, data) in parseAdStructures(raw)) {
            val base = monBaseline[label]
            if (base == null) {
                // First time this part is seen (the scan response can arrive later than the advert): it becomes baseline.
                monBaseline[label] = data
                fields += MonitorField(label, data, emptySet())
                continue
            }
            val changed = HashSet<Int>()
            for (j in 0 until maxOf(base.size, data.size)) {
                val a = base.getOrNull(j)
                val b = data.getOrNull(j)
                if (a != b) {
                    changed += j
                    diffs += "$label byte $j: ${hexOrNone(a)} > ${hexOrNone(b)}"
                }
            }
            fields += MonitorField(label, data, changed)
        }
        val diff = diffs.joinToString("; ")
        if (diff != monLastDiff) {
            if (diff.isEmpty()) {
                addMonitorEvent(now, "Back to baseline")
            } else {
                if (monLastDiff.isEmpty()) monChanges++
                addMonitorEvent(now, diff)
            }
            monLastDiff = diff
        }
        _monitor.value = current.copy(
            fields = fields,
            lastSeenMs = now,
            rssi = result.rssi,
            packetsPerSecond = monTimes.size / 2f,
            changeCount = monChanges,
            differsNow = diff.isNotEmpty(),
            buttonKnown = monButtonKnown,
            pressed = monPressed,
            pressCount = monPressCount,
            events = monEvents
        )
    }

    // ------------------------------------------------------------------ connection

    fun connect(address: String, passwordHex: String, initialBattery: Int?) {
        stopScan()
        teardown(null)
        val device = bluetoothAdapter?.getRemoteDevice(address) ?: return
        pendingPasswordHex = passwordHex.ifBlank { HolyiotProtocol.DEFAULT_PASSWORD_HEX }
        _lastError.value = null
        _results.value = emptyMap()
        _batteryPercent.value = initialBattery
        _connectedAddress.value = address
        _connectionState.value = ConnectionState.CONNECTING
        log("Connecting to $address...")
        mainHandler.postDelayed(loginTimeout, LOGIN_TIMEOUT_MS * 2)
        gatt = device.connectGatt(context, false, gattCallback, BluetoothDevice.TRANSPORT_LE)
    }

    /** User-requested disconnect. The beacon applies new settings when the link drops. */
    fun disconnect() = teardown(null)

    private fun teardown(error: BleError?) {
        mainHandler.removeCallbacks(loginTimeout)
        generation++
        txQueue.clear()
        isWriting = false
        val unanswered = _results.value.filterValues { it == CommandResult.PENDING }.keys.toList()
        if (unanswered.isNotEmpty()) {
            _results.update { m -> m.mapValues { if (it.value == CommandResult.PENDING) CommandResult.NO_ANSWER else it.value } }
            mainHandler.post { unanswered.forEach { onNoAnswer?.invoke(it) } }
        }
        _batteryPercent.value = null
        val g = gatt
        gatt = null; rxCharacteristic = null; txCharacteristic = null
        if (g != null) {
            log("Disconnecting...")
            try { g.disconnect(); g.close() } catch (e: SecurityException) { /* permission revoked */ }
        }
        _connectionState.value = ConnectionState.DISCONNECTED
        _connectedAddress.value = null
        if (error != null) {
            log(error.message)
            _lastError.value = error
        }
    }

    fun sendCommand(cmd: Int, data: ByteArray? = null, label: String? = null) {
        if (_connectionState.value == ConnectionState.DISCONNECTED) { log("Not connected"); return }
        if (cmd != 0x00 && _connectionState.value != ConnectionState.READY) { log("Not logged in yet"); return }
        val pkt = HolyiotProtocol.buildCommand(cmd, data)
        log("TX (${label ?: "0x%02X".format(cmd)}): ${pkt.joinToString(" ") { "%02X".format(it.toInt() and 0xFF) }}")
        _results.update { it + (cmd to CommandResult.PENDING) }
        val seq = (cmdSeq[cmd] ?: 0) + 1
        cmdSeq[cmd] = seq
        val gen = generation
        mainHandler.postDelayed({
            if (gen == generation && cmdSeq[cmd] == seq && _results.value[cmd] == CommandResult.PENDING) {
                _results.update { it + (cmd to CommandResult.NO_ANSWER) }
                log("No answer to 0x%02X".format(cmd))
                onNoAnswer?.invoke(cmd)
            }
        }, COMMAND_TIMEOUT_MS)
        txQueue.add(pkt)
        drainQueue()
    }

    fun readBattery() = sendCommand(0x16, null, "battery 0x16")

    @Synchronized
    private fun drainQueue() {
        val g = gatt ?: return; val rx = rxCharacteristic ?: return
        if (isWriting) return
        val next = txQueue.poll() ?: return
        isWriting = true
        val accepted = try {
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU) {
                g.writeCharacteristic(rx, next, BluetoothGattCharacteristic.WRITE_TYPE_NO_RESPONSE) == BluetoothStatusCodes.SUCCESS
            } else {
                @Suppress("DEPRECATION") rx.writeType = BluetoothGattCharacteristic.WRITE_TYPE_NO_RESPONSE
                @Suppress("DEPRECATION") rx.value = next
                @Suppress("DEPRECATION") g.writeCharacteristic(rx)
            }
        } catch (e: SecurityException) { false }
        if (!accepted) {
            // Android refused the write: nothing reached the beacon. Say so and keep the queue moving.
            isWriting = false
            val cmd = next[1].toInt() and 0xFF
            _results.update { it + (cmd to CommandResult.NOT_SENT) }
            log("Android refused the write of 0x%02X".format(cmd))
            mainHandler.post { onNotSent?.invoke(cmd) }
            mainHandler.postDelayed({ drainQueue() }, 150)
        }
    }

    private val gattCallback = object : BluetoothGattCallback() {
        override fun onConnectionStateChange(gatt: BluetoothGatt, status: Int, newState: Int) {
            if (gatt !== this@HolyiotBleManager.gatt) return // stale callback of a connection we already closed
            if (status != BluetoothGatt.GATT_SUCCESS) {
                teardown(BleError(false, connectionFailure(status)))
                return
            }
            if (newState == BluetoothProfile.STATE_CONNECTED) gatt.discoverServices()
            else if (newState == BluetoothProfile.STATE_DISCONNECTED) teardown(BleError(false, "The button disconnected"))
        }

        override fun onServicesDiscovered(gatt: BluetoothGatt, status: Int) {
            if (gatt !== this@HolyiotBleManager.gatt) return
            val nus = gatt.getService(HolyiotProtocol.NUS_SERVICE_UUID)
            if (status != BluetoothGatt.GATT_SUCCESS || nus == null) {
                teardown(BleError(false, "This device does not offer the Holyiot configuration service"))
                return
            }
            rxCharacteristic = nus.getCharacteristic(HolyiotProtocol.NUS_RX_UUID)
            txCharacteristic = nus.getCharacteristic(HolyiotProtocol.NUS_TX_UUID)
            val tx = txCharacteristic ?: run {
                teardown(BleError(false, "This device does not offer the Holyiot configuration service")); return
            }
            gatt.setCharacteristicNotification(tx, true)
            val cccd = tx.getDescriptor(HolyiotProtocol.CCCD_UUID)
            if (cccd != null) {
                if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU) {
                    gatt.writeDescriptor(cccd, BluetoothGattDescriptor.ENABLE_NOTIFICATION_VALUE)
                } else {
                    @Suppress("DEPRECATION") cccd.value = BluetoothGattDescriptor.ENABLE_NOTIFICATION_VALUE
                    @Suppress("DEPRECATION") gatt.writeDescriptor(cccd)
                }
            } else authenticateWithPassword()
        }

        override fun onDescriptorWrite(gatt: BluetoothGatt, descriptor: BluetoothGattDescriptor, status: Int) {
            if (gatt !== this@HolyiotBleManager.gatt) return
            if (descriptor.uuid == HolyiotProtocol.CCCD_UUID && status == BluetoothGatt.GATT_SUCCESS) authenticateWithPassword()
            else teardown(BleError(false, "Could not enable notifications on the button"))
        }

        override fun onCharacteristicWrite(gatt: BluetoothGatt, characteristic: BluetoothGattCharacteristic, status: Int) {
            if (gatt !== this@HolyiotBleManager.gatt) return
            isWriting = false; drainQueue()
        }

        @Deprecated("Deprecated in Android 13+")
        override fun onCharacteristicChanged(gatt: BluetoothGatt, characteristic: BluetoothGattCharacteristic) {
            if (gatt !== this@HolyiotBleManager.gatt) return
            @Suppress("DEPRECATION") characteristic.value?.let(::handleNotifyBytes)
        }

        override fun onCharacteristicChanged(gatt: BluetoothGatt, characteristic: BluetoothGattCharacteristic, value: ByteArray) {
            if (gatt !== this@HolyiotBleManager.gatt) return
            handleNotifyBytes(value)
        }
    }

    /**
     * v2.9.4: what a GATT status means, in words. "status 133" is the one Android gives for almost
     * every failed connection, and it was printed raw.
     */
    private fun connectionFailure(status: Int): String = when (status) {
        133, 62, 147 -> "Could not connect. Move closer, press the button once to wake it, and try again."
        8 -> "The button went out of range."
        19 -> "The button closed the connection."
        22 -> "The phone closed the connection. Try again."
        else -> "Connection failed or lost (status $status)."
    }

    private fun authenticateWithPassword() {
        val pw = HolyiotProtocol.packHexDigits(pendingPasswordHex) ?: run {
            teardown(BleError(true, "That password is not valid hex")); return
        }
        _connectionState.value = ConnectionState.AUTHENTICATING
        mainHandler.removeCallbacks(loginTimeout)
        mainHandler.postDelayed(loginTimeout, LOGIN_TIMEOUT_MS)
        sendCommand(0x00, pw, "login 0x00")
    }

    private fun handleNotifyBytes(bytes: ByteArray) {
        log("RX: ${bytes.joinToString(" ") { "%02X".format(it.toInt() and 0xFF) }}")
        val reply = HolyiotProtocol.parseReply(bytes) ?: return
        if (reply.cmd == HolyiotProtocol.CMD_BUTTON_EVENT) {
            // Not an answer to anything we sent: the beacon reports its button while connected.
            mainHandler.post { onReply?.invoke(reply) }
            return
        }
        _results.update { it + (reply.cmd to if (reply.isOk) CommandResult.OK else CommandResult.REJECTED) }
        if (reply.cmd == 0x00) {
            mainHandler.removeCallbacks(loginTimeout)
            if (reply.isOk) {
                _connectionState.value = ConnectionState.READY
                readBattery()
            } else {
                mainHandler.post { teardown(BleError(true, "The button rejected that password")) }
                return
            }
        } else if (reply.cmd == 0x16 && reply.isOk) {
            HolyiotProtocol.parseBatteryFromCommand16(reply)?.let { _batteryPercent.value = it; log("Battery: $it%") }
        }
        mainHandler.post { onReply?.invoke(reply) }
    }
}
