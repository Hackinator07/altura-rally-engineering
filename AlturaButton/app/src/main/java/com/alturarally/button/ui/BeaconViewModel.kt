package com.alturarally.button.ui

import android.app.Application
import android.content.Context
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableFloatStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import androidx.lifecycle.AndroidViewModel
import com.alturarally.button.ble.BeaconFrameMode
import com.alturarally.button.ble.BeaconReply
import com.alturarally.button.ble.BleError
import com.alturarally.button.ble.CommandResult
import com.alturarally.button.ble.ConnectionState
import com.alturarally.button.ble.HolyiotBleManager
import com.alturarally.button.ble.HolyiotProtocol
import com.alturarally.button.ble.ScannedBeacon

enum class Screen { SCANNER, CONFIG, MONITOR, RALLY, CALC }

/** How the app chooses light or dark: follow the phone, or forced. */
enum class ThemeMode { SYSTEM, DARK, LIGHT }

/** A question the user must answer before a risky command is sent. */
class ConfirmRequest(
    val title: String, val text: String, val confirmLabel: String,
    val onConfirm: () -> Unit, val onCancel: () -> Unit = {}, val danger: Boolean = true,
    // v2.6.2: pending edits as aligned old -> new rows rather than bullets inside `text`, and the
    // amber note for the settings this dialog deliberately does not send.
    val rows: List<ChangeRow> = emptyList(),
    val caution: String? = null,
    val cancelLabel: String = "Cancel"
)

/** One pending edit in a confirmation: what it is, what the button holds, what it would become. */
class ChangeRow(val label: String, val from: String, val to: String)

/** Something the user is told once and dismisses. */
class InfoDialog(val title: String, val text: String)

private const val APPLY_TIMEOUT_MS = 6_000L

private const val BACKGROUND_DISCONNECT_MS = 30_000L

/** v2.9.2: how long the unit's Wi-Fi is kept after the Unit tab was last on screen. */
private const val UNIT_LINK_IDLE_MS = 5 * 60_000L

class BeaconViewModel(application: Application) : AndroidViewModel(application) {
    val bleManager = HolyiotBleManager(application.applicationContext)
    private val prefs = application.getSharedPreferences("beacon_passwords", Context.MODE_PRIVATE)
    private val settings = application.getSharedPreferences("settings", Context.MODE_PRIVATE)

    var themeMode by mutableStateOf(
        runCatching { ThemeMode.valueOf(settings.getString("theme", ThemeMode.SYSTEM.name)!!) }
            .getOrDefault(ThemeMode.SYSTEM)
    )

    /** Picks a theme directly, from the labelled choice in About. */
    fun setTheme(mode: ThemeMode) {
        themeMode = mode
        settings.edit().putString("theme", themeMode.name).apply()
    }

    /** Cycles follow-the-phone, always dark, always light. */
    fun cycleTheme() {
        themeMode = when (themeMode) {
            ThemeMode.SYSTEM -> ThemeMode.DARK
            ThemeMode.DARK -> ThemeMode.LIGHT
            ThemeMode.LIGHT -> ThemeMode.SYSTEM
        }
        settings.edit().putString("theme", themeMode.name).apply()
    }

    var screen by mutableStateOf(Screen.SCANNER)

    /** The rally computer screen registers its reload here while it is open, for the app bar's Reload button. */
    var rallyReload: (() -> Unit)? = null

    /**
     * v2.9.2: the app's connection to the unit's hotspot lives here, not in the Unit tab's own
     * screen. That screen used to give the network back the moment it closed, which was right
     * when it was a place you went to and came back from. With a bottom bar it is one tap from
     * the calculator, and every return meant Connect and a several-second join.
     */
    val unitLink = UnitLink(application)

    /** Gives the unit's network back once the Unit tab has been off screen for a while. */
    private val unitRelease = Runnable {
        if (screen != Screen.RALLY || !appVisible) {
            unitLink.leave()
            unitLink.releaseInternet()
        }
    }

    private val onButtonTab: Boolean
        get() = screen == Screen.SCANNER || screen == Screen.CONFIG || screen == Screen.MONITOR

    /**
     * v2.9.2: a connection ending closes the config screen or the button test behind it. It no
     * longer moves someone who is on the Unit tab or in the calculator: each of these used to set
     * the screen outright, which was harmless before the bottom bar and a yank after it.
     */
    private fun leaveButtonScreens() {
        if (screen == Screen.CONFIG || screen == Screen.MONITOR) screen = Screen.SCANNER
    }

    /** The bottom bar and the back gesture: the one way the app moves between its three tabs. */
    fun selectTab(target: Screen) {
        // v2.9.3: the unit's page is torn down when its tab closes, which cancels a firmware upload
        // without a word, and the bottom bar is one mis-tap from it.
        if (screen == Screen.RALLY && target != Screen.RALLY && unitFilePicked) {
            confirmRequest = ConfirmRequest(
                title = "Leave the Unit tab?",
                text = "A firmware file was chosen on this page. If its upload is still running, leaving " +
                    "cancels it and the unit keeps the firmware it has.",
                confirmLabel = "Leave",
                cancelLabel = "Stay",
                danger = false,
                onConfirm = { unitFilePicked = false; selectTab(target) }
            )
            return
        }
        if (screen == Screen.MONITOR) closeMonitor()
        // A full-rate scan left running behind another tab only drains the phone.
        if (target != Screen.SCANNER) bleManager.stopScan()
        handler.removeCallbacks(unitRelease)
        if (screen == Screen.RALLY && target != Screen.RALLY) handler.postDelayed(unitRelease, UNIT_LINK_IDLE_MS)
        screen = target
    }

