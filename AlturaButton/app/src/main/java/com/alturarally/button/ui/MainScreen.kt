package com.alturarally.button.ui

import androidx.activity.compose.BackHandler
import androidx.compose.foundation.Image
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.isSystemInDarkTheme
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.items
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.filled.Bluetooth
import androidx.compose.material.icons.outlined.Calculate
import androidx.compose.material.icons.filled.Speed
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.alpha
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.res.painterResource
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.semantics.contentDescription
import androidx.compose.ui.semantics.semantics
import androidx.compose.ui.text.AnnotatedString
import androidx.compose.ui.text.SpanStyle
import androidx.compose.ui.text.buildAnnotatedString
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.text.style.TextOverflow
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
    val accent: Color,
    // v2.2.0. Measured against WCAG AA: 4.5:1 for text, 3:1 for the edge of a control.
    // blueGrayLight is the edge of a control (field borders, the app bar's buttons) and was 1.9:1 on
    // white and 2.9:1 on the dark card, so a field had no visible boundary at all.
    val track: Color,        // a slider's unfilled part, which lightAccent at 1.3:1 did not show
    val disabledOn: Color,   // a disabled control's own label
    val redFill: Color,      // red carrying white text, which plain red is too light for in the dark
    val onAmberWarn: Color   // a fault written on the amber card, where red loses to the amber
)

private val LightAltura = AlturaColors(
    navy = Color(0xFF1A2A6C), navyDark = Color(0xFF10194A),
    blueGray = Color(0xFF50608F), // darker than the brand blue-gray so small text clears WCAG AA on white
    blueGrayLight = Color(0xFF7A86B8), // 3.5:1 on white, 3.7:1 on navy (was AEB9E6, 1.9:1)
    lightAccent = Color(0xFFDDDDE8), surface = Color(0xFFF6F7FB), card = Color.White,
    red = Color(0xFFB3261E), green = Color(0xFF1B7F3B), amber = Color(0xFFFFC94D), onNavy = Color.White,
    accent = Color(0xFF1A2A6C),
    track = Color(0xFF8A90B4),      // 3.1:1 on white
    disabledOn = Color(0xFF636EA0), // 4.9:1 on white, still clearly dimmer than the navy label
    redFill = Color(0xFFB3261E),    // white on it: 6.5:1
    onAmberWarn = Color(0xFF8F1D16) // 5.8:1 on amber
)

private val DarkAltura = AlturaColors(
    navy = Color(0xFF2E3F8F), navyDark = Color(0xFFE3E7F7),
    blueGray = Color(0xFF9AA7CF),
    blueGrayLight = Color(0xFF8A95C8), // 5.7:1 on the card, 3.2:1 on navy (was 55639C, 2.9:1 and 1.6:1)
    lightAccent = Color(0xFF262E52), surface = Color(0xFF0B1020), card = Color(0xFF161D38),
    red = Color(0xFFE06A62), green = Color(0xFF63C584), amber = Color(0xFF6B5300), onNavy = Color.White,
    accent = Color(0xFF9FAEE8),
    track = Color(0xFF5A66A0),      // 3.0:1 on the card
    disabledOn = Color(0xFF7E8AB8), // 4.9:1 on the card, still dimmer than the accent label
    redFill = Color(0xFFC4453C),    // white on it: 4.9:1, where plain red gave 3.3:1
    onAmberWarn = Color(0xFFFFC9C4) // 5.0:1 on amber, where red gave 2.2:1
)

private val LocalAltura = staticCompositionLocalOf { LightAltura }

/** The navy the rally computer's own page paints its header in, so the app bar above it continues it. */
private val UnitPageNavy = Color(0xFF1A2A6C)

