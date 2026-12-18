package com.alturarally.button

import android.Manifest
import android.bluetooth.BluetoothAdapter
import android.content.Intent
import android.content.pm.PackageManager
import android.net.Uri
import android.os.Build
import android.os.Bundle
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.activity.result.contract.ActivityResultContracts
import androidx.activity.viewModels
import androidx.core.content.ContextCompat
import com.alturarally.button.ui.BeaconViewModel
import com.alturarally.button.ui.MainScreen

class MainActivity : ComponentActivity() {
    private val viewModel: BeaconViewModel by viewModels()

    /** Set when the Bluetooth prompt was raised by a scan request, so the scan can follow the answer. */
    private var scanAfterBluetoothEnable = false

    private val permissionLauncher = registerForActivityResult(ActivityResultContracts.RequestMultiplePermissions()) { grants ->
        val needsBtPermissions = Build.VERSION.SDK_INT >= Build.VERSION_CODES.S
        val bluetoothOk = !needsBtPermissions ||
            (grants[Manifest.permission.BLUETOOTH_SCAN] == true && grants[Manifest.permission.BLUETOOTH_CONNECT] == true)
        val locationOk = grants[Manifest.permission.ACCESS_FINE_LOCATION] == true
        if (!bluetoothOk) {
            viewModel.statusMessage = "Bluetooth permission is needed to scan for buttons"
        } else {
            // Ask the phone to switch Bluetooth on rather than scanning into a dead radio.
            if (!promptBluetoothIfOff(thenScan = true)) viewModel.bleManager.startScan()
            if (!locationOk) viewModel.statusMessage = "Allow precise location for this app: Android hides beacons from apps without it."
        }
    }

    /** The phone's own "wants to turn on Bluetooth" dialog. */
    private val enableBluetoothLauncher = registerForActivityResult(ActivityResultContracts.StartActivityForResult()) {
        val wantedScan = scanAfterBluetoothEnable
        scanAfterBluetoothEnable = false
        // Some phones report cancelled even after switching it on, so trust the adapter, not the result code.
        if (viewModel.bleManager.isBluetoothOn()) {
            if (wantedScan) viewModel.bleManager.startScan()
        } else {
            viewModel.statusMessage = "Bluetooth is off. Turn it on to scan for buttons."
        }
    }

    /**
     * Raises the system Bluetooth prompt when the radio is off.
     * Returns true when the prompt was raised, so the caller knows to wait for the answer.
     */
    private fun promptBluetoothIfOff(thenScan: Boolean): Boolean {
        if (viewModel.bleManager.isBluetoothOn()) return false
        // Android 12 and newer refuse to show the prompt without this permission; the permission flow comes back here.
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.S &&
            ContextCompat.checkSelfPermission(this, Manifest.permission.BLUETOOTH_CONNECT) != PackageManager.PERMISSION_GRANTED
        ) return false
        scanAfterBluetoothEnable = thenScan
        return runCatching {
            enableBluetoothLauncher.launch(Intent(BluetoothAdapter.ACTION_REQUEST_ENABLE)); true
        }.getOrDefault(false)
    }

    /** Held between the WebView asking for a file and the picker coming back with one. */
    private var fileChooserCallback: android.webkit.ValueCallback<Array<Uri>>? = null
    private val fileChooserLauncher = registerForActivityResult(ActivityResultContracts.StartActivityForResult()) { result ->
        val callback = fileChooserCallback
        fileChooserCallback = null
        val picked = android.webkit.WebChromeClient.FileChooserParams.parseResult(result.resultCode, result.data)
        // v2.9.3: from here an upload may be running on the unit's page; leaving that tab asks first.
        if (callback != null && !picked.isNullOrEmpty()) viewModel.unitFilePicked = true
        callback?.onReceiveValue(picked)
    }

    /** Opens the system file picker for the rally computer page's Browse button. */
    fun showFileChooser(
        callback: android.webkit.ValueCallback<Array<Uri>>,
        params: android.webkit.WebChromeClient.FileChooserParams
    ): Boolean {
        fileChooserCallback?.onReceiveValue(null) // a picker left open by an earlier ask
        fileChooserCallback = callback
        return runCatching { fileChooserLauncher.launch(params.createIntent()); true }
            .getOrElse { fileChooserCallback = null; false }
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        // Cold start only: not after a rotation or theme rebuild.
        if (savedInstanceState == null) playStartupSound()
        setContent {
            MainScreen(
                viewModel = viewModel,
                onRequestPermissions = { requestBlePermissions() },
                // v2.9.4: Connect with the radio off raises the phone's own prompt, instead of a
                // connection attempt that could only time out.
                onRequestBluetooth = { promptBluetoothIfOff(thenScan = false) }
            )
        }
        // Nothing here works with the radio off, so ask at startup rather than failing at the first scan.
        if (savedInstanceState == null) promptBluetoothIfOff(thenScan = false)
    }

    /** A short loon wail (US Fish and Wildlife Service recording, public domain) when the app opens. */
    private fun playStartupSound() {
        val am = getSystemService(AUDIO_SERVICE) as android.media.AudioManager
        // Silent or vibrate means the person asked for quiet: no wail.
        if (am.ringerMode != android.media.AudioManager.RINGER_MODE_NORMAL) return
        runCatching {
            android.media.MediaPlayer.create(this, R.raw.loon_wail)?.apply {
                setVolume(0.4f, 0.4f)
                setOnCompletionListener { it.release() }
                start()
            }
        }
    }

    private fun requestBlePermissions() {
        // Fine and coarse location must be requested together on Android 12+.
        val location = arrayOf(Manifest.permission.ACCESS_FINE_LOCATION, Manifest.permission.ACCESS_COARSE_LOCATION)
        val perms = if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.S) {
            arrayOf(Manifest.permission.BLUETOOTH_SCAN, Manifest.permission.BLUETOOTH_CONNECT) + location
        } else {
            arrayOf(Manifest.permission.BLUETOOTH, Manifest.permission.BLUETOOTH_ADMIN) + location
        }
        permissionLauncher.launch(perms)
    }

    override fun onStart() {
        super.onStart()
        viewModel.onAppStart()
    }

    override fun onStop() {
        super.onStop()
        // Not while the screen is only being rebuilt (dark mode, font size, split screen).
        if (!isChangingConfigurations) viewModel.onAppStop()
    }

    override fun onDestroy() {
        super.onDestroy()
        // Only when the app is really closing: a rebuilt screen must not drop the beacon connection.
        if (isFinishing) {
            viewModel.bleManager.disconnect()
            viewModel.bleManager.stopScan()
        }
    }
}
