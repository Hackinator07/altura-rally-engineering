package com.alturarally.button.ui

import androidx.activity.compose.BackHandler
import androidx.compose.foundation.Image
import androidx.compose.foundation.clickable
import androidx.compose.foundation.isSystemInDarkTheme
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.items
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.res.painterResource
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.text.AnnotatedString
import androidx.compose.ui.text.SpanStyle
import androidx.compose.ui.text.buildAnnotatedString
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.text.withStyle
import androidx.compose.ui.unit.dp
import com.alturarally.button.R
import com.alturarally.button.ble.BeaconFrameMode
import com.alturarally.button.ble.CommandResult
import com.alturarally.button.ble.MonitorState
import com.alturarally.button.ble.ScannedBeacon
import com.alturarally.button.ble.ConnectionState
import com.alturarally.button.ble.HolyiotProtocol

// Altura brand palette (BRAND.md), in a light and a dark form.
private data class AlturaColors(
    val navy: Color, val navyDark: Color, val blueGray: Color, val blueGrayLight: Color,
    val lightAccent: Color, val surface: Color, val card: Color,
    val red: Color, val green: Color, val amber: Color, val onNavy: Color,
    val accent: Color
)

private val LightAltura = AlturaColors(
    navy = Color(0xFF1A2A6C), navyDark = Color(0xFF10194A),
    blueGray = Color(0xFF50608F), // darker than the brand blue-gray so small text clears WCAG AA on white
    blueGrayLight = Color(0xFFAEB9E6),
    lightAccent = Color(0xFFDDDDE8), surface = Color(0xFFF6F7FB), card = Color.White,
    red = Color(0xFFB3261E), green = Color(0xFF1B7F3B), amber = Color(0xFFFFC94D), onNavy = Color.White,
    accent = Color(0xFF1A2A6C)
)

private val DarkAltura = AlturaColors(
    navy = Color(0xFF2E3F8F), navyDark = Color(0xFFE3E7F7),
    blueGray = Color(0xFF9AA7CF),
    blueGrayLight = Color(0xFF55639C),
    lightAccent = Color(0xFF262E52), surface = Color(0xFF0B1020), card = Color(0xFF161D38),
    red = Color(0xFFE06A62), green = Color(0xFF63C584), amber = Color(0xFF6B5300), onNavy = Color.White,
    accent = Color(0xFF9FAEE8)
)

private val LocalAltura = staticCompositionLocalOf { LightAltura }

private fun alturaScheme(dark: Boolean, c: AlturaColors) = if (dark) darkColorScheme(
    // primary is also the text of outlined and dialog buttons, so in the dark it must be bright, not navy
    primary = Color(0xFF9FAEE8), onPrimary = Color(0xFF10194A), primaryContainer = c.lightAccent, onPrimaryContainer = c.navyDark,
    secondary = c.blueGray, onSecondary = c.onNavy, secondaryContainer = c.blueGrayLight, onSecondaryContainer = c.navyDark,
    background = c.surface, onBackground = c.navyDark, surface = c.card, onSurface = c.navyDark,
    surfaceVariant = c.lightAccent, onSurfaceVariant = c.blueGray, outline = c.blueGray, error = c.red
) else lightColorScheme(
    primary = c.navy, onPrimary = c.onNavy, primaryContainer = c.lightAccent, onPrimaryContainer = c.navyDark,
    secondary = c.blueGray, onSecondary = c.onNavy, secondaryContainer = c.blueGrayLight, onSecondaryContainer = c.navyDark,
    background = c.surface, onBackground = c.navyDark, surface = c.card, onSurface = c.navyDark,
    surfaceVariant = c.lightAccent, onSurfaceVariant = c.blueGray, outline = c.blueGray, error = c.red
)

@Composable
fun AlturaTheme(dark: Boolean, content: @Composable () -> Unit) {
    val colors = if (dark) DarkAltura else LightAltura
    CompositionLocalProvider(LocalAltura provides colors) {
        MaterialTheme(colorScheme = alturaScheme(dark, colors), content = content)
    }
}