private fun alturaScheme(dark: Boolean, c: AlturaColors) = if (dark) darkColorScheme(
    // primary is also the text of outlined and dialog buttons, so in the dark it must be bright, not navy
    primary = Color(0xFF9FAEE8), onPrimary = Color(0xFF10194A), primaryContainer = c.lightAccent, onPrimaryContainer = c.navyDark,
    secondary = c.blueGray, onSecondary = c.onNavy, secondaryContainer = c.lightAccent, onSecondaryContainer = c.navyDark,
    background = c.surface, onBackground = c.navyDark, surface = c.card, onSurface = c.navyDark,
    surfaceVariant = c.lightAccent, onSurfaceVariant = c.blueGray, outline = c.blueGray, error = c.red
) else lightColorScheme(
    primary = c.navy, onPrimary = c.onNavy, primaryContainer = c.lightAccent, onPrimaryContainer = c.navyDark,
    secondary = c.blueGray, onSecondary = c.onNavy, secondaryContainer = c.lightAccent, onSecondaryContainer = c.navyDark,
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
fun MainScreen(
    viewModel: BeaconViewModel,
    onRequestPermissions: () -> Unit,
    onRequestBluetooth: () -> Unit = {}
) {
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
    // v2.9.4: raised by a Connect tapped with the radio off.
    LaunchedEffect(viewModel.bluetoothPrompt) {
        if (viewModel.bluetoothPrompt) { viewModel.bluetoothPrompt = false; onRequestBluetooth() }
    }
    // A dropped link used to leave the config screen showing an editable form for a beacon that was no longer
    // there. However the connection ended - Disconnect, Apply and disconnect, range, or Bluetooth going off -
    // the config screen now closes behind it, the way the background timeout already did.
    LaunchedEffect(connState) {
        if (connState == ConnectionState.DISCONNECTED && viewModel.screen == Screen.CONFIG) viewModel.screen = Screen.SCANNER
    }
    // v2.9.2: through the same door as the bottom bar, so leaving the Unit tab by the back gesture
    // starts the same clock on its Wi-Fi as leaving it by a tap.
    BackHandler(enabled = screen != Screen.SCANNER) { viewModel.selectTab(Screen.SCANNER) }

    AlturaTheme(dark) {
        val c = LocalAltura.current
        var showAbout by remember { mutableStateOf(false) }
        Scaffold(
            containerColor = c.surface,
            topBar = {
                Column(modifier = Modifier.fillMaxWidth()) {
                    TopAppBar(
                        title = {
                            // The unit's page opens with this same logo in its own header, and the two stacked
                            // read as a printing error. On that screen the page's header is the header.
                            if (screen != Screen.RALLY) Image(
                                painter = painterResource(id = R.drawable.altura_logo_white),
                                contentDescription = stringResource(id = R.string.logo_desc),
                                modifier = Modifier.height(40.dp).clickable { showAbout = true }
                            )
                        },
                        colors = TopAppBarDefaults.topAppBarColors(containerColor = if (screen == Screen.RALLY) UnitPageNavy else c.navy),
                        actions = {
                            // The theme pill used to sit here looking like a peer of the navigation button while
                            // doing something entirely different. It is a labelled choice in About now.
                            // The unit's page has no reload of its own, and the row that used to carry one was a
                            // third stacked bar above it, so Reload lives here, on that screen only.
                            if (screen == Screen.RALLY) {
                                OutlinedButton(
                                    onClick = { viewModel.rallyReload?.invoke() },
                                    modifier = Modifier.padding(end = 8.dp),
                                    colors = ButtonDefaults.outlinedButtonColors(contentColor = c.onNavy),
                                    border = androidx.compose.foundation.BorderStroke(1.dp, c.blueGrayLight),
                                    contentPadding = PaddingValues(horizontal = 10.dp)
                                ) { Text("Reload") }
                            }
                            // v2.9.0: the bottom bar moves between the three destinations, so this pill
                            // is left with one job - stepping in and out of the Button tab's own child
                            // screens. On the unit's page and the calculator it would only repeat the
                            // tab directly beneath it.
                            val showConfig = screen == Screen.SCANNER && connState != ConnectionState.DISCONNECTED
                            val onChild = screen == Screen.CONFIG || screen == Screen.MONITOR
                            if (onChild || showConfig) {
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
                                    Text(if (showConfig) "Config" else "Button")
                                }
                            }
                        }
                    )
                }
            },
            // v2.9.0: three top-level destinations is the navigation bar's range, not a drawer's, and
            // the bottom edge is the one a belted-in co-driver can reach. The labels are the three
            // things themselves; "Unit" is what the rally pages already call the computer.
            bottomBar = {
                val onButtonTab = screen == Screen.SCANNER || screen == Screen.CONFIG || screen == Screen.MONITOR
                // Leaving the button test by way of the bar still has to stop its listener; the view
                // model does that, and since v2.9.2 the rest of what a tab change involves.
                val go: (Screen) -> Unit = { target -> viewModel.selectTab(target) }
                val itemColors = NavigationBarItemDefaults.colors(
                    selectedIconColor = if (dark) c.onNavy else c.navy,
                    selectedTextColor = c.navyDark,
                    indicatorColor = if (dark) c.navy else c.lightAccent,
                    unselectedIconColor = c.blueGray,
                    unselectedTextColor = c.blueGray
                )
                NavigationBar(containerColor = c.card) {
                    NavigationBarItem(
                        selected = onButtonTab,
                        onClick = { go(Screen.SCANNER) },
                        icon = { Icon(Icons.Filled.Bluetooth, contentDescription = null) },
                        label = { Text("Button") },
                        colors = itemColors
                    )
                    NavigationBarItem(
                        selected = screen == Screen.RALLY,
                        onClick = { go(Screen.RALLY) },
                        icon = { Icon(Icons.Filled.Speed, contentDescription = null) },
                        label = { Text("Unit") },
                        colors = itemColors
                    )
                    NavigationBarItem(
                        selected = screen == Screen.CALC,
                        onClick = { go(Screen.CALC) },
                        icon = { Icon(Icons.Outlined.Calculate, contentDescription = null) },
                        label = { Text("Calculator") },
                        colors = itemColors
                    )
                }
            }
        ) { innerPadding ->
            Column(modifier = Modifier.fillMaxSize().padding(innerPadding)) {
                // The beacon's status card has nothing to say about the rally computer, and on that screen it
                // only pushes the unit's own page down the display.
                if (screen != Screen.RALLY && screen != Screen.CALC) Card(
                    modifier = Modifier.fillMaxWidth().padding(8.dp),
                    colors = CardDefaults.cardColors(containerColor = c.card)
                ) {
                    Row(modifier = Modifier.fillMaxWidth().padding(12.dp), verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.SpaceBetween) {
                        Column(modifier = Modifier.weight(1f)) {
                            // Every line is capped, so the card is the same height in every state and nothing below
                            // it jumps when a long state name replaces a short one.
                            // A battery reading only means anything once the beacon has answered: before that this
                            // showed the last advertised value as though it were live.
                            Text(
                                stateLabel(connState) + if (connState == ConnectionState.READY)
                                    batteryPercent?.let { "  \u00b7  $it%" } ?: "" else "",
                                fontWeight = FontWeight.Medium, color = c.navyDark, maxLines = 1, overflow = TextOverflow.Ellipsis
                            )
                            // The address on its own line: beside the battery it was wide enough to be cut off,
                            // and "No button connected" under "Not connected" only said it twice.
                            Text(
                                connectedAddress ?: "",
                                color = c.accent,
                                style = MaterialTheme.typography.bodySmall, minLines = 1, maxLines = 1, overflow = TextOverflow.Ellipsis
                            )
                            // Two lines are always reserved so a short or a wrapping message does not change the card's height.
                            Text(viewModel.statusMessage, style = MaterialTheme.typography.bodySmall, color = c.blueGray, minLines = 2, maxLines = 2, overflow = TextOverflow.Ellipsis)
                        }
                        Row(horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                            if (connState != ConnectionState.DISCONNECTED) {
                                OutlinedButton(onClick = { viewModel.refreshBattery() }, enabled = connState == ConnectionState.READY) { Text("Batt") }
                                // Before the login finishes there is no connection to drop yet, so the same button
                                // cancels the attempt and says that is what it does.
                                Button(onClick = { viewModel.disconnect() }, colors = alturaButtonColors(danger = true)) {
                                    Text(if (connState == ConnectionState.READY) "Disconnect" else "Cancel")
                                }
                            }
                        }
                    }
                }
                when (screen) {
                    Screen.SCANNER -> ScannerPane(viewModel, scannedBeacons, isScanning, connectedAddress, onRequestPermissions)
                    Screen.CONFIG -> ConfigPane(viewModel, connState, results, logs)
                    Screen.MONITOR -> MonitorPane(viewModel, monitor, connectedAddress)
                    Screen.RALLY -> RallyComputerPane(viewModel, dark)
                    Screen.CALC -> TimeCalcPane(viewModel, dark)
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
                title = { Text("Altura $version") },
                text = {
                    // v2.9.2: scrolls. With the fuller privacy text below, a small phone or a large
                    // font setting would otherwise cut the bottom of this off with no way to reach it.
                    Column(
                        modifier = Modifier.verticalScroll(rememberScrollState()),
                        verticalArrangement = Arrangement.spacedBy(10.dp)
                    ) {
                        Text("Configures the Altura Button, the Bluetooth driver / co-driver button; opens the Altura Rally Computer's own pages over its Wi-Fi hotspot; and includes a rally time calculator.", style = MaterialTheme.typography.bodySmall, color = c.navyDark)
                        // v2.9.2: this said the app talks only to the button, over Bluetooth, which stopped
                        // being true when the Unit tab arrived, and that passwords stay on this phone,
                        // which Android's backup did not honour until it was switched off for this app.
                        Text("Privacy: the app talks to your Altura Button over Bluetooth and to your unit over the unit's own Wi-Fi hotspot. The map on the unit's pages is loaded from the internet (OpenStreetMap and unpkg.com) when this phone has data. Altura collects nothing and the app sends nothing to Altura. Button passwords, the unit's Wi-Fi password and calculator history are kept in this app on this phone only, and are left out of Android's backup.", style = MaterialTheme.typography.bodySmall, color = c.navyDark)
                        Text("Factory password: AA14061112", style = MaterialTheme.typography.bodySmall, color = c.navyDark)
                        Text("Theme", fontWeight = FontWeight.SemiBold, style = MaterialTheme.typography.bodySmall, color = c.navyDark)
                        Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                            ThemeMode.values().forEach { mode ->
                                val label = when (mode) { ThemeMode.SYSTEM -> "Auto"; ThemeMode.DARK -> "Dark"; ThemeMode.LIGHT -> "Light" }
                                if (viewModel.themeMode == mode) {
                                    Button(
                                        onClick = { viewModel.setTheme(mode) },
                                        contentPadding = PaddingValues(horizontal = 14.dp),
                                        colors = ButtonDefaults.buttonColors(containerColor = c.navy, contentColor = c.onNavy)
                                    ) { Text(label) }
                                } else {
                                    OutlinedButton(
                                        onClick = { viewModel.setTheme(mode) },
                                        contentPadding = PaddingValues(horizontal = 14.dp)
                                    ) { Text(label) }
                                }
                            }
                        }
                        Text("Altura Rally Engineering\nEmail: hack.jason@gmail.com\nPhone: 1-262-498-4425\nEffective date: December 1, 2026", style = MaterialTheme.typography.bodySmall, color = c.blueGray)
                    }
                },
                confirmButton = {
                    Button(onClick = { showAbout = false }, colors = alturaButtonColors()) { Text("OK") }
                }
            )
        }
        viewModel.infoDialog?.let { info ->
            AlertDialog(
                onDismissRequest = { viewModel.infoDialog = null },
                title = { Text(info.title) },
                // v2.9.2: scrolls, for a long list of changes on a small screen.
                text = { Text(info.text, modifier = Modifier.verticalScroll(rememberScrollState())) },
                confirmButton = {
                    Button(onClick = { viewModel.infoDialog = null }, colors = alturaButtonColors()) { Text("OK") }
                }
            )
        }
        viewModel.confirmRequest?.let { req ->
            AlertDialog(
                onDismissRequest = { viewModel.confirmRequest = null; req.onCancel() },
                title = { Text(req.title) },
                text = {
                    Column(modifier = Modifier.verticalScroll(rememberScrollState())) {
                        Text(req.text, style = MaterialTheme.typography.bodySmall, color = c.blueGray)
                        req.rows.forEachIndexed { i, row ->
                            if (i == 0) Spacer(modifier = Modifier.height(12.dp))
                            Row(
                                modifier = Modifier.fillMaxWidth().padding(vertical = 7.dp),
                                horizontalArrangement = Arrangement.SpaceBetween
                            ) {
                                Text(row.label, style = MaterialTheme.typography.bodySmall, color = c.blueGray)
                                Text(
                                    row.from + "  \u2192  " + row.to,
                                    style = MaterialTheme.typography.bodySmall,
                                    fontFamily = FontFamily.Monospace,
                                    color = c.navyDark,
                                    textAlign = TextAlign.End,
                                    modifier = Modifier.padding(start = 10.dp)
                                )
                            }
                            if (i < req.rows.lastIndex) {
                                Box(modifier = Modifier.fillMaxWidth().height(1.dp).background(c.lightAccent))
                            }
                        }
                        req.caution?.let {
                            Spacer(modifier = Modifier.height(13.dp))
                            Box(
                                modifier = Modifier
                                    .background(c.amber, RoundedCornerShape(11.dp))
                                    .padding(horizontal = 13.dp, vertical = 11.dp)
                            ) {
                                Text(it, style = MaterialTheme.typography.bodySmall, color = c.onAmberWarn)
                            }
                        }
                    }
                },
                confirmButton = {
                    Button(
                        onClick = { viewModel.confirmRequest = null; req.onConfirm() },
                        colors = alturaButtonColors(danger = req.danger)
                    ) { Text(req.confirmLabel) }
                },
                dismissButton = {
                    TextButton(onClick = { viewModel.confirmRequest = null; req.onCancel() }) { Text(req.cancelLabel) }
                }
            )
        }
    }
}