    // ------------------------------------------------------------------ time calculator
    /** v2.8.1: history, presets and the sign settings outlive the process; the display does not. */
    private val calcPrefs = application.getSharedPreferences("time_calc", Context.MODE_PRIVATE)

    /** v2.8.0: held here, not in the pane, so leaving the screen does not clear the display. */
    var calc by mutableStateOf(
        CalcState(
            mulGlyph = calcPrefs.getString("mul", TimeCalc.MUL_ASCII) ?: TimeCalc.MUL_ASCII,
            divGlyph = calcPrefs.getString("div", TimeCalc.DIV_ASCII) ?: TimeCalc.DIV_ASCII
        )
    )

    /** v2.8.1: finished sums, newest first, capped at twenty as the reference app caps them. */
    var calcHistory by mutableStateOf(decodeCalcHistory(calcPrefs.getString("history", "") ?: ""))

    /** v2.8.1: the twenty preset slots, in minutes. */
    var calcPresets by mutableStateOf(
        calcPrefs.getString("presets", null)
            ?.split(',')?.mapNotNull { it.trim().toIntOrNull() }
            ?.takeIf { it.size == TimeCalc.DEFAULT_PRESETS.size }
            ?: TimeCalc.DEFAULT_PRESETS
    )

    /** v2.8.1: whether a preset tap adds or takes off. Not worth keeping between sessions. */
    var calcPresetAdds by mutableStateOf(true)

    fun calcDigit(d: Char) { calc = TimeCalc.digit(calc, d) }
    fun calcDoubleZero() { calc = TimeCalc.doubleZero(calc) }
    fun calcOperator(op: Char) { calc = TimeCalc.operator(calc, op) }
    fun calcClearEntry() { calc = TimeCalc.clearEntry(calc) }
    fun calcAllClear() { calc = TimeCalc.allClear(calc) }
    fun calcBackspace() { calc = TimeCalc.backspace(calc) }
    fun calcShiftDay(hours: Int) { calc = TimeCalc.shiftDay(calc, hours) }
    fun calcNow(secondsOfDay: Long) { calc = TimeCalc.setNow(calc, secondsOfDay) }
    fun calcSetMode(mode: TimeMode) { calc = TimeCalc.setMode(calc, mode) }
    fun calcMemoryAdd() { calc = TimeCalc.memoryAdd(calc) }
    fun calcMemorySubtract() { calc = TimeCalc.memorySubtract(calc) }
    fun calcMemoryClear() { calc = TimeCalc.memoryClear(calc) }
    fun calcMemoryRecall() { calc = TimeCalc.memoryRecall(calc) }
    fun calcRecall(h: CalcHistory) { calc = TimeCalc.recall(calc, h) }

    /** The parts of the sum are read before it is worked out, because = clears them. */
    fun calcEquals() {
        val parts = TimeCalc.pendingParts(calc)
        val after = TimeCalc.evaluate(calc)
        if (parts != null && !after.fault) {
            val entry = CalcHistory(
                expr = "${parts.first} ${parts.second} ${parts.third}",
                result = TimeCalc.format(after.value, after.mode),
                seconds = after.value,
                hms = after.mode == TimeMode.HMS
            )
            calcHistory = (listOf(entry) + calcHistory).take(TimeCalc.HISTORY_MAX)
            saveCalcHistory()
        }
        calc = after
    }

    fun calcApplyPreset(minutes: Int) {
        calc = TimeCalc.applyPreset(calc, if (calcPresetAdds) minutes else -minutes)
    }

    fun calcSetPresets(values: List<Int>) {
        calcPresets = values
        calcPrefs.edit().putString("presets", values.joinToString(",")).apply()
    }

    fun calcSetSigns(mul: String, div: String) {
        calc = TimeCalc.setSigns(calc, mul, div)
        calcPrefs.edit().putString("mul", mul).putString("div", div).apply()
    }

    /** Called with the rows that survive a Delete, so one write covers any selection. */
    fun calcKeepHistory(keep: List<CalcHistory>) {
        calcHistory = keep
        saveCalcHistory()
    }

    private fun saveCalcHistory() {
        calcPrefs.edit().putString("history", encodeCalcHistory(calcHistory)).apply()
    }

    var showAllDevices by mutableStateOf(false)
    var scanFilter by mutableStateOf("")
    var statusMessage by mutableStateOf("Scan and connect to your Altura Button")
    var confirmRequest by mutableStateOf<ConfirmRequest?>(null)
    var infoDialog by mutableStateOf<InfoDialog?>(null)

    /** True while "Apply and disconnect" is sending unsent edits and waiting for the beacon's answers. */
    var applying by mutableStateOf(false)
    private var applyCmds: List<Int> = emptyList()

    /** One setting changed during this connection: what it was, what it was set to. Keyed by command byte. */
    private class Change(val label: String, val from: String, var to: String)
    private val sessionChanges = LinkedHashMap<Int, Change>()