@OptIn(ExperimentalMaterial3Api::class)
@Composable
fun MainScreen(viewModel: BeaconViewModel, onRequestPermissions: () -> Unit) {
    val ble = viewModel.bleManager
    val scannedBeacons by ble.scannedBeacons.collectAsState()
    val isScanning by ble.isScanning.collectAsState()
    val connState by ble.connectionState.collectAsState()
    val connectedAddress by ble.connectedAddress.collectAsState()
    val batteryPercent by ble.batteryPercent.collectAsState()
    val logs by ble.logs.collectAsState()
    val results by ble.results.collectAsState()
    val bleError by ble.lastError.collectAsState()
    val monitor by ble.monitor.collectAsState()
    val screen = viewModel.screen
    val dark = when (viewModel.themeMode) {
        ThemeMode.SYSTEM -> isSystemInDarkTheme()
        ThemeMode.DARK -> true
        ThemeMode.LIGHT -> false
    }

    LaunchedEffect(bleError) { bleError?.let { viewModel.onBleError(it) } }
    BackHandler(enabled = screen != Screen.SCANNER) {
        if (screen == Screen.MONITOR) viewModel.closeMonitor() else viewModel.screen = Screen.SCANNER
    }

    AlturaTheme(dark) {
        val c = LocalAltura.current
        var showAbout by remember { mutableStateOf(false) }
        Scaffold(
            containerColor = c.surface,
            topBar = {
                Column(modifier = Modifier.fillMaxWidth()) {
                    TopAppBar(
                        title = {
                            Image(
                                painter = painterResource(id = R.drawable.altura_logo_white),
                                contentDescription = stringResource(id = R.string.logo_desc),
                                modifier = Modifier.height(40.dp).clickable { showAbout = true }
                            )
                        },
                        colors = TopAppBarDefaults.topAppBarColors(containerColor = c.navy),
                        actions = {
                            OutlinedButton(
                                onClick = { viewModel.cycleTheme() },
                                modifier = Modifier.padding(end = 8.dp),
                                colors = ButtonDefaults.outlinedButtonColors(contentColor = c.onNavy),
                                border = androidx.compose.foundation.BorderStroke(1.dp, c.blueGrayLight),
                                contentPadding = PaddingValues(horizontal = 10.dp)
                            ) {
                                Text(when (viewModel.themeMode) { ThemeMode.SYSTEM -> "Auto"; ThemeMode.DARK -> "Dark"; ThemeMode.LIGHT -> "Light" })
                            }
                            val showConfig = screen == Screen.SCANNER && connState != ConnectionState.DISCONNECTED
                            if (screen != Screen.SCANNER || showConfig) {
                                OutlinedButton(
                                    onClick = {
                                        when {
                                            screen == Screen.MONITOR -> viewModel.closeMonitor()
                                            screen == Screen.CONFIG -> viewModel.screen = Screen.SCANNER
                                            else -> viewModel.screen = Screen.CONFIG
                                        }
                                    },
                                    modifier = Modifier.padding(end = 8.dp),
                                    colors = ButtonDefaults.outlinedButtonColors(contentColor = c.onNavy),
                                    border = androidx.compose.foundation.BorderStroke(1.dp, c.blueGrayLight)
                                ) {
                                    Text(if (showConfig) "Config" else "Scanner")
                                }
                            }
                        }
                    )
                }
            }
        ) { innerPadding ->
            Column(modifier = Modifier.fillMaxSize().padding(innerPadding)) {
                Card(
                    modifier = Modifier.fillMaxWidth().padding(8.dp),
                    colors = CardDefaults.cardColors(containerColor = c.card)
                ) {
                    Row(modifier = Modifier.fillMaxWidth().padding(12.dp), verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.SpaceBetween) {
                        Column(modifier = Modifier.weight(1f)) {
                            Text("Status: ${connState.name}" + (connectedAddress?.let { " ($it)" } ?: ""), fontWeight = FontWeight.Medium, color = c.navyDark)
                            Text("Battery: ${batteryPercent?.let { "$it%" } ?: "N/A"}", fontWeight = FontWeight.Bold, color = c.accent)
                            // Two lines are always reserved so a short or a wrapping message does not change the card's height.
                            Text(viewModel.statusMessage, style = MaterialTheme.typography.bodySmall, color = c.blueGray, minLines = 2)
                        }
                        Row(horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                            if (connState != ConnectionState.DISCONNECTED) {
                                OutlinedButton(onClick = { viewModel.refreshBattery() }, enabled = connState == ConnectionState.READY) { Text("Batt") }
                                Button(onClick = { viewModel.disconnect() }, enabled = connState != ConnectionState.DISCONNECTED, colors = ButtonDefaults.buttonColors(containerColor = c.red, contentColor = c.onNavy)) { Text("Disconnect") }
                            }
                        }
                    }
                }
                when (screen) {
                    Screen.SCANNER -> ScannerPane(viewModel, scannedBeacons, isScanning, onRequestPermissions)
                    Screen.CONFIG -> ConfigPane(viewModel, connState, results, logs)
                    Screen.MONITOR -> MonitorPane(viewModel, monitor, connectedAddress)
                }
            }
        }

        viewModel.promptBeacon?.let { beacon -> PasswordPrompt(viewModel, beacon) }
        if (showAbout) {
            val ctx = LocalContext.current
            val version = remember {
                runCatching { ctx.packageManager.getPackageInfo(ctx.packageName, 0).versionName }.getOrNull() ?: ""
            }
            AlertDialog(
                onDismissRequest = { showAbout = false },
                title = { Text("Altura Button $version") },
                text = {
                    Column(verticalArrangement = Arrangement.spacedBy(10.dp)) {
                        Text("Configures the Holyiot button beacon used as the driver / co-driver button with the Altura Rally Computer.", style = MaterialTheme.typography.bodySmall, color = c.navyDark)
                        Text("Privacy: this app talks only to the beacon, over Bluetooth. Nothing is collected or sent anywhere. Beacon passwords are saved only on this phone.", style = MaterialTheme.typography.bodySmall, color = c.navyDark)
                        Text("Factory password: AA14061112", style = MaterialTheme.typography.bodySmall, color = c.navyDark)
                        Text("Beacon protocol documented by Michael Sidenius.", style = MaterialTheme.typography.bodySmall, color = c.blueGray)
                        Text("Altura Rally Engineering\nEmail: hack.jason@gmail.com\nPhone: 1-262-498-4425\nEffective date: December 1, 2026", style = MaterialTheme.typography.bodySmall, color = c.blueGray)
                    }
                },
                confirmButton = { TextButton(onClick = { showAbout = false }) { Text("OK") } }
            )
        }
        viewModel.infoDialog?.let { info ->
            AlertDialog(
                onDismissRequest = { viewModel.infoDialog = null },
                title = { Text(info.title) },
                text = { Text(info.text) },
                confirmButton = {
                    Button(onClick = { viewModel.infoDialog = null }, colors = ButtonDefaults.buttonColors(containerColor = c.navy, contentColor = c.onNavy)) { Text("OK") }
                }
            )
        }
        viewModel.confirmRequest?.let { req ->
            AlertDialog(
                onDismissRequest = { viewModel.confirmRequest = null; req.onCancel() },
                title = { Text(req.title) },
                text = { Text(req.text) },
                confirmButton = {
                    Button(
                        onClick = { viewModel.confirmRequest = null; req.onConfirm() },
                        colors = ButtonDefaults.buttonColors(containerColor = if (req.danger) c.red else c.navy)
                    ) { Text(req.confirmLabel) }
                },
                dismissButton = { TextButton(onClick = { viewModel.confirmRequest = null; req.onCancel() }) { Text("Cancel") } }
            )
        }
    }
}