@Composable
private fun PasswordPrompt(viewModel: BeaconViewModel, beacon: ScannedBeacon) {
    val c = LocalAltura.current
    AlertDialog(
        onDismissRequest = { viewModel.cancelConnect() },
        title = { Text("Password required") },
        text = {
            Column(modifier = Modifier.verticalScroll(rememberScrollState())) {
                Text(
                    "${beacon.name}  \u00b7  ${beacon.address}",
                    style = MaterialTheme.typography.bodySmall,
                    fontFamily = FontFamily.Monospace,
                    color = c.blueGray
                )
                Spacer(modifier = Modifier.height(8.dp))
                OutlinedTextField(
                    value = viewModel.promptPassword,
                    onValueChange = { viewModel.promptPassword = it; viewModel.promptError = null },
                    singleLine = true,
                    label = { Text("Current password") },
                    isError = viewModel.promptError != null
                )
                viewModel.promptError?.let { Text(it, color = c.red, style = MaterialTheme.typography.bodySmall) }
                viewModel.promptHint?.let {
                    Spacer(modifier = Modifier.height(8.dp))
                    Box(
                        modifier = Modifier
                            .background(c.lightAccent, RoundedCornerShape(11.dp))
                            .padding(horizontal = 12.dp, vertical = 10.dp)
                    ) {
                        Text(it, color = c.navyDark, fontWeight = FontWeight.SemiBold, style = MaterialTheme.typography.bodySmall)
                    }
                }
                Spacer(modifier = Modifier.height(8.dp))
                Text(
                    "Enter the button's current password (digits 0-9, A-F). Factory default: ${HolyiotProtocol.DEFAULT_PASSWORD_HEX}. " +
                        "Trailing 00 pairs can be left off. A wrong password changes nothing.",
                    style = MaterialTheme.typography.bodySmall,
                    color = c.blueGray
                )
            }
        },
        confirmButton = { Button(onClick = { viewModel.confirmConnect() }, colors = alturaButtonColors()) { Text("Connect") } },
        dismissButton = { TextButton(onClick = { viewModel.cancelConnect() }) { Text("Cancel") } }
    )
}