    /** Per command byte: the value the beacon was last given, or that was read from its broadcast on connect. */
    private val sentValues = HashMap<Int, String>()

    // Password prompt shown before every connection
    var promptBeacon by mutableStateOf<ScannedBeacon?>(null)
    var promptPassword by mutableStateOf("")
    var promptError by mutableStateOf<String?>(null)
    var promptHint by mutableStateOf<String?>(null)
    var resumeScanOnStart = false
    private var lastBeacon: ScannedBeacon? = null

    // Beacon settings (filled from the beacon's own broadcast on connect)
    var frameMode by mutableStateOf(BeaconFrameMode.BEACON)
    var frameKnown by mutableStateOf(false)
    var majorText by mutableStateOf("")
    var minorText by mutableStateOf("")
    var nameText by mutableStateOf("")
    var macText by mutableStateOf("")
    var uuidText by mutableStateOf("")
    var rssi1mText by mutableStateOf("")
    var txPowerStep by mutableFloatStateOf(HolyiotProtocol.DEFAULT_TX_STEP.toFloat())
    var txKnown by mutableStateOf(false)
    private var txCommitted = HolyiotProtocol.DEFAULT_TX_STEP
    private var txBefore = HolyiotProtocol.DEFAULT_TX_STEP
    private var intervalCommitted = HolyiotProtocol.DEFAULT_INTERVAL_STEP
    private var intervalBefore = HolyiotProtocol.DEFAULT_INTERVAL_STEP
    var intervalStep by mutableFloatStateOf(HolyiotProtocol.DEFAULT_INTERVAL_STEP.toFloat())
    var intervalKnown by mutableStateOf(false)

    // v2.9.3: a setting that could not be read at connect shows a placeholder (step 6, 80 ms, Beacon).
    // Choosing that same value used to count as no edit, so it was never written - and Apply Altura
    // setup, which picks exactly those values, wrote nothing while saying the setup was ready. Once
    // the user has chosen a value for an unread setting it is pending whatever it is.
    private var txTouched by mutableStateOf(false)
    private var intervalTouched by mutableStateOf(false)
    private var frameTouched by mutableStateOf(false)

    /** The frame type buttons. */
    fun chooseFrameMode(mode: BeaconFrameMode) { frameMode = mode; frameTouched = true }

    /** v2.9.3: set while a firmware file picked on the unit's page may still be uploading. */
    var unitFilePicked by mutableStateOf(false)

    // Password change
    var currentPassword by mutableStateOf("")
    var newPasswordText by mutableStateOf("")
    var confirmPasswordText by mutableStateOf("")
    var passwordError by mutableStateOf<String?>(null)
    private var pendingNewPassword: String? = null
    private var pendingPasswordAddress: String? = null
    private var pendingNewMac: String? = null

    init {
        bleManager.onReply = ::handleReply
        bleManager.onNoAnswer = ::handleNoAnswer
        bleManager.onNotSent = ::handleNotSent
        bleManager.onScanProblem = { statusMessage = it }
        // v2.9.5: a scan that works clears whatever said it could not.
        bleManager.onScanStarted = {
            if (bleManager.connectionState.value == ConnectionState.DISCONNECTED) {
                statusMessage = "Scan and connect to your Altura Button"
            }
        }
    }

    override fun onCleared() {
        handler.removeCallbacks(backgroundDisconnect)
        handler.removeCallbacks(unitRelease)
        unitLink.leave()
        unitLink.releaseInternet()
        bleManager.disconnect()
        bleManager.stopScan()
        bleManager.release()
    }

    private val handler = android.os.Handler(android.os.Looper.getMainLooper())

    /** A connected beacon does not broadcast, so the rally computer cannot hear the button. Do not hold it in the background. */
    private val backgroundDisconnect = Runnable {
        if (bleManager.connectionState.value != ConnectionState.DISCONNECTED) {
            // A question asked over this connection dies with it: confirming it later would send into a dead link.
            confirmRequest?.let { confirmRequest = null; it.onCancel() }
            val summary = endSummary(stagedRows())
            bleManager.disconnect()
            leaveButtonScreens()
            statusMessage = "Disconnected while the app was in the background, so the button can broadcast again."
            infoDialog = InfoDialog("Disconnected in the background", summary)
        }
    }

    /** True between onAppStart and onAppStop: the app is on screen, so starting a scan is fine. */
    private var appVisible = true

    /** The app left the screen: stop the full-rate scan so it does not drain the phone. */
    fun onAppStop() {
        appVisible = false
        // v2.9.4: the five-minute release is scheduled on leaving the Unit tab, so an app left sitting
        // on that tab kept its request for mobile data registered until it closed.
        handler.removeCallbacks(unitRelease)
        handler.postDelayed(unitRelease, UNIT_LINK_IDLE_MS)
        resumeScanOnStart = bleManager.isScanning.value
        bleManager.stopScan()
        if (bleManager.connectionState.value != ConnectionState.DISCONNECTED) {
            handler.postDelayed(backgroundDisconnect, BACKGROUND_DISCONNECT_MS)
        }
    }
    fun onAppStart() {
        appVisible = true
        handler.removeCallbacks(backgroundDisconnect)
        if (screen == Screen.RALLY) handler.removeCallbacks(unitRelease)
        if (resumeScanOnStart) { resumeScanOnStart = false; bleManager.startScan(clearList = false) }
    }