@Composable
private fun PasswordPrompt(viewModel: BeaconViewModel, beacon: ScannedBeacon) {
    val c = LocalAltura.current
    AlertDialog(
        onDismissRequest = { viewModel.cancelConnect() },
        title = { Text("Beacon password") },
        text = {
            Column {
                Text("${beacon.name} (${beacon.address})", style = MaterialTheme.typography.bodySmall, color = c.blueGray)
                Spacer(modifier = Modifier.height(8.dp))
                OutlinedTextField(
                    value = viewModel.promptPassword,
                    onValueChange = { viewModel.promptPassword = it; viewModel.promptError = null },
                    singleLine = true,
                    label = { Text("Current password") },
                    isError = viewModel.promptError != null
                )
                viewModel.promptError?.let { Text(it, color = c.red, style = MaterialTheme.typography.bodySmall) }
                viewModel.promptHint?.let { Text(it, color = c.navyDark, fontWeight = FontWeight.SemiBold, style = MaterialTheme.typography.bodySmall) }
                Spacer(modifier = Modifier.height(8.dp))
                Text(
                    "Enter it exactly as in the Holyiot app (digits 0-9, A-F). Factory default: ${HolyiotProtocol.DEFAULT_PASSWORD_HEX}. " +
                        "Trailing 00 pairs can be left off. A wrong password changes nothing.",
                    style = MaterialTheme.typography.bodySmall,
                    color = c.blueGray
                )
            }
        },
        confirmButton = { Button(onClick = { viewModel.confirmConnect() }, colors = ButtonDefaults.buttonColors(containerColor = c.navy, contentColor = c.onNavy)) { Text("Connect") } },
        dismissButton = { TextButton(onClick = { viewModel.cancelConnect() }) { Text("Cancel") } }
    )
}