@Composable
private fun ScannerPane(viewModel: BeaconViewModel, scannedBeacons: List<ScannedBeacon>, isScanning: Boolean, connectedAddress: String?, onRequestPermissions: () -> Unit) {
    val c = LocalAltura.current
    val ble = viewModel.bleManager
    val base = if (viewModel.showAllDevices) scannedBeacons else scannedBeacons.filter { it.isHolyiot }
    val query = viewModel.scanFilter.trim()
    val shown = if (query.isEmpty()) base else base.filter {
        it.name.contains(query, ignoreCase = true) ||
            it.address.replace(":", "").contains(query.replace(":", ""), ignoreCase = true)
    }
    // v2.9.4: a button switched off, carried away or connected to by something else stayed in the
    // list with its last signal bars for the whole scan, looking exactly like one that is there.
    var nowMs by remember { mutableLongStateOf(android.os.SystemClock.elapsedRealtime()) }
    LaunchedEffect(isScanning) {
        while (isScanning) {
            nowMs = android.os.SystemClock.elapsedRealtime()
            kotlinx.coroutines.delay(1000)
        }
    }
    Column(modifier = Modifier.fillMaxSize().padding(horizontal = 12.dp)) {
        Button(
            onClick = { if (isScanning) ble.stopScan() else onRequestPermissions() },
            modifier = Modifier.fillMaxWidth(),
            colors = ButtonDefaults.buttonColors(containerColor = c.navy, contentColor = c.onNavy)
        ) {
            Text(if (isScanning) "Stop Scan" else "Scan Buttons")
        }
        // The filter and the scope of the list belong together, so they share a row. The checkbox that used
        // to carry "Show all Bluetooth devices" was a third control in its own line saying the same thing.
        Row(verticalAlignment = Alignment.CenterVertically, modifier = Modifier.padding(top = 10.dp)) {
            OutlinedTextField(
                value = viewModel.scanFilter,
                onValueChange = { viewModel.scanFilter = it },
                modifier = Modifier.weight(1f),
                singleLine = true,
                label = { Text("Search name or MAC") },
                trailingIcon = {
                    if (viewModel.scanFilter.isNotEmpty()) {
                        TextButton(onClick = { viewModel.scanFilter = "" }) { Text("Clear") }
                    }
                },
                colors = fieldColors()
            )
            Spacer(modifier = Modifier.width(8.dp))
            val allLabel = if (viewModel.showAllDevices) "Showing every Bluetooth device" else "Showing Altura buttons only"
            if (viewModel.showAllDevices) {
                Button(
                    onClick = { viewModel.showAllDevices = false },
                    colors = alturaButtonColors(),
                    contentPadding = PaddingValues(horizontal = 16.dp),
                    modifier = Modifier.semantics { contentDescription = allLabel }
                ) { Text("All") }
            } else {
                OutlinedButton(
                    onClick = { viewModel.showAllDevices = true },
                    contentPadding = PaddingValues(horizontal = 16.dp),
                    modifier = Modifier.semantics { contentDescription = allLabel }
                ) { Text("All") }
            }
        }
        if (viewModel.showAllDevices) {
            Text(
                "Every Bluetooth device nearby is listed. Tap All again for Altura buttons only.",
                style = MaterialTheme.typography.bodySmall,
                color = c.blueGray,
                modifier = Modifier.padding(top = 6.dp, start = 2.dp)
            )
        }
        Spacer(modifier = Modifier.height(8.dp))
        if (shown.isEmpty()) {
            // An empty list used to be a grey sentence under the search box. It is the whole screen, so it
            // says what is happening and what to do about it.
            // v2.9.3: two different things can empty the list - the scope (All off) and the search
            // box - and the hint used to blame the scope for both, telling you to tap All when All
            // was already on.
            val hidden = scannedBeacons.size - base.size
            val searchHides = query.isNotEmpty() && base.isNotEmpty()
            Column(
                modifier = Modifier.fillMaxSize().padding(bottom = 72.dp),
                verticalArrangement = Arrangement.Center,
                horizontalAlignment = Alignment.CenterHorizontally
            ) {
                Box(
                    modifier = Modifier.size(76.dp).border(2.dp, c.track, CircleShape),
                    contentAlignment = Alignment.Center
                ) {
                    Box(modifier = Modifier.size(16.dp).background(if (isScanning) c.accent else c.track, CircleShape))
                }
                Spacer(modifier = Modifier.height(18.dp))
                Text(
                    if (searchHides) "No match" else if (isScanning) "Listening for buttons" else "Nothing found yet",
                    style = MaterialTheme.typography.titleMedium,
                    color = c.navyDark
                )
                Spacer(modifier = Modifier.height(5.dp))
                Text(
                    when {
                        searchHides -> "Nothing here matches \u201c" + query + "\u201d. Clear the search to see " +
                            base.size + (if (base.size == 1) " device." else " devices.")
                        !isScanning -> "Tap Scan Buttons to look for your Altura Button."
                        hidden > 0 -> "Press the button once to wake it. $hidden other Bluetooth device" +
                            (if (hidden == 1) " is" else "s are") + " hidden \u2014 tap All to show " +
                            (if (hidden == 1) "it." else "them.")
                        else -> "Press the button once to wake it."
                    },
                    style = MaterialTheme.typography.bodySmall,
                    color = c.blueGray,
                    textAlign = TextAlign.Center
                )
            }
        }
        LazyColumn(modifier = Modifier.fillMaxSize(), verticalArrangement = Arrangement.spacedBy(8.dp)) {
            items(shown, key = { it.address }) { beacon ->
                val connectedToThis = connectedAddress == beacon.address
                // Not heard for a while: dimmed and said in words. Nothing is removed from the list -
                // a card that disappears under a finger is worse than one that says it is stale.
                val silentMs = if (beacon.lastSeenMs == 0L) 0L else (nowMs - beacon.lastSeenMs).coerceAtLeast(0L)
                val stale = isScanning && !connectedToThis && silentMs > 8_000L
                Card(
                    modifier = Modifier.fillMaxWidth().alpha(if (stale) 0.55f else 1f),
                    colors = CardDefaults.cardColors(containerColor = c.card)
                ) {
                    Column(modifier = Modifier.fillMaxWidth().padding(12.dp)) {
                        Row(verticalAlignment = Alignment.Top) {
                            Column(modifier = Modifier.weight(1f)) {
                                Row(verticalAlignment = Alignment.CenterVertically) {
                                    Text(beacon.name, fontWeight = FontWeight.Bold, color = c.navyDark)
                                    if (connectedToThis) {
                                        Spacer(modifier = Modifier.width(7.dp))
                                        Text(
                                            "CONNECTED",
                                            style = MaterialTheme.typography.labelSmall,
                                            fontWeight = FontWeight.Bold,
                                            color = c.onNavy,
                                            modifier = Modifier
                                                .background(c.navy, RoundedCornerShape(5.dp))
                                                .padding(horizontal = 6.dp, vertical = 2.dp)
                                        )
                                    }
                                }
                                Text(
                                    beacon.address,
                                    style = MaterialTheme.typography.bodySmall,
                                    fontFamily = FontFamily.Monospace,
                                    color = c.blueGray
                                )
                            }
                            // "RSSI: -85 dBm" is a number you have to translate. Bars are the translation.
                            Row(verticalAlignment = Alignment.CenterVertically) {
                                SignalBars(if (stale) null else beacon.rssi)
                                beacon.batteryPercent?.let {
                                    Spacer(modifier = Modifier.width(8.dp))
                                    Text("$it%", style = MaterialTheme.typography.bodySmall, fontWeight = FontWeight.SemiBold, color = c.accent)
                                }
                            }
                        }
                        val details = listOfNotNull(
                            beacon.frameMode?.label,
                            beacon.frame?.let { "Major ${it.major}" },
                            beacon.frame?.let { "Minor ${it.minor}" },
                            beacon.intervalStep?.let { HolyiotProtocol.INTERVAL_LABELS[it] },
                            beacon.txStep?.let { "TX step $it" },
                            beacon.frame?.let { "1 m ${it.measuredPower} dBm" }
                        )
                        if (details.isNotEmpty()) {
                            Spacer(modifier = Modifier.height(8.dp))
                            // Chunked rather than wrapped: no experimental layout, and three short facts fit.
                            details.chunked(3).forEach { line ->
                                Row(
                                    horizontalArrangement = Arrangement.spacedBy(5.dp),
                                    modifier = Modifier.padding(bottom = 4.dp)
                                ) { line.forEach { DetailChip(it) } }
                            }
                        }
                        beacon.frame?.let {
                            Text(
                                "UUID " + formatUuid(it.uuidHex),
                                style = MaterialTheme.typography.bodySmall,
                                fontFamily = FontFamily.Monospace,
                                color = c.blueGray
                            )
                        }
                        if (connectedToThis) {
                            Spacer(modifier = Modifier.height(6.dp))
                            Text(
                                "Connected, so it is not broadcasting. Disconnect to run a button test.",
                                style = MaterialTheme.typography.bodySmall,
                                color = c.blueGray
                            )
                        } else if (stale) {
                            Spacer(modifier = Modifier.height(6.dp))
                            Text(
                                "Not heard for " + (silentMs / 1000L) + " s. Out of range, switched off, or " +
                                    "something else has connected to it.",
                                style = MaterialTheme.typography.bodySmall,
                                color = c.blueGray
                            )
                        }
                        Spacer(modifier = Modifier.height(8.dp))
                        Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                            if (connectedToThis) {
                                // v2.3.1: this card used to carry two dead buttons while the only live actions
                                // sat in the top bar and the status card - the card for the button you are
                                // connected to was the one thing on screen you could not act on. Connecting
                                // again and testing a beacon that has stopped broadcasting are still not
                                // things to offer, so the two actions that do apply take their place.
                                Button(
                                    onClick = { viewModel.screen = Screen.CONFIG },
                                    colors = alturaButtonColors()
                                ) { Text("Config") }
                                OutlinedButton(
                                    onClick = { viewModel.disconnect() },
                                    colors = ButtonDefaults.outlinedButtonColors(contentColor = c.red),
                                    border = androidx.compose.foundation.BorderStroke(1.dp, c.red)
                                ) { Text("Disconnect") }
                            } else {
                                Button(
                                    onClick = { viewModel.requestConnect(beacon) },
                                    colors = alturaButtonColors()
                                ) { Text("Connect") }
                                // Only an Altura button has a button field to watch; on anything else this
                                // screen is just a listener, so it says so.
                                OutlinedButton(onClick = { viewModel.openMonitor(beacon) }) {
                                    Text(if (beacon.isHolyiot) "Button Test" else "Listen")
                                }
                            }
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
    // v2.4.0: one value is edited at a time, in a dialog, so the list can show what every setting is now.
    var editing by remember { mutableStateOf<EditTarget?>(null) }

    Column(modifier = Modifier.fillMaxSize()) {
        LazyColumn(
            modifier = Modifier.weight(1f).padding(horizontal = 12.dp),
            verticalArrangement = Arrangement.spacedBy(2.dp)
        ) {
            item {
                if (ready) {
                    Text(
                        "Values are what the button is broadcasting now. Edits are held here and written when you " +
                        "tap Apply and disconnect.",
                        style = MaterialTheme.typography.bodySmall,
                        color = c.blueGray,
                        modifier = Modifier.padding(top = 2.dp, bottom = 8.dp)
                    )
                }
            }
            item {
                Card(modifier = Modifier.fillMaxWidth(), colors = CardDefaults.cardColors(containerColor = c.card)) {
                    Column(modifier = Modifier.fillMaxWidth().padding(12.dp)) {
                        Text("Altura setup", fontWeight = FontWeight.Bold, color = c.navyDark)
                        Text(
                            "Sets ADV interval to step ${HolyiotProtocol.DEFAULT_INTERVAL_STEP} (${HolyiotProtocol.INTERVAL_LABELS[HolyiotProtocol.DEFAULT_INTERVAL_STEP]}) " +
                                "and TX power to step ${HolyiotProtocol.DEFAULT_TX_STEP} (max) for use with the Altura Rally Computer. " +
                                "The rally computer pairs on the button's MAC address, so name, UUID, major and minor are not changed. " +
                                "Driver or co-driver is chosen on the rally computer's BUTTON screen.",
                            style = MaterialTheme.typography.bodySmall,
                            color = c.blueGray
                        )
                        Spacer(modifier = Modifier.height(6.dp))
                        Button(
                            onClick = { viewModel.applyAlturaPreset() },
                            enabled = controlsEnabled,
                            colors = alturaButtonColors()
                        ) { Text("Apply Altura setup") }
                    }
                }
            }

            item { SectionLabel("IDENTITY") }
            item {
                SettingRow("Name", viewModel.nameText, controlsEnabled, true, false, results[0x05], false, viewModel.isPending(0x05)) {
                    editing = EditTarget.TextValue(0x05, "Name", "1 to 12 plain characters. This is the name shown in the list on the Button tab.")
                }
            }
            item {
                SettingRow("Major", viewModel.majorText, controlsEnabled, false, false, results[0x03], false, viewModel.isPending(0x03)) {
                    editing = EditTarget.TextValue(0x03, "Major", "0 to 65535.")
                }
            }
            item {
                SettingRow("Minor", viewModel.minorText, controlsEnabled, false, true, results[0x04], false, viewModel.isPending(0x04)) {
                    editing = EditTarget.TextValue(0x04, "Minor", "0 to 65535.")
                }
            }

            item { SectionLabel("RADIO") }
            item {
                // v2.4.0: three states, one of which is always chosen - a button group says that, and the tap
                // is the choice, so there is nothing left for a Modify button to confirm.
                Card(
                    modifier = Modifier.fillMaxWidth(),
                    shape = RoundedCornerShape(topStart = 20.dp, topEnd = 20.dp, bottomStart = 5.dp, bottomEnd = 5.dp),
                    colors = CardDefaults.cardColors(containerColor = c.card)
                ) {
                    Column(modifier = Modifier.fillMaxWidth().padding(horizontal = 14.dp, vertical = 11.dp)) {
                        Text("Frame type", fontWeight = FontWeight.Medium, color = c.navyDark)
                        Spacer(modifier = Modifier.height(8.dp))
                        FrameModeSegments(viewModel.frameMode, controlsEnabled) { viewModel.chooseFrameMode(it) }
                        if (viewModel.isPending(0x2F)) PendingNote()
                        if (!viewModel.frameKnown) NotReadNote()
                        ResultLine(results[0x2F])
                    }
                }
            }
            item {
                SettingRow(
                    "TX power",
                    HolyiotProtocol.TX_LABELS[txIdx] + if (txIdx == HolyiotProtocol.DEFAULT_TX_STEP) "  —  Altura recommended" else "",
                    controlsEnabled, false, false, results[0x06], !viewModel.txKnown, viewModel.isPending(0x06)
                ) { editing = EditTarget.Stepper(true) }
            }
            item {
                SettingRow(
                    "Advertising interval",
                    HolyiotProtocol.INTERVAL_LABELS[intervalIdx] + if (intervalIdx == HolyiotProtocol.DEFAULT_INTERVAL_STEP) "  —  Altura recommended" else "",
                    controlsEnabled, false, false, results[0x07], !viewModel.intervalKnown, viewModel.isPending(0x07)
                ) { editing = EditTarget.Stepper(false) }
            }
            item {
                SettingRow("One metre RSSI", viewModel.rssi1mText, controlsEnabled, false, true, results[0x08], false, viewModel.isPending(0x08)) {
                    editing = EditTarget.TextValue(0x08, "One metre RSSI", "A signed value, -128 to 127. What the button reads at one metre.")
                }
            }

            item { SectionLabel("SECURITY") }
            item {
                SettingRow(
                    "Password",
                    "Logged in with ${viewModel.currentPassword}",
                    controlsEnabled, true, true, results[0x01], false
                ) { editing = EditTarget.Password }
            }

            item { SectionLabel("DEVICE") }
            item {
                SettingRow("MAC address", viewModel.macText, controlsEnabled, true, false, results[0x09], false) {
                    editing = EditTarget.TextValue(0x09, "MAC address", "Six pairs of hex digits. The rally computer pairs on this.")
                }
            }
            item {
                SettingRow("UUID", viewModel.uuidText, controlsEnabled, false, true, results[0x02], false, viewModel.isPending(0x02)) {
                    editing = EditTarget.TextValue(0x02, "UUID", "32 hex digits.")
                }
            }

            item {
                Card(
                    modifier = Modifier.fillMaxWidth().padding(top = 14.dp),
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
                    stringResource(id = R.string.company),
                    style = MaterialTheme.typography.labelSmall,
                    color = c.blueGray,
                    modifier = Modifier.fillMaxWidth().padding(vertical = 14.dp),
                    textAlign = TextAlign.Center
                )
            }
        }

        // Pinned: it used to sit at the end of a scroll, past the protocol log.
        Column(modifier = Modifier.fillMaxWidth().background(c.surface).padding(horizontal = 12.dp, vertical = 10.dp)) {
            Button(
                onClick = { viewModel.applyAndDisconnect() },
                enabled = connState != ConnectionState.DISCONNECTED && !viewModel.applying,
                modifier = Modifier.fillMaxWidth(),
                colors = alturaButtonColors()
            ) { Text(if (viewModel.applying) "Sending changes..." else "Apply and disconnect") }
        }
    }

    editing?.let { target ->
        ConfigEditDialog(viewModel, target, controlsEnabled, results) { editing = null }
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
            Row(modifier = Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.SpaceBetween, verticalAlignment = Alignment.Bottom) {
                Text(monitor.name, fontWeight = FontWeight.Bold, color = c.navyDark)
                Text(monitor.address, style = MaterialTheme.typography.bodySmall, fontFamily = FontFamily.Monospace, color = c.blueGray)
            }
            // The long explanation used to sit between the driver and the reading. One line does the job.
            Text(
                "Listening the same way the rally computer does.",
                style = MaterialTheme.typography.bodySmall,
                color = c.blueGray
            )
            if (connectedAddress == monitor.address) {
                Text("This beacon is connected, so it is not broadcasting. Disconnect first.", color = c.blueGray, style = MaterialTheme.typography.bodySmall)
            }
        }
        item {
            // The same condition decides the card's colour and what can be read on top of it.
            val onAmber = live && (if (monitor.buttonKnown) monitor.pressed else monitor.differsNow)
            Card(
                modifier = Modifier.fillMaxWidth(),
                colors = CardDefaults.cardColors(containerColor = if (onAmber) c.amber else c.card)
            ) {
                Column(modifier = Modifier.fillMaxWidth().padding(vertical = 20.dp, horizontal = 16.dp), horizontalAlignment = Alignment.CenterHorizontally) {
                    Text(
                        when {
                            monitor.lastSeenMs == 0L -> "WAITING"
                            !live -> "SILENT"
                            monitor.buttonKnown && monitor.pressed -> "PRESSED"
                            monitor.buttonKnown -> "RELEASED"
                            monitor.differsNow -> "CHANGE DETECTED"
                            else -> "BROADCASTING"
                        },
                        style = MaterialTheme.typography.titleLarge,
                        fontWeight = FontWeight.Bold,
                        // Waiting and silent are states, not faults: red is kept for a real one.
                        color = if (!live) c.blueGray else c.navyDark
                    )
                    if (monitor.buttonKnown) {
                        // The count is what you walk away from the car to read, so it is the biggest thing here.
                        Text(
                            "${monitor.pressCount}",
                            style = MaterialTheme.typography.displayMedium,
                            fontWeight = FontWeight.Bold,
                            color = if (!live) c.blueGray else c.navyDark
                        )
                        Text(
                            "PRESSES COUNTED",
                            style = MaterialTheme.typography.labelSmall,
                            fontWeight = FontWeight.Bold,
                            color = if (!live) c.blueGray else c.navyDark
                        )
                        Spacer(modifier = Modifier.height(8.dp))
                        Text(
                            if (!live && monitor.lastSeenMs != 0L) {
                                "Nothing heard for ${"%.1f".format(java.util.Locale.US, silentMs / 1000f)} s. Out of range, asleep, or something connected to it."
                            } else {
                                "Counted the way the rally computer counts them, one per 300 ms. A tap shorter than the advertising interval can be missed."
                            },
                            style = MaterialTheme.typography.bodySmall,
                            color = if (!live) c.blueGray else c.navyDark,
                            textAlign = TextAlign.Center
                        )
                    } else {
                        Text(
                            "${monitor.changeCount}",
                            style = MaterialTheme.typography.displayMedium,
                            fontWeight = FontWeight.Bold,
                            color = if (!live) c.blueGray else c.navyDark
                        )
                        Text(
                            "CHANGES SEEN",
                            style = MaterialTheme.typography.labelSmall,
                            fontWeight = FontWeight.Bold,
                            color = if (!live) c.blueGray else c.navyDark
                        )
                    }
                }
            }
        }
        item {
            // The three numbers that were crammed into one line under the reading.
            Row(modifier = Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                StatTile("PACKETS/S") {
                    Text(
                        "%.1f".format(java.util.Locale.US, if (live) monitor.packetsPerSecond else 0f),
                        style = MaterialTheme.typography.titleMedium, fontWeight = FontWeight.Bold,
                        color = if (live) c.navyDark else c.blueGray
                    )
                }
                StatTile("SIGNAL") {
                    Row(verticalAlignment = Alignment.CenterVertically) {
                        SignalBars(if (live) monitor.rssi else null)
                        Spacer(modifier = Modifier.width(6.dp))
                        Text(
                            if (live) "${monitor.rssi ?: "--"}" else "--",
                            style = MaterialTheme.typography.titleMedium, fontWeight = FontWeight.Bold,
                            color = if (live) c.navyDark else c.blueGray
                        )
                    }
                }
                StatTile("LAST HEARD") {
                    Text(
                        if (silentMs < 0) "never" else "${"%.1f".format(java.util.Locale.US, silentMs / 1000f)} s",
                        style = MaterialTheme.typography.titleMedium, fontWeight = FontWeight.Bold,
                        color = if (live) c.navyDark else c.blueGray
                    )
                }
            }
        }
        // A beacon with no button field cannot drive the rally computer at all, which is too important to
        // leave as one red line in the middle of the reading.
        if (!monitor.buttonKnown && monitor.lastSeenMs != 0L) {
            item {
                Card(
                    modifier = Modifier.fillMaxWidth(),
                    colors = CardDefaults.cardColors(containerColor = c.card),
                    border = androidx.compose.foundation.BorderStroke(1.dp, c.red)
                ) {
                    Column(modifier = Modifier.padding(13.dp)) {
                        Text("Not usable as a button", fontWeight = FontWeight.Bold, color = c.red)
                        Spacer(modifier = Modifier.height(4.dp))
                        Text(
                            "This beacon carries no button field in its broadcast, so the rally computer cannot pair with it as it is. " +
                                "Open Config and apply the Altura setup, or use a different button.",
                            style = MaterialTheme.typography.bodySmall,
                            color = c.navyDark
                        )
                    }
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
    Text("Current value not read from the button.", style = MaterialTheme.typography.bodySmall, color = c.blueGray)
}

/** This row holds an edit the button has not been told about yet. */
@Composable
private fun PendingNote() {
    val c = LocalAltura.current
    Text(
        "Not sent yet \u2014 goes with Apply",
        style = MaterialTheme.typography.bodySmall,
        color = c.accent,
        fontWeight = FontWeight.SemiBold
    )
}

@Composable
private fun ResultLine(result: CommandResult?) {
    val c = LocalAltura.current
    when (result) {
        CommandResult.PENDING -> Text("Sent, waiting for the button...", style = MaterialTheme.typography.bodySmall, color = c.blueGray)
        CommandResult.OK -> Text("Accepted by the button", style = MaterialTheme.typography.bodySmall, color = c.green, fontWeight = FontWeight.SemiBold)
        CommandResult.REJECTED -> Text("Rejected by the button", style = MaterialTheme.typography.bodySmall, color = c.red, fontWeight = FontWeight.SemiBold)
        CommandResult.NO_ANSWER -> Text("No answer from the button. It may not have taken this.", style = MaterialTheme.typography.bodySmall, color = c.red, fontWeight = FontWeight.SemiBold)
        CommandResult.NOT_SENT -> Text("Not sent (the phone refused the write). Try again.", style = MaterialTheme.typography.bodySmall, color = c.red, fontWeight = FontWeight.SemiBold)
        null -> Unit
    }
}

@Composable
private fun fieldColors(): TextFieldColors {
    val c = LocalAltura.current
    return OutlinedTextFieldDefaults.colors(
        // Navy on the dark card was 1.8:1 - the focused field read fainter than an unfocused one.
        focusedBorderColor = c.accent,
        unfocusedBorderColor = c.blueGrayLight,
        cursorColor = c.navy,
        focusedTextColor = c.navyDark,
        unfocusedTextColor = c.navyDark
    )
}

/** Four bars for a signal, because -85 dBm is a number you have to translate first. */
@Composable
private fun SignalBars(rssi: Int?) {
    val c = LocalAltura.current
    val filled = when {
        rssi == null -> 0
        rssi >= -55 -> 4
        rssi >= -67 -> 3
        rssi >= -80 -> 2
        rssi >= -92 -> 1
        else -> 0
    }
    val label = rssi?.let { "Signal $filled of 4, $it dBm" } ?: "No signal"
    Row(
        modifier = Modifier.semantics { contentDescription = label },
        verticalAlignment = Alignment.Bottom,
        horizontalArrangement = Arrangement.spacedBy(2.dp)
    ) {
        for (i in 1..4) {
            Box(
                modifier = Modifier
                    .width(3.dp)
                    .height((3 + i * 3).dp)
                    .background(if (i <= filled) c.accent else c.track, RoundedCornerShape(1.dp))
            )
        }
    }
}

/** One fact off the broadcast. A row of these replaces a sentence of them joined by bullets. */
@Composable
private fun DetailChip(text: String) {
    val c = LocalAltura.current
    Text(
        text,
        style = MaterialTheme.typography.labelSmall,
        color = c.navyDark,
        modifier = Modifier
            .background(c.lightAccent, RoundedCornerShape(6.dp))
            .padding(horizontal = 7.dp, vertical = 3.dp)
    )
}

/** One live number on the button test screen, with its name above it. */
@Composable
private fun RowScope.StatTile(label: String, value: @Composable () -> Unit) {
    val c = LocalAltura.current
    Card(modifier = Modifier.weight(1f), colors = CardDefaults.cardColors(containerColor = c.card)) {
        Column(modifier = Modifier.padding(horizontal = 11.dp, vertical = 10.dp)) {
            Text(label, style = MaterialTheme.typography.labelSmall, color = c.blueGray)
            Spacer(modifier = Modifier.height(2.dp))
            value()
        }
    }
}

/** v2.4.0: what the edit dialog is open on. Frame type is not here: it commits from its own buttons. */
private sealed interface EditTarget {
    data class TextValue(val cmd: Int, val label: String, val help: String) : EditTarget
    data class Stepper(val isTx: Boolean) : EditTarget
    object Password : EditTarget
}

private fun editText(vm: BeaconViewModel, cmd: Int): String = when (cmd) {
    0x03 -> vm.majorText
    0x04 -> vm.minorText
    0x05 -> vm.nameText
    0x09 -> vm.macText
    0x02 -> vm.uuidText
    0x08 -> vm.rssi1mText
    else -> ""
}

private fun setEditText(vm: BeaconViewModel, cmd: Int, v: String) {
    when (cmd) {
        0x03 -> vm.majorText = v
        0x04 -> vm.minorText = v
        0x05 -> vm.nameText = v
        0x09 -> vm.macText = v
        0x02 -> vm.uuidText = v
        0x08 -> vm.rssi1mText = v
    }
}

/** v2.7.0: only the MAC still goes out from its own row. Everything else waits for Apply. */
private fun sendEdit(vm: BeaconViewModel, cmd: Int) {
    if (cmd == 0x09) vm.modifyMac()
}

/** A run of settings under one name. */
@Composable
private fun SectionLabel(text: String) {
    val c = LocalAltura.current
    Text(
        text,
        style = MaterialTheme.typography.labelSmall,
        fontWeight = FontWeight.SemiBold,
        color = c.accent,
        modifier = Modifier.padding(start = 6.dp, top = 14.dp, bottom = 6.dp)
    )
}

/**
 * One setting: its name, and what the beacon currently has. Tapping opens the dialog that edits it.
 * The ends of a run get the big corners, so a group reads as one block without a divider between rows.
 */
@Composable
private fun SettingRow(
    label: String,
    value: String,
    enabled: Boolean,
    isFirst: Boolean,
    isLast: Boolean,
    result: CommandResult?,
    notRead: Boolean,
    pending: Boolean = false,
    onClick: () -> Unit
) {
    val c = LocalAltura.current
    val big = 20.dp
    val small = 5.dp
    Card(
        modifier = Modifier.fillMaxWidth(),
        shape = RoundedCornerShape(
            topStart = if (isFirst) big else small,
            topEnd = if (isFirst) big else small,
            bottomStart = if (isLast) big else small,
            bottomEnd = if (isLast) big else small
        ),
        colors = CardDefaults.cardColors(containerColor = c.card)
    ) {
        Column(
            modifier = Modifier
                .fillMaxWidth()
                .clickable(enabled = enabled, onClick = onClick)
                .alpha(if (enabled) 1f else 0.5f)
                .padding(horizontal = 14.dp, vertical = 10.dp)
        ) {
            Text(label, fontWeight = FontWeight.Medium, color = c.navyDark)
            Text(
                value.ifBlank { "Not read from the button" },
                style = MaterialTheme.typography.bodySmall,
                color = c.blueGray,
                maxLines = 1,
                overflow = TextOverflow.Ellipsis
            )
            if (notRead) NotReadNote()
            if (pending) PendingNote() else ResultLine(result)
        }
    }
}

/** The three frame types as one connected control. Tapping chooses; Apply writes it. */
@Composable
private fun FrameModeSegments(selected: BeaconFrameMode, enabled: Boolean, onSelect: (BeaconFrameMode) -> Unit) {
    val modes = BeaconFrameMode.entries
    Row(modifier = Modifier.fillMaxWidth().alpha(if (enabled) 1f else 0.5f)) {
        modes.forEachIndexed { i, mode ->
            val shape = RoundedCornerShape(
                topStart = if (i == 0) 22.dp else 0.dp,
                bottomStart = if (i == 0) 22.dp else 0.dp,
                topEnd = if (i == modes.size - 1) 22.dp else 0.dp,
                bottomEnd = if (i == modes.size - 1) 22.dp else 0.dp
            )
            if (mode == selected) {
                Button(
                    onClick = { onSelect(mode) },
                    enabled = enabled,
                    shape = shape,
                    colors = alturaButtonColors(),
                    contentPadding = PaddingValues(horizontal = 2.dp),
                    modifier = Modifier.weight(1f)
                ) { Text(mode.label, style = MaterialTheme.typography.bodySmall, maxLines = 1) }
            } else {
                OutlinedButton(
                    onClick = { onSelect(mode) },
                    enabled = enabled,
                    shape = shape,
                    contentPadding = PaddingValues(horizontal = 2.dp),
                    modifier = Modifier.weight(1f)
                ) { Text(mode.label, style = MaterialTheme.typography.bodySmall, maxLines = 1) }
            }
        }
    }
}

/**
 * Edits one setting. The value lives in the view model so the encode check can run against it while you
 * type; Cancel puts back what was there when the dialog opened. Send is dead until the value is legal,
 * which is the whole point: the beacon used to be the thing that told you it was not.
 */
@Composable
private fun ConfigEditDialog(
    viewModel: BeaconViewModel,
    target: EditTarget,
    enabled: Boolean,
    results: Map<Int, CommandResult>,
    onClose: () -> Unit
) {
    val c = LocalAltura.current
    when (target) {
        is EditTarget.TextValue -> {
            val original = remember(target) { editText(viewModel, target.cmd) }
            val error = viewModel.fieldError(target.cmd)
            val cancel = { setEditText(viewModel, target.cmd, original); onClose() }
            AlertDialog(
                onDismissRequest = cancel,
                title = { Text(target.label) },
                text = {
                    Column {
                        OutlinedTextField(
                            value = editText(viewModel, target.cmd),
                            onValueChange = { setEditText(viewModel, target.cmd, it) },
                            singleLine = true,
                            isError = error != null,
                            modifier = Modifier.fillMaxWidth(),
                            colors = fieldColors()
                        )
                        Spacer(modifier = Modifier.height(6.dp))
                        Text(
                            error ?: target.help,
                            style = MaterialTheme.typography.bodySmall,
                            color = if (error != null) c.red else c.blueGray
                        )
                    }
                },
                confirmButton = {
                    Button(
                        onClick = { if (target.cmd == 0x09) sendEdit(viewModel, 0x09); onClose() },
                        enabled = enabled && error == null,
                        colors = alturaButtonColors()
                    ) { Text(if (target.cmd == 0x09) "Send" else "Set") }
                },
                dismissButton = { TextButton(onClick = cancel) { Text("Cancel") } }
            )
        }

        is EditTarget.Stepper -> {
            val labels = if (target.isTx) HolyiotProtocol.TX_LABELS else HolyiotProtocol.INTERVAL_LABELS
            val recommended = if (target.isTx) HolyiotProtocol.DEFAULT_TX_STEP else HolyiotProtocol.DEFAULT_INTERVAL_STEP
            val committed = Math.round(if (target.isTx) viewModel.txPowerStep else viewModel.intervalStep).coerceIn(0, 6)
            // Local until Send, so stepping from 0 to 6 is one write and not six.
            var step by remember(target) { mutableIntStateOf(committed) }
            // v2.9.3: when the button's own value was not read, the one shown is a placeholder and
            // setting it is a real edit.
            val known = if (target.isTx) viewModel.txKnown else viewModel.intervalKnown
            AlertDialog(
                onDismissRequest = onClose,
                title = { Text(if (target.isTx) "TX power" else "Advertising interval") },
                text = {
                    Column(horizontalAlignment = Alignment.CenterHorizontally, modifier = Modifier.fillMaxWidth()) {
                        Row(
                            modifier = Modifier.fillMaxWidth(),
                            verticalAlignment = Alignment.CenterVertically,
                            horizontalArrangement = Arrangement.SpaceBetween
                        ) {
                            StepButton("−", enabled && step > 0) { step = (step - 1).coerceAtLeast(0) }
                            Text(
                                labels[step],
                                style = MaterialTheme.typography.headlineSmall,
                                fontWeight = FontWeight.Bold,
                                color = c.navyDark,
                                textAlign = TextAlign.Center,
                                modifier = Modifier.weight(1f).padding(horizontal = 6.dp)
                            )
                            StepButton("+", enabled && step < 6) { step = (step + 1).coerceAtMost(6) }
                        }
                        Spacer(modifier = Modifier.height(14.dp))
                        Row(modifier = Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(4.dp)) {
                            for (i in 0..6) {
                                Box(
                                    modifier = Modifier
                                        .weight(1f)
                                        .height(6.dp)
                                        .background(if (i <= step) c.accent else c.track, RoundedCornerShape(3.dp))
                                )
                            }
                        }
                        Spacer(modifier = Modifier.height(12.dp))
                        Text(
                            if (step == recommended) {
                                "This is what the rally computer expects."
                            } else {
                                "Altura recommends ${labels[recommended]}."
                            },
                            style = MaterialTheme.typography.bodySmall,
                            color = if (step == recommended) c.green else c.blueGray,
                            textAlign = TextAlign.Center
                        )
                    }
                },
                confirmButton = {
                    Button(
                        onClick = {
                            if (target.isTx) viewModel.setTxStep(step) else viewModel.setIntervalStep(step)
                            onClose()
                        },
                        enabled = enabled && (step != committed || !known),
                        colors = alturaButtonColors()
                    ) { Text("Set") }
                },
                dismissButton = { TextButton(onClick = onClose) { Text("Cancel") } }
            )
        }

        EditTarget.Password -> {
            val cancel = {
                viewModel.newPasswordText = ""
                viewModel.confirmPasswordText = ""
                viewModel.passwordError = null
                onClose()
            }
            AlertDialog(
                onDismissRequest = cancel,
                title = { Text("Change password") },
                text = {
                    Column(modifier = Modifier.verticalScroll(rememberScrollState())) {
                        Text(
                            "Logged in with ${viewModel.currentPassword}, stored on the button as " +
                                HolyiotProtocol.storedPasswordForm(viewModel.currentPassword) + ".",
                            style = MaterialTheme.typography.bodySmall,
                            color = c.blueGray
                        )
                        Spacer(modifier = Modifier.height(10.dp))
                        OutlinedTextField(
                            value = viewModel.newPasswordText,
                            onValueChange = { viewModel.newPasswordText = it; viewModel.passwordError = null },
                            singleLine = true,
                            label = { Text("New password") },
                            modifier = Modifier.fillMaxWidth(),
                            colors = fieldColors()
                        )
                        Spacer(modifier = Modifier.height(6.dp))
                        OutlinedTextField(
                            value = viewModel.confirmPasswordText,
                            onValueChange = { viewModel.confirmPasswordText = it; viewModel.passwordError = null },
                            singleLine = true,
                            label = { Text("Repeat new password") },
                            isError = viewModel.passwordError != null,
                            modifier = Modifier.fillMaxWidth(),
                            colors = fieldColors()
                        )
                        Spacer(modifier = Modifier.height(6.dp))
                        viewModel.passwordError?.let {
                            Text(it, color = c.red, style = MaterialTheme.typography.bodySmall)
                            Spacer(modifier = Modifier.height(4.dp))
                        }
                        if (HolyiotProtocol.passwordHasLetters(viewModel.newPasswordText)) {
                            Text(
                                "Contains letters A-F: some beacon apps only accept digits, so you may not be able to type this password in one of those.",
                                color = c.red,
                                style = MaterialTheme.typography.bodySmall
                            )
                            Spacer(modifier = Modifier.height(4.dp))
                        }
                        Text(
                            "2 to 12 digits, an even count, 0-9 (A-F also work here), no 00 pair. Write the new one down before you send it.",
                            style = MaterialTheme.typography.bodySmall,
                            color = c.blueGray
                        )
                        ResultLine(results[0x01])
                    }
                },
                confirmButton = {
                    Button(
                        onClick = {
                            // changePassword() either sets passwordError, which belongs in this dialog, or
                            // raises its own confirmation, which must not open behind this one.
                            viewModel.changePassword()
                            if (viewModel.passwordError == null) onClose()
                        },
                        enabled = enabled && viewModel.newPasswordText.isNotBlank() && viewModel.confirmPasswordText.isNotBlank(),
                        colors = alturaButtonColors()
                    ) { Text("Change") }
                },
                dismissButton = { TextButton(onClick = cancel) { Text("Cancel") } }
            )
        }
    }
}

/** The connection state in words. The enum name belongs in the log, not on the driver's screen. */
private fun stateLabel(s: ConnectionState) = when (s) {
    ConnectionState.DISCONNECTED -> "Not connected"
    ConnectionState.CONNECTING -> "Connecting"
    ConnectionState.AUTHENTICATING -> "Logging in"
    ConnectionState.READY -> "Connected"
}

/** The filled brand button, with a disabled form that reads as disabled in both themes. */
@Composable
internal fun alturaButtonColors(danger: Boolean = false): ButtonColors {
    val c = LocalAltura.current
    return ButtonDefaults.buttonColors(
        containerColor = if (danger) c.redFill else c.navy, contentColor = c.onNavy,
        disabledContainerColor = c.lightAccent, disabledContentColor = c.blueGray
    )
}

/** A big glove-friendly step button beside a slider. */
@Composable
private fun StepButton(label: String, enabled: Boolean, onClick: () -> Unit) {
    val c = LocalAltura.current
    OutlinedButton(
        onClick = onClick, enabled = enabled,
        modifier = Modifier.size(44.dp),
        contentPadding = PaddingValues(0.dp),
        colors = ButtonDefaults.outlinedButtonColors(disabledContentColor = c.disabledOn)
    ) { Text(label, style = MaterialTheme.typography.titleMedium) }
}