    // A password change that got no answer: the beacon may or may not have taken it. Kept until a login settles it.
    private fun unconfirmedKey(address: String) = address.uppercase() + "/unconfirmed"
    private fun unconfirmedPassword(address: String): String? = prefs.getString(unconfirmedKey(address), null)
    private fun unconfirmedHint(address: String): String? = unconfirmedPassword(address)?.let {
        "A password change to $it got no answer last time. If the password above is rejected, try $it."
    }

    private fun savedPassword(address: String): String? = prefs.getString(address.uppercase(), null)
    private fun savePassword(address: String, password: String) {
        prefs.edit().putString(address.uppercase(), HolyiotProtocol.cleanPassword(password)).apply()
    }

    // ------------------------------------------------------------------ connect / login

    /** v2.9.4: raised when a connect is asked for with the radio off; the activity shows the prompt. */
    var bluetoothPrompt by mutableStateOf(false)

    fun requestConnect(beacon: ScannedBeacon) {
        // v2.9.4: with the radio off the connect used to sit for twelve seconds and then say
        // "The button did not answer. Move closer and try again."
        if (!bleManager.isBluetoothOn()) {
            statusMessage = "Bluetooth is off. Turn it on to connect."
            bluetoothPrompt = true
            return
        }
        promptBeacon = beacon
        promptPassword = savedPassword(beacon.address) ?: HolyiotProtocol.DEFAULT_PASSWORD_HEX
        promptError = null
        promptHint = unconfirmedHint(beacon.address)
    }

    fun cancelConnect() { promptBeacon = null; promptError = null; promptHint = null }

    fun confirmConnect() {
        val beacon = promptBeacon ?: return
        HolyiotProtocol.loginPasswordError(promptPassword)?.let { promptError = it; return }
        val pw = HolyiotProtocol.cleanPassword(promptPassword)
        lastBeacon = beacon
        currentPassword = pw
        pendingNewMac = null // a MAC change belongs to the connection it was made in
        promptBeacon = null
        promptError = null
        loadFromBroadcast(beacon)
        newPasswordText = ""; confirmPasswordText = ""; passwordError = null
        // The status card names the state on its own line; this said it a second time.
        statusMessage = ""
        screen = Screen.CONFIG
        bleManager.connect(beacon.address, pw, beacon.batteryPercent)
    }

    /** Fills the fields with what the beacon itself broadcasts, so the screen shows its real settings. */
    private fun loadFromBroadcast(b: ScannedBeacon) {
        macText = b.address
        nameText = if (b.name == HolyiotBleManager.UNKNOWN_NAME) "" else b.name
        val f = b.frame
        uuidText = f?.uuidHex ?: ""
        majorText = f?.major?.toString() ?: ""
        minorText = f?.minor?.toString() ?: ""
        rssi1mText = f?.measuredPower?.toString() ?: ""
        frameKnown = b.frameMode != null
        frameMode = b.frameMode ?: BeaconFrameMode.BEACON
        txKnown = b.txStep != null
        txCommitted = b.txStep ?: HolyiotProtocol.DEFAULT_TX_STEP
        txPowerStep = txCommitted.toFloat()
        intervalKnown = b.intervalStep != null
        intervalCommitted = b.intervalStep ?: HolyiotProtocol.DEFAULT_INTERVAL_STEP
        intervalStep = intervalCommitted.toFloat()
        txTouched = false; intervalTouched = false; frameTouched = false
        sessionChanges.clear()
        sentValues.clear()
        textFields.forEach { sentValues[it.cmd] = it.value() }
        sentValues[0x09] = macText.trim()
    }

    /** Called by the UI when the BLE layer reports a connection that ended on its own. */
    fun onBleError(error: BleError) {
        bleManager.clearError()
        handler.removeCallbacks(applyTimeout)
        applying = false
        // A confirmation that was waiting on this connection is moot now; confirming it would send into a dead link.
        confirmRequest?.let { confirmRequest = null; it.onCancel() }
        if (screen == Screen.MONITOR) bleManager.stopMonitor()
        // v2.9.3: edits that were waiting for Apply go with the connection. That used to happen
        // without a word; a login that never completed has none, so this stays quiet for those.
        val lost = if (error.passwordRejected) emptyList() else stagedRows()
        if (lost.isNotEmpty()) infoDialog = InfoDialog("Connection lost", error.message.trimEnd('.') + "." + discardedNote(lost))
        leaveButtonScreens()
        statusMessage = error.message
        val beacon = lastBeacon
        if (error.passwordRejected && beacon != null) {
            val other = unconfirmedPassword(beacon.address)
            promptBeacon = beacon
            promptPassword = if (other != null && other != currentPassword) other else currentPassword
            promptError = "The button rejected $currentPassword. Nothing was changed."
            promptHint = unconfirmedHint(beacon.address)
        }
        if (onButtonTab) bleManager.startScan(clearList = false)
    }