@Composable
private fun ScannerPane(viewModel: BeaconViewModel, scannedBeacons: List<ScannedBeacon>, isScanning: Boolean, onRequestPermissions: () -> Unit) {
    val c = LocalAltura.current
    val ble = viewModel.bleManager
    val base = if (viewModel.showAllDevices) scannedBeacons else scannedBeacons.filter { it.isHolyiot }
    val query = viewModel.scanFilter.trim()
    val shown = if (query.isEmpty()) base else base.filter {
        it.name.contains(query, ignoreCase = true) ||
            it.address.replace(":", "").contains(query.replace(":", ""), ignoreCase = true)
    }
    Column(modifier = Modifier.fillMaxSize().padding(horizontal = 12.dp)) {
        Button(
            onClick = { if (isScanning) ble.stopScan() else onRequestPermissions() },
            modifier = Modifier.fillMaxWidth(),
            colors = ButtonDefaults.buttonColors(containerColor = c.navy, contentColor = c.onNavy)
        ) {
            Text(if (isScanning) "Stop Scan" else "Scan Buttons")
        }
        Row(verticalAlignment = Alignment.CenterVertically, modifier = Modifier.clickable { viewModel.showAllDevices = !viewModel.showAllDevices }) {
            Checkbox(
                checked = viewModel.showAllDevices,
                onCheckedChange = { viewModel.showAllDevices = it },
                colors = CheckboxDefaults.colors(checkedColor = c.accent)
            )
            Text("Show all Bluetooth devices", style = MaterialTheme.typography.bodySmall, color = c.navyDark)
        }
        OutlinedTextField(
            value = viewModel.scanFilter,
            onValueChange = { viewModel.scanFilter = it },
            modifier = Modifier.fillMaxWidth().padding(bottom = 6.dp),
            singleLine = true,
            label = { Text("Search name or MAC") },
            trailingIcon = {
                if (viewModel.scanFilter.isNotEmpty()) {
                    TextButton(onClick = { viewModel.scanFilter = "" }) { Text("Clear") }
                }
            },
            colors = fieldColors()
        )
        if (isScanning && shown.isEmpty()) {
            Text(
                "Looking for Altura Buttons... ${scannedBeacons.size - shown.size} other devices hidden.",
                style = MaterialTheme.typography.bodySmall,
                color = c.blueGray,
                modifier = Modifier.padding(vertical = 8.dp)
            )
        }
        LazyColumn(modifier = Modifier.fillMaxSize(), verticalArrangement = Arrangement.spacedBy(8.dp)) {
            items(shown, key = { it.address }) { beacon ->
                Card(
                    modifier = Modifier.fillMaxWidth(),
                    colors = CardDefaults.cardColors(containerColor = c.card)
                ) {
                    Column(modifier = Modifier.fillMaxWidth().padding(12.dp)) {
                        Text(beacon.name, fontWeight = FontWeight.Bold, color = c.navyDark)
                        Text(beacon.address, style = MaterialTheme.typography.bodySmall, color = c.blueGray)
                        Text("RSSI: ${beacon.rssi} dBm • Batt: ${beacon.batteryPercent?.let { "$it%" } ?: "N/A"}", style = MaterialTheme.typography.bodySmall, color = c.blueGray)
                        val details = listOfNotNull(
                            beacon.frameMode?.label,
                            beacon.frame?.let { "Major ${it.major}" },
                            beacon.frame?.let { "Minor ${it.minor}" },
                            beacon.intervalStep?.let { HolyiotProtocol.INTERVAL_LABELS[it] },
                            beacon.txStep?.let { "TX step $it" },
                            beacon.frame?.let { "1 m ${it.measuredPower} dBm" }
                        )
                        if (details.isNotEmpty()) {
                            Text(details.joinToString(" • "), style = MaterialTheme.typography.bodySmall, color = c.navyDark)
                        }
                        beacon.frame?.let {
                            Text(
                                "UUID " + formatUuid(it.uuidHex),
                                style = MaterialTheme.typography.bodySmall,
                                fontFamily = FontFamily.Monospace,
                                color = c.blueGray
                            )
                        }
                        Spacer(modifier = Modifier.height(6.dp))
                        Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                            Button(
                                onClick = { viewModel.requestConnect(beacon) },
                                colors = ButtonDefaults.buttonColors(containerColor = c.navy, contentColor = c.onNavy)
                            ) { Text("Connect") }
                            OutlinedButton(onClick = { viewModel.openMonitor(beacon) }) { Text("Button test") }
                        }
                    }
                }
            }
        }
    }
}

@Composable
private fun ConfigPane(viewModel: BeaconViewModel, connState: ConnectionState, results: Map<Int, CommandResult>, logs: List<String>) {
    val c = LocalAltura.current
    val ready = connState == ConnectionState.READY
    // While "Apply and disconnect" is sending, more taps would race the disconnect: everything waits.
    val controlsEnabled = ready && !viewModel.applying
    val intervalIdx = Math.round(viewModel.intervalStep).coerceIn(0, 6)
    val txIdx = Math.round(viewModel.txPowerStep).coerceIn(0, 6)
    val sliderColors = SliderDefaults.colors(thumbColor = c.accent, activeTrackColor = c.accent, inactiveTrackColor = c.lightAccent)
    LazyColumn(modifier = Modifier.fillMaxSize().padding(horizontal = 12.dp), verticalArrangement = Arrangement.spacedBy(10.dp)) {
        item {
            Text(
                when (connState) {
                    ConnectionState.READY -> "Values shown are what the beacon is broadcasting. Changes take effect when you disconnect."
                    ConnectionState.DISCONNECTED -> "Not connected. Go to the scanner and connect to a beacon."
                    else -> "Connecting and logging in..."
                },
                style = MaterialTheme.typography.bodySmall,
                color = if (ready) c.blueGray else c.red
            )
        }
        item {
            Card(modifier = Modifier.fillMaxWidth(), colors = CardDefaults.cardColors(containerColor = c.card)) {
                Column(modifier = Modifier.fillMaxWidth().padding(12.dp)) {
                    Text("Altura setup", fontWeight = FontWeight.Bold, color = c.navyDark)
                    Text(
                        "Sets ADV interval to step ${HolyiotProtocol.DEFAULT_INTERVAL_STEP} (${HolyiotProtocol.INTERVAL_LABELS[HolyiotProtocol.DEFAULT_INTERVAL_STEP]}) " +
                            "and TX power to step ${HolyiotProtocol.DEFAULT_TX_STEP} (max) for use with the Altura Rally Computer. " +
                            "The rally computer pairs on the beacon's MAC address, so name, UUID, major and minor are not changed. " +
                            "Driver or co-driver is chosen on the rally computer's BUTTON screen.",
                        style = MaterialTheme.typography.bodySmall,
                        color = c.blueGray
                    )
                    Spacer(modifier = Modifier.height(6.dp))
                    Button(
                        onClick = { viewModel.applyAlturaPreset() },
                        enabled = controlsEnabled,
                        colors = ButtonDefaults.buttonColors(containerColor = c.navy, contentColor = c.onNavy)
                    ) { Text("Apply Altura setup") }
                }
            }
        }
        item {
            Row(modifier = Modifier.fillMaxWidth(), verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.SpaceBetween) {
                Row(verticalAlignment = Alignment.CenterVertically, modifier = Modifier.weight(1f)) {
                    BeaconFrameMode.entries.forEach { mode ->
                        Row(verticalAlignment = Alignment.CenterVertically, modifier = Modifier.clickable { viewModel.frameMode = mode }.padding(end = 6.dp)) {
                            RadioButton(
                                selected = viewModel.frameMode == mode,
                                onClick = { viewModel.frameMode = mode },
                                colors = RadioButtonDefaults.colors(selectedColor = c.accent, unselectedColor = c.blueGray)
                            )
                            Text(mode.label, style = MaterialTheme.typography.bodySmall, color = c.navyDark)
                        }
                    }
                }
                ModifyButton(onClick = { viewModel.modifyFrameMode() }, enabled = controlsEnabled)
            }
            if (!viewModel.frameKnown) NotReadNote()
            ResultLine(results[0x2F])
            HorizontalDivider(color = c.lightAccent)
        }
        item { FieldRow("Major", viewModel.majorText, { viewModel.majorText = it }, { viewModel.modifyMajor() }, controlsEnabled, results[0x03]) }
        item { FieldRow("Minor", viewModel.minorText, { viewModel.minorText = it }, { viewModel.modifyMinor() }, controlsEnabled, results[0x04]) }
        item { FieldRow("Name", viewModel.nameText, { viewModel.nameText = it }, { viewModel.modifyName() }, controlsEnabled, results[0x05]) }
        item { FieldRow("MAC", viewModel.macText, { viewModel.macText = it }, { viewModel.modifyMac() }, controlsEnabled, results[0x09]) }
        item { FieldRow("UUID", viewModel.uuidText, { viewModel.uuidText = it }, { viewModel.modifyUuid() }, controlsEnabled, results[0x02]) }
        item {
            Column(modifier = Modifier.fillMaxWidth()) {
                Text("Password", fontWeight = FontWeight.SemiBold, color = c.navyDark)
                Text(
                    "Logged in with ${viewModel.currentPassword} (stored on the beacon as ${HolyiotProtocol.storedPasswordForm(viewModel.currentPassword)})",
                    style = MaterialTheme.typography.bodySmall,
                    color = c.blueGray
                )
                Spacer(modifier = Modifier.height(4.dp))
                OutlinedTextField(
                    value = viewModel.newPasswordText,
                    onValueChange = { viewModel.newPasswordText = it; viewModel.passwordError = null },
                    singleLine = true,
                    label = { Text("New password") },
                    modifier = Modifier.fillMaxWidth(),
                    colors = fieldColors()
                )
                Spacer(modifier = Modifier.height(4.dp))
                Row(verticalAlignment = Alignment.CenterVertically) {
                    OutlinedTextField(
                        value = viewModel.confirmPasswordText,
                        onValueChange = { viewModel.confirmPasswordText = it; viewModel.passwordError = null },
                        singleLine = true,
                        label = { Text("Repeat new password") },
                        modifier = Modifier.weight(1f),
                        colors = fieldColors()
                    )
                    Spacer(modifier = Modifier.width(8.dp))
                    ModifyButton(onClick = { viewModel.changePassword() }, enabled = controlsEnabled)
                }
                viewModel.passwordError?.let { Text(it, color = c.red, style = MaterialTheme.typography.bodySmall) }
                if (HolyiotProtocol.passwordHasLetters(viewModel.newPasswordText)) {
                    Text(
                        "Contains letters A-F: the Holyiot app may only let you type digits, so you might not be able to enter this password there.",
                        color = c.red,
                        style = MaterialTheme.typography.bodySmall
                    )
                }
                Text(
                    "2 to 12 digits, an even count, 0-9 (A-F also work in this app), no 00 pair. Digits only is safest for use with the Holyiot app.",
                    style = MaterialTheme.typography.bodySmall,
                    color = c.blueGray
                )
                ResultLine(results[0x01])
                Spacer(modifier = Modifier.height(8.dp))
                HorizontalDivider(color = c.lightAccent)
            }
        }
        item {
            Column {
                Text("Tx power", fontWeight = FontWeight.SemiBold, color = c.navyDark)
                Row(verticalAlignment = Alignment.CenterVertically) {
                    StepButton("\u2212", controlsEnabled) { viewModel.nudgeTx(-1) }
                    Slider(
                        value = viewModel.txPowerStep,
                        onValueChange = { viewModel.onTxPowerDrag(it) },
                        onValueChangeFinished = { viewModel.onTxPowerRelease() },
                        valueRange = 0f..6f,
                        steps = 5,
                        enabled = controlsEnabled,
                        modifier = Modifier.weight(1f).padding(horizontal = 8.dp),
                        colors = sliderColors
                    )
                    StepButton("+", controlsEnabled) { viewModel.nudgeTx(1) }
                }
                Text(HolyiotProtocol.TX_LABELS[txIdx], style = MaterialTheme.typography.bodySmall, color = c.blueGray)
                if (!viewModel.txKnown) NotReadNote()
                ResultLine(results[0x06])
                HorizontalDivider(color = c.lightAccent)
            }
        }
        item {
            Column {
                Text("ADV_interval", fontWeight = FontWeight.SemiBold, color = c.navyDark)
                Row(verticalAlignment = Alignment.CenterVertically) {
                    StepButton("\u2212", controlsEnabled) { viewModel.nudgeInterval(-1) }
                    Slider(
                        value = viewModel.intervalStep,
                        onValueChange = { viewModel.onIntervalDrag(it) },
                        onValueChangeFinished = { viewModel.onIntervalRelease() },
                        valueRange = 0f..6f,
                        steps = 5,
                        enabled = controlsEnabled,
                        modifier = Modifier.weight(1f).padding(horizontal = 8.dp),
                        colors = sliderColors
                    )
                    StepButton("+", controlsEnabled) { viewModel.nudgeInterval(1) }
                }
                Text(HolyiotProtocol.INTERVAL_LABELS[intervalIdx], modifier = Modifier.align(Alignment.CenterHorizontally), color = c.navyDark)
                Text(
                    "Altura recommended: step ${HolyiotProtocol.DEFAULT_INTERVAL_STEP} (${HolyiotProtocol.INTERVAL_LABELS[HolyiotProtocol.DEFAULT_INTERVAL_STEP]})",
                    style = MaterialTheme.typography.bodySmall,
                    color = c.blueGray
                )
                if (!viewModel.intervalKnown) NotReadNote()
                ResultLine(results[0x07])
                HorizontalDivider(color = c.lightAccent)
            }
        }
        item { FieldRow("One meter RSSI", viewModel.rssi1mText, { viewModel.rssi1mText = it }, { viewModel.modifyRssi1m() }, controlsEnabled, results[0x08]) }
        item {
            Button(
                onClick = { viewModel.applyAndDisconnect() },
                enabled = connState != ConnectionState.DISCONNECTED && !viewModel.applying,
                modifier = Modifier.fillMaxWidth(),
                colors = ButtonDefaults.buttonColors(containerColor = c.navy, contentColor = c.onNavy)
            ) { Text(if (viewModel.applying) "Sending changes..." else "Apply and disconnect") }
            Text(
                "Sends any edits you have not sent with Modify (MAC and password excepted), disconnects, and lists what changed. " +
                    "The beacon starts using new values only after the disconnect.",
                style = MaterialTheme.typography.bodySmall,
                color = c.blueGray
            )
        }
        item {
            Card(
                modifier = Modifier.fillMaxWidth().padding(bottom = 16.dp),
                colors = CardDefaults.cardColors(containerColor = c.card)
            ) {
                Column(modifier = Modifier.padding(10.dp)) {
                    Text("Protocol Log", fontWeight = FontWeight.Bold, color = c.navyDark)
                    logs.takeLast(12).forEach { Text(it, style = MaterialTheme.typography.bodySmall, color = c.blueGray) }
                }
            }
        }
        item {
            Text(
                "${stringResource(id = R.string.company)} • Beacon protocol documented by Michael Sidenius",
                style = MaterialTheme.typography.labelSmall,
                color = c.blueGray,
                modifier = Modifier.fillMaxWidth().padding(bottom = 16.dp),
                textAlign = TextAlign.Center
            )
        }
    }
}