    private fun handleReply(reply: BeaconReply) {
        val address = lastBeacon?.address ?: return
        when (reply.cmd) {
            0x00 -> if (reply.isOk) {
                savePassword(address, currentPassword)
                prefs.edit().remove(unconfirmedKey(address)).apply() // this login settles which password the beacon has
                statusMessage = "Logged in"
            }
            0x01 -> {
                val pw = pendingNewPassword
                if (reply.isOk && pw != null) {
                    savePassword(pendingPasswordAddress ?: address, pw)
                    pendingNewMac?.let { savePassword(it, pw) }
                    currentPassword = pw
                    newPasswordText = ""; confirmPasswordText = ""
                    statusMessage = "Password changed to $pw. Write it down."
                } else if (!reply.isOk) statusMessage = "The button rejected the new password"
                pendingNewPassword = null
            }
            0x09 -> {
                val mac = pendingNewMac
                if (reply.isOk && mac != null) { savePassword(mac, currentPassword); statusMessage = "MAC accepted" }
                else if (!reply.isOk) { statusMessage = "The button rejected the MAC"; pendingNewMac = null }
            }
            // The percentage itself goes to the status card; repeating it here printed the battery twice.
            0x16 -> if (reply.isOk && reply.payload.isNotEmpty()) statusMessage = "Battery reading updated."
            HolyiotProtocol.CMD_BUTTON_EVENT -> statusMessage =
                if (reply.payload.firstOrNull() == 0x01.toByte()) "Button pressed" else "Button released"
            0x06 -> { if (!reply.isOk) revertTx(); genericStatus(reply) }
            0x07 -> { if (!reply.isOk) revertInterval(); genericStatus(reply) }
            else -> genericStatus(reply)
        }
        maybeFinishApply()
    }

    private fun genericStatus(reply: BeaconReply) {
        statusMessage = if (reply.isOk) "Accepted by the button. Applies on disconnect." else "Rejected by the button"
    }
    private fun revertTx() { txCommitted = txBefore; txPowerStep = txBefore.toFloat() }
    private fun revertInterval() { intervalCommitted = intervalBefore; intervalStep = intervalBefore.toFloat() }

    private fun handleNoAnswer(cmd: Int) {
        if (cmd == 0x06) revertTx()
        if (cmd == 0x07) revertInterval()
        if (cmd == 0x01) {
            val pw = pendingNewPassword
            val address = pendingPasswordAddress
            pendingNewPassword = null
            if (pw != null && address != null) {
                prefs.edit().putString(unconfirmedKey(address), pw).apply()
                statusMessage = "No answer to the password change. The button may have kept the old password or taken $pw. " +
                    "The next login will offer both."
                // v2.9.3: the status card holds two lines and cut this off before the password.
                infoDialog = InfoDialog("No answer to the password change", statusMessage)
            }
        } else if (cmd != 0x00 && cmd != 0x16 && bleManager.connectionState.value != ConnectionState.DISCONNECTED) {
            statusMessage = "No answer from the button. That change may not have been taken."
        }
        maybeFinishApply()
    }

    /** Android refused the write: nothing reached the beacon, which therefore keeps its old value. */
    private fun handleNotSent(cmd: Int) {
        if (cmd == 0x06) revertTx()
        if (cmd == 0x07) revertInterval()
        if (cmd == 0x01) pendingNewPassword = null
        if (cmd == 0x09) pendingNewMac = null
        maybeFinishApply()
    }

    /** The Disconnect button: sends nothing more, and reports what this connection changed. */
    /** Every edit the config screen is holding but has not written, as rows. */
    private fun stagedRows(): List<ChangeRow> {
        val rows = ArrayList<ChangeRow>()
        textFields.filter { isPending(it.cmd) }.forEach {
            val from = if (it.cmd == 0x2F && !frameKnown) "" else sentValues[it.cmd] ?: ""
            rows += ChangeRow(it.label, shown(from), it.value())
        }
        if (isPending(0x06)) rows += ChangeRow(
            "TX power", if (txKnown) "step $txCommitted" else "(not read)", "step $txStaged"
        )
        if (isPending(0x07)) rows += ChangeRow(
            "ADV interval",
            if (intervalKnown) HolyiotProtocol.INTERVAL_LABELS[intervalCommitted] else "(not read)",
            HolyiotProtocol.INTERVAL_LABELS[intervalStaged]
        )
        return rows
    }

    /**
     * v2.9.6: what to say when the app's own timeout ends a connection. "No settings were changed."
     * sat directly above "Not sent, and discarded:" and the two read as competing answers to the
     * same question. When nothing reached the button, one sentence covers both.
     */
    private fun endSummary(rows: List<ChangeRow>): String {
        val changed = changeSummary()
        if (rows.isEmpty()) return changed
        if (changed == NOTHING_CHANGED) {
            return "Nothing was sent to the button. These edits were discarded:\n" +
                rows.joinToString("\n") { "\u2022 ${it.label}: ${it.from} \u2192 ${it.to}" }
        }
        return changed + discardedNote(rows)
    }

    /** What an ended connection took with it, for the dialog that reports the ending. */
    private fun discardedNote(rows: List<ChangeRow>): String =
        if (rows.isEmpty()) "" else "\n\nNot sent, and discarded:\n" +
            rows.joinToString("\n") { "\u2022 ${it.label}: ${it.from} \u2192 ${it.to}" }

    fun disconnect() {
        val staged = stagedRows()
        if (staged.isEmpty()) { dropConnection(); return }
        confirmRequest = ConfirmRequest(
            title = if (staged.size == 1) "Discard this edit?" else "Discard these ${staged.size} edits?",
            text = "These have not gone to the button. Disconnecting now loses them.",
            rows = staged,
            confirmLabel = "Discard and disconnect",
            cancelLabel = "Back",
            danger = true,
            onConfirm = { dropConnection() }
        )
    }