@Composable
private fun MonitorPane(viewModel: BeaconViewModel, monitor: MonitorState?, connectedAddress: String?) {
    val c = LocalAltura.current
    var now by remember { mutableLongStateOf(System.currentTimeMillis()) }
    LaunchedEffect(Unit) {
        while (true) {
            now = System.currentTimeMillis()
            kotlinx.coroutines.delay(200)
        }
    }
    val timeFormat = remember { java.text.SimpleDateFormat("HH:mm:ss.SSS", java.util.Locale.US) }
    if (monitor == null) return
    // A packet can arrive after the last 200 ms clock tick; that is "just now", not a negative age.
    val silentMs = if (monitor.lastSeenMs == 0L) -1L else (now - monitor.lastSeenMs).coerceAtLeast(0L)
    val live = silentMs in 0L..1500L
    LazyColumn(modifier = Modifier.fillMaxSize().padding(horizontal = 12.dp), verticalArrangement = Arrangement.spacedBy(10.dp)) {
        item {
            Text("${monitor.name} (${monitor.address})", fontWeight = FontWeight.Bold, color = c.navyDark)
            Text(
                "Press the button and watch below. This screen listens to the beacon's broadcast, the same way the rally computer does, " +
                    "and highlights anything that differs from when the test started.",
                style = MaterialTheme.typography.bodySmall,
                color = c.blueGray
            )
            if (connectedAddress == monitor.address) {
                Text("This beacon is connected, so it is not broadcasting. Disconnect first.", color = c.red, style = MaterialTheme.typography.bodySmall)
            }
        }
        item {
            Card(
                modifier = Modifier.fillMaxWidth(),
                colors = CardDefaults.cardColors(
                    containerColor = if (live && (if (monitor.buttonKnown) monitor.pressed else monitor.differsNow)) c.amber else c.card
                )
            ) {
                Column(modifier = Modifier.fillMaxWidth().padding(16.dp), horizontalAlignment = Alignment.CenterHorizontally) {
                    Text(
                        when {
                            monitor.lastSeenMs == 0L -> "WAITING FOR BROADCAST"
                            !live -> "SILENT"
                            monitor.buttonKnown && monitor.pressed -> "PRESSED"
                            monitor.buttonKnown -> "RELEASED"
                            monitor.differsNow -> "CHANGE DETECTED"
                            else -> "BROADCASTING (no change)"
                        },
                        style = MaterialTheme.typography.titleLarge,
                        fontWeight = FontWeight.Bold,
                        color = if (!live) c.red else c.navyDark
                    )
                    if (monitor.buttonKnown) {
                        Text("Presses counted: ${monitor.pressCount}", style = MaterialTheme.typography.titleMedium, fontWeight = FontWeight.Bold, color = c.navyDark)
                        Text(
                            "Counted the way the rally computer counts them (one per 300 ms). A tap shorter than the advertising interval can be missed.",
                            style = MaterialTheme.typography.bodySmall,
                            color = c.navyDark,
                            textAlign = TextAlign.Center
                        )
                    } else {
                        Text("Changes seen: ${monitor.changeCount}", color = c.navyDark)
                        if (monitor.lastSeenMs != 0L) {
                            Text(
                                "No button field in this beacon's broadcast, so the rally computer cannot pair with it as it is.",
                                style = MaterialTheme.typography.bodySmall,
                                color = c.red,
                                textAlign = TextAlign.Center
                            )
                        }
                    }
                    Text(
                        "${"%.1f".format(if (live) monitor.packetsPerSecond else 0f)} packets/s • RSSI ${monitor.rssi ?: "--"} dBm • last heard " +
                            (if (silentMs < 0) "never" else "${"%.1f".format(silentMs / 1000f)} s ago"),
                        style = MaterialTheme.typography.bodySmall,
                        color = c.navyDark
                    )
                }
            }
        }
        item {
            OutlinedButton(onClick = { viewModel.bleManager.resetMonitorBaseline() }, modifier = Modifier.fillMaxWidth()) { Text("Restart test (new baseline)") }
        }
        item {
            Card(modifier = Modifier.fillMaxWidth(), colors = CardDefaults.cardColors(containerColor = c.card)) {
                Column(modifier = Modifier.padding(10.dp)) {
                    Text("Broadcast contents", fontWeight = FontWeight.Bold, color = c.navyDark)
                    monitor.fields.forEach { field ->
                        Text(field.label, style = MaterialTheme.typography.labelSmall, color = c.blueGray)
                        Text(hexWithHighlights(field.bytes, field.changed, c.amber), fontFamily = FontFamily.Monospace, style = MaterialTheme.typography.bodySmall, color = c.navyDark)
                    }
                }
            }
        }
        item {
            Card(modifier = Modifier.fillMaxWidth().padding(bottom = 16.dp), colors = CardDefaults.cardColors(containerColor = c.card)) {
                Column(modifier = Modifier.padding(10.dp)) {
                    Text("Events", fontWeight = FontWeight.Bold, color = c.navyDark)
                    if (monitor.events.isEmpty()) Text("Nothing yet.", style = MaterialTheme.typography.bodySmall, color = c.blueGray)
                    monitor.events.asReversed().forEach { ev ->
                        Text("${timeFormat.format(java.util.Date(ev.timeMs))}  ${ev.text}", style = MaterialTheme.typography.bodySmall, color = c.navyDark)
                    }
                }
            }
        }
    }
}