    private fun dropConnection() {
        val summary = changeSummary()
        handler.removeCallbacks(applyTimeout)
        applying = false
        bleManager.disconnect()
        // The same as the background timeout does: a config screen for a beacon that is gone is a dead form.
        leaveButtonScreens()
        // The card already says "Not connected" on its own line; this said it a second time. What the driver
        // cannot see for themselves is that the button is advertising again, which is what the unit listens for.
        statusMessage = "The button is broadcasting again."
        infoDialog = InfoDialog("Disconnected", summary)
    }

    // ------------------------------------------------------------------ settings

    /** A setting with its own Modify button that "Apply and disconnect" may also send. */
    private inner class TextField(
        val cmd: Int, val label: String, val tag: String,
        val value: () -> String, val encode: () -> ByteArray?, val error: () -> String
    )

    private fun nameError(): String? = when {
        nameText.isBlank() -> "Enter a name (1-12 characters)"
        nameText.length > 12 -> "Name is ${nameText.length} characters; the button holds 12 at most"
        nameText.any { it.code !in 0x20..0x7E } -> "Use plain letters, digits and punctuation only (no accents or emoji)"
        else -> null
    }

    private val fFrame = TextField(0x2F, "Frame type", "mode", { frameMode.label }, { byteArrayOf(frameMode.code) }, { "" })
    private val fMajor = TextField(0x03, "Major", "major", { majorText.trim() },
        { HolyiotProtocol.encodeUint16BigEndian(majorText.trim().toIntOrNull() ?: -1) }, { "Invalid Major (0-65535)" })
    private val fMinor = TextField(0x04, "Minor", "minor", { minorText.trim() },
        { HolyiotProtocol.encodeUint16BigEndian(minorText.trim().toIntOrNull() ?: -1) }, { "Invalid Minor (0-65535)" })
    private val fName = TextField(0x05, "Name", "name", { nameText },
        { if (nameError() == null) HolyiotProtocol.encodeDeviceName(nameText) else null }, { nameError() ?: "" })
    private val fUuid = TextField(0x02, "UUID", "uuid", { uuidText.trim() },
        { HolyiotProtocol.encodeUuid(uuidText) }, { "Invalid UUID (32 hex digits)" })
    private val fRssi = TextField(0x08, "One meter RSSI", "rssi1m", { rssi1mText.trim() },
        { HolyiotProtocol.encodeSignedByte(rssi1mText.trim().toIntOrNull() ?: -999) }, { "Invalid RSSI (-128..127)" })
    private val textFields get() = listOf(fFrame, fMajor, fMinor, fName, fUuid, fRssi)

    private fun recordChange(cmd: Int, label: String, from: String, to: String) {
        val existing = sessionChanges[cmd]
        if (existing != null) existing.to = to else sessionChanges[cmd] = Change(label, from, to)
    }

    /**
     * v2.4.0: the same check sendField() makes, run while the edit dialog is open so Send can refuse a value
     * before it reaches the beacon. The beacon used to be the thing that told you a value was wrong.
     */
    fun fieldError(cmd: Int): String? = when (cmd) {
        0x09 -> if (HolyiotProtocol.encodeMac(macText) == null) "Six pairs of hex digits, like EC:21:10:3A:96:5B" else null
        else -> textFields.firstOrNull { it.cmd == cmd }?.let { if (it.encode() == null) it.error() else null }
    }

    /** v2.4.0: the stepper dialog settles on a value and sends once, instead of one write per tap. */
    // v2.7.0: the config screen stages edits and writes them when Apply is tapped. Only the MAC and the
    // password still go out on their own, because each carries a consequence of its own to confirm.
    fun setTxStep(step: Int) {
        val r = step.coerceIn(0, 6)
        txPowerStep = r.toFloat()
        if (r == 0 && txCommitted != 0) {
            confirmRequest = ConfirmRequest(
                title = "Set TX power to step 0?",
                text = "Step 0 is the weakest setting and is untested. The button may become too weak to connect " +
                    "to again, which would leave it stuck at this setting.",
                confirmLabel = "Keep step 0",
                onConfirm = {},
                onCancel = { txPowerStep = txCommitted.toFloat(); txTouched = false }
            )
        }
        txTouched = true
    }
    fun setIntervalStep(step: Int) { intervalStep = step.coerceIn(0, 6).toFloat(); intervalTouched = true }

    private val txStaged: Int get() = Math.round(txPowerStep).coerceIn(0, 6)
    private val intervalStaged: Int get() = Math.round(intervalStep).coerceIn(0, 6)

    /** True when a row holds an edit the button has not been told about yet. */
    fun isPending(cmd: Int): Boolean = when (cmd) {
        0x06 -> txStaged != txCommitted || (!txKnown && txTouched)
        0x07 -> intervalStaged != intervalCommitted || (!intervalKnown && intervalTouched)
        0x09 -> false
        0x2F -> frameMode.label != (sentValues[0x2F] ?: "") || (!frameKnown && frameTouched)
        else -> textFields.firstOrNull { it.cmd == cmd }?.let { it.value() != (sentValues[it.cmd] ?: "") } ?: false
    }