private fun formatUuid(hex: String): String =
    if (hex.length == 32) "${hex.substring(0, 8)}-${hex.substring(8, 12)}-${hex.substring(12, 16)}-${hex.substring(16, 20)}-${hex.substring(20)}" else hex

private fun hexWithHighlights(bytes: ByteArray, changed: Set<Int>, amber: Color): AnnotatedString = buildAnnotatedString {
    bytes.forEachIndexed { i, b ->
        val hex = "%02X".format(b.toInt() and 0xFF)
        if (i in changed) withStyle(SpanStyle(background = amber, fontWeight = FontWeight.Bold)) { append(hex) } else append(hex)
        if (i < bytes.size - 1) append(" ")
    }
}

@Composable
private fun NotReadNote() {
    val c = LocalAltura.current
    Text("Current value not read from the beacon.", style = MaterialTheme.typography.bodySmall, color = c.blueGray)
}

@Composable
private fun ResultLine(result: CommandResult?) {
    val c = LocalAltura.current
    when (result) {
        CommandResult.PENDING -> Text("Sent, waiting for the beacon...", style = MaterialTheme.typography.bodySmall, color = c.blueGray)
        CommandResult.OK -> Text("Accepted by the beacon", style = MaterialTheme.typography.bodySmall, color = c.green, fontWeight = FontWeight.SemiBold)
        CommandResult.REJECTED -> Text("Rejected by the beacon", style = MaterialTheme.typography.bodySmall, color = c.red, fontWeight = FontWeight.SemiBold)
        CommandResult.NO_ANSWER -> Text("No answer from the beacon. It may not have taken this.", style = MaterialTheme.typography.bodySmall, color = c.red, fontWeight = FontWeight.SemiBold)
        CommandResult.NOT_SENT -> Text("Not sent (the phone refused the write). Try again.", style = MaterialTheme.typography.bodySmall, color = c.red, fontWeight = FontWeight.SemiBold)
        null -> Unit
    }
}