    /** Sends one setting. False (with a message) when what was typed cannot be sent. */
    private fun sendField(f: TextField): Boolean {
        val data = f.encode() ?: run { statusMessage = f.error(); return false }
        // An unread frame type has no "before": recorded as blank so the summary does not drop it
        // as a value changed back to itself.
        val before = if (f.cmd == 0x2F && !frameKnown) "" else sentValues[f.cmd] ?: ""
        recordChange(f.cmd, f.label, before, f.value())
        if (f.cmd == 0x2F) frameKnown = true
        sentValues[f.cmd] = f.value()
        bleManager.sendCommand(f.cmd, data, f.tag)
        statusMessage = "Sent ${f.label}"
        return true
    }

    fun modifyMajor() { sendField(fMajor) }
    fun modifyMinor() { sendField(fMinor) }
    fun modifyName() { sendField(fName) }
    fun modifyUuid() { sendField(fUuid) }
    fun modifyRssi1m() { sendField(fRssi) }

    fun modifyMac() {
        val data = HolyiotProtocol.encodeMac(macText) ?: run { statusMessage = "Invalid MAC"; return }
        val newMac = data.joinToString(":") { "%02X".format(it.toInt() and 0xFF) }
        confirmRequest = ConfirmRequest(
            title = "Change the MAC address?",
            text = "The button will appear as a different device ($newMac) after you disconnect. Anything paired to its " +
                "current address, including a rally computer, will stop recognising it until it is set up again.",
            confirmLabel = "Change MAC",
            onConfirm = {
                pendingNewMac = newMac
                recordChange(0x09, "MAC", sentValues[0x09] ?: "", newMac)
                sentValues[0x09] = macText.trim()
                bleManager.sendCommand(0x09, data, "mac"); statusMessage = "Sent MAC"
            }
        )
    }

    private fun sendTx(step: Int) {
        recordChange(0x06, "TX power", if (txKnown) "step $txCommitted" else "", "step $step")
        txBefore = txCommitted
        txCommitted = step; txKnown = true
        bleManager.sendCommand(0x06, byteArrayOf(step.toByte()), "tx"); statusMessage = "Sent TX step $step"
    }

    private fun sendInterval(r: Int) {
        recordChange(0x07, "ADV interval", if (intervalKnown) HolyiotProtocol.INTERVAL_LABELS[intervalCommitted] else "", HolyiotProtocol.INTERVAL_LABELS[r])
        intervalBefore = intervalCommitted
        intervalCommitted = r; intervalKnown = true
        bleManager.sendCommand(0x07, byteArrayOf(r.toByte()), "interval"); statusMessage = "Sent interval ${HolyiotProtocol.INTERVAL_LABELS[r]}"
    }

    /**
     * Altura setup: the two settings that matter to the rally computer. It pairs on the beacon's MAC address and
     * reads presses from the broadcast, so name, UUID, major and minor are left alone.
     */
    fun applyAlturaPreset() {
        val interval = HolyiotProtocol.DEFAULT_INTERVAL_STEP
        val tx = HolyiotProtocol.DEFAULT_TX_STEP
        intervalStep = interval.toFloat()
        txPowerStep = tx.toFloat()
        txTouched = true; intervalTouched = true
        statusMessage = "Altura setup ready. Tap Apply and disconnect to write it."
    }

    fun changePassword() {
        val err = HolyiotProtocol.newPasswordError(newPasswordText)
        if (err != null) { passwordError = err; return }
        val pw = HolyiotProtocol.cleanPassword(newPasswordText)
        if (pw != HolyiotProtocol.cleanPassword(confirmPasswordText)) { passwordError = "The two entries do not match"; return }
        val data = HolyiotProtocol.encodeNewPassword(pw) ?: run { passwordError = "Invalid password"; return }
        passwordError = null
        confirmRequest = ConfirmRequest(
            title = "Change the button password?",
            text = "New password: $pw\nStored on the button as: ${HolyiotProtocol.storedPasswordForm(pw)}\n\n" +
                "Write it down first. There is no documented way to reset a forgotten password.",
            confirmLabel = "Change password",
            onConfirm = {
                pendingNewPassword = pw
                pendingPasswordAddress = lastBeacon?.address
                recordChange(0x01, "Password", currentPassword, pw)
                bleManager.sendCommand(0x01, data, "pw"); statusMessage = "Sent new password"
            }
        )
    }

    fun refreshBattery() { bleManager.readBattery(); statusMessage = "Reading battery" }

    private fun shown(v: String) = if (v.isBlank()) "(not read)" else v

    /** A MAC reduced to its 12 digits, so AA:BB:.. and aabb.. compare as the same address. */
    private fun macDigits(s: String) = s.filter { it.isLetterOrDigit() }.uppercase()