@Composable
private fun fieldColors(): TextFieldColors {
    val c = LocalAltura.current
    return OutlinedTextFieldDefaults.colors(
        focusedBorderColor = c.navy,
        unfocusedBorderColor = c.blueGrayLight,
        cursorColor = c.navy,
        focusedTextColor = c.navyDark,
        unfocusedTextColor = c.navyDark
    )
}

/** A big glove-friendly step button beside a slider. */
@Composable
private fun StepButton(label: String, enabled: Boolean, onClick: () -> Unit) {
    OutlinedButton(
        onClick = onClick, enabled = enabled,
        modifier = Modifier.size(44.dp),
        contentPadding = PaddingValues(0.dp)
    ) { Text(label, style = MaterialTheme.typography.titleMedium) }
}

@Composable
private fun ModifyButton(onClick: () -> Unit, enabled: Boolean = true) {
    val c = LocalAltura.current
    Button(onClick = onClick, enabled = enabled, colors = ButtonDefaults.buttonColors(containerColor = c.navy, contentColor = c.onNavy)) { Text("Modify", color = c.onNavy) }
}

@Composable
private fun FieldRow(label: String, value: String, onValueChange: (String) -> Unit, onModify: () -> Unit, enabled: Boolean, result: CommandResult?) {
    val c = LocalAltura.current
    Column(modifier = Modifier.fillMaxWidth()) {
        Text(label, fontWeight = FontWeight.SemiBold, color = c.navyDark)
        Spacer(modifier = Modifier.height(4.dp))
        Row(verticalAlignment = Alignment.CenterVertically) {
            OutlinedTextField(
                value = value,
                onValueChange = onValueChange,
                singleLine = true,
                modifier = Modifier.weight(1f),
                colors = fieldColors()
            )
            Spacer(modifier = Modifier.width(8.dp))
            ModifyButton(onClick = onModify, enabled = enabled)
        }
        ResultLine(result)
        Spacer(modifier = Modifier.height(8.dp))
        HorizontalDivider(color = c.lightAccent)
    }
}