    /**
     * Sends every edit that was typed but not sent with its Modify button (MAC and password excepted: those keep
     * their own buttons and warnings), waits for the beacon's answers, disconnects, and reports what changed.
     * The beacon only starts using new values when the connection drops.
     */
    fun applyAndDisconnect() {
        if (applying) return
        if (bleManager.connectionState.value != ConnectionState.READY) { finishApply(); return }
        val unsent = textFields.filter { isPending(it.cmd) }
        unsent.firstOrNull { it.encode() == null }?.let {
            statusMessage = "${it.label} cannot be sent: ${it.error()}. Fix it or put the old value back."
            return
        }
        // Compared digit by digit, so retyping the same MAC without colons does not count as an edit.
        val excluded = ArrayList<String>()
        if (macDigits(macText) != macDigits(sentValues[0x09] ?: "")) excluded += "the MAC address"
        if (newPasswordText.isNotBlank()) excluded += "the new password"
        val txGo = isPending(0x06)
        val intervalGo = isPending(0x07)
        val nothing = unsent.isEmpty() && !txGo && !intervalGo
        if (nothing && excluded.isEmpty()) { finishApply(); return }
        val rows = stagedRows()
        confirmRequest = ConfirmRequest(
            title = if (nothing) "Disconnect?" else "Send these first?",
            text = if (nothing) "Nothing is waiting to be sent."
                   else "These edits have not gone to the button yet. They will be sent now, then it disconnects.",
            rows = rows,
            caution = if (excluded.isEmpty()) null else
                "Not sent from here: " + excluded.joinToString(" and ") +
                    ". Each has its own confirmation, so send it from its own row first if you want it.",
            confirmLabel = if (nothing) "Disconnect" else "Send and disconnect",
            cancelLabel = if (nothing) "Cancel" else "Back",
            danger = false,
            onConfirm = {
                if (nothing) finishApply()
                else {
                    applying = true
                    applyCmds = unsent.map { it.cmd } +
                        listOfNotNull(if (txGo) 0x06 else null, if (intervalGo) 0x07 else null)
                    unsent.forEach { sendField(it) }
                    if (txGo) sendTx(txStaged)
                    if (intervalGo) sendInterval(intervalStaged)
                    statusMessage = "Sending changes..."
                    handler.postDelayed(applyTimeout, APPLY_TIMEOUT_MS)
                }
            }
        )
    }

    private val applyTimeout = Runnable { if (applying) finishApply() }

    /** Called after every answer (or missing answer): disconnect once nothing sent by Apply is still waiting. */
    private fun maybeFinishApply() {
        if (!applying) return
        val results = bleManager.results.value
        if (applyCmds.none { results[it] == null || results[it] == CommandResult.PENDING }) finishApply()
    }

    private fun finishApply() {
        handler.removeCallbacks(applyTimeout)
        applying = false
        val summary = changeSummary()
        bleManager.disconnect()
        leaveButtonScreens()
        statusMessage = "The button is broadcasting again."
        infoDialog = InfoDialog("Disconnected", summary)
        // Off screen, a scan would run unseen and drain the phone: note it instead, and onAppStart starts it.
        // v2.9.2: the same goes for a scan behind another tab.
        if (!appVisible) resumeScanOnStart = true else if (onButtonTab) bleManager.startScan()
    }

    /** What this connection changed, by the beacon's own answers. Call before disconnecting. */
    private fun changeSummary(): String {
        val results = bleManager.results.value
        val applied = ArrayList<String>()
        val failed = ArrayList<String>()
        for ((cmd, c) in sessionChanges) {
            if (c.from == c.to) continue // re-sent unchanged, or changed back: the beacon ends up with what it had
            val line = "\u2022 ${c.label}: ${shown(c.from)} \u2192 ${c.to}"
            when (results[cmd]) {
                CommandResult.OK -> applied += line
                CommandResult.REJECTED -> failed += "$line (rejected by the button)"
                CommandResult.NOT_SENT -> failed += "$line (not sent)"
                else -> failed += "$line (no answer; it may not have been taken)"
            }
        }
        if (applied.isEmpty() && failed.isEmpty()) return NOTHING_CHANGED
        val parts = ArrayList<String>()
        if (applied.isNotEmpty()) parts += "Accepted by the button and now active:\n" + applied.joinToString("\n")
        if (failed.isNotEmpty()) parts += "NOT applied:\n" + failed.joinToString("\n")
        parts += "Scan to check the values the button is broadcasting."
        return parts.joinToString("\n\n")
    }

    // ------------------------------------------------------------------ button test

    fun openMonitor(beacon: ScannedBeacon) {
        bleManager.startMonitor(beacon.address, beacon.name)
        screen = Screen.MONITOR
    }

    fun closeMonitor() {
        bleManager.stopMonitor()
        screen = Screen.SCANNER
    }
}

/** v2.9.6: the one place that says nothing reached the button, so endSummary can recognise it. */
private const val NOTHING_CHANGED = "No settings were changed."

private const val CALC_REC = "\u001E"
private const val CALC_FLD = "\u001F"

/** v2.8.1: the history as one preferences string. Neither separator can occur in a formatted time. */
private fun encodeCalcHistory(list: List<CalcHistory>): String =
    list.joinToString(CALC_REC) {
        listOf(it.expr, it.result, it.seconds.toString(), if (it.hms) "1" else "0").joinToString(CALC_FLD)
    }

private fun decodeCalcHistory(stored: String): List<CalcHistory> =
    if (stored.isEmpty()) emptyList() else stored.split(CALC_REC).mapNotNull { rec ->
        val f = rec.split(CALC_FLD)
        val secs = if (f.size == 4) f[2].toLongOrNull() else null
        if (secs == null) null else CalcHistory(f[0], f[1], secs, f[3] == "1")
    }
