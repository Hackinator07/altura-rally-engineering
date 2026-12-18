package com.alturarally.button.ui

import android.app.DownloadManager
import android.content.Context
import android.content.Intent
import android.net.Uri
import android.os.Environment
import android.provider.Settings
import android.webkit.URLUtil
import android.webkit.ValueCallback
import android.webkit.WebChromeClient
import android.webkit.WebResourceError
import android.webkit.WebResourceRequest
import android.webkit.WebView
import android.webkit.WebViewClient
import android.widget.Toast
import androidx.activity.compose.BackHandler
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.foundation.background
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.filled.QrCodeScanner
import androidx.compose.material.icons.filled.Wifi
import androidx.compose.material.icons.filled.WifiOff
import androidx.compose.foundation.layout.*
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.toArgb
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.platform.LocalLifecycleOwner
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.dp
import androidx.compose.ui.viewinterop.AndroidView
import androidx.lifecycle.Lifecycle
import androidx.lifecycle.LifecycleEventObserver
import com.alturarally.button.MainActivity
import com.journeyapps.barcodescanner.ScanContract
import com.journeyapps.barcodescanner.ScanOptions

/** One line of the "why can't it see the unit" list on the cover. */
@Composable
private fun CoverCheck(text: String) {
    Row(modifier = Modifier.padding(bottom = 7.dp)) {
        Box(
            modifier = Modifier
                .padding(top = 7.dp, end = 9.dp)
                .size(5.dp)
                .background(MaterialTheme.colorScheme.onSurfaceVariant, CircleShape)
        )
        Text(
            text,
            style = MaterialTheme.typography.bodySmall,
            color = MaterialTheme.colorScheme.onSurfaceVariant
        )
    }
}

/** A question the unit's page asked with alert() or confirm(), waiting for the app's own dialog to answer it. */
private class JsRequest(val message: String, val result: android.webkit.JsResult, val needsCancel: Boolean)

/** Where the unit serves its pages on its own hotspot. */
private const val UNIT_URL = "http://192.168.4.1/"
private const val UNIT_HOST = "192.168.4.1"

// v2.1.7: how the screen keeps looking for the unit by itself while its page has not arrived.
/** After an attempt has failed outright, how long to wait before the next one. */
private const val RETRY_AFTER_FAILURE_MS = 3_000L
/** An attempt that has neither arrived nor failed after this long is given up on and started again. */
private const val RETRY_AFTER_STALL_MS = 6_000L
/** Coming back to the app retries at once, unless an attempt only just started (the screen has just opened). */
private const val RETRY_ON_RESUME_MIN_AGE_MS = 1_500L

/**
 * The rally computer's own pages, shown inside the app.
 *
 * The page comes from the unit, so it is always whatever that firmware serves and nothing here copies it.
 * Only the two things a bare WebView cannot do are added: the file picker the FIRMWARE tab's Browse button
 * needs, and saving the files the download arrows on RIDES and RUNS point at.
 *
 * The app does not pin its traffic to the unit's Wi-Fi, so this behaves exactly as the page does in a browser:
 * MAP still works when the phone also has mobile data, and a phone that will not route to the hotspot will not
 * reach the unit here either.
 */
@Composable
fun RallyComputerPane(viewModel: BeaconViewModel, dark: Boolean) {
    val ctx = LocalContext.current
    // v2.1.6: the unit's page has a dark theme from firmware v1.1.25 and takes the choice in its address,
    // so it opens in whatever the app is showing - Auto, Dark or Light - instead of always arriving white.
    // Firmware older than that ignores the parameter and stays light, exactly as before.
    val unitUrl = remember(dark) { UNIT_URL + "?theme=" + (if (dark) "dark" else "light") }
    val coverBackground = MaterialTheme.colorScheme.background.toArgb()
    var web by remember { mutableStateOf<WebView?>(null) }
    var canGoBack by remember { mutableStateOf(false) }
    var loadError by remember { mutableStateOf<String?>(null) }
    // The unit's page is only shown once it has actually arrived; until then this screen covers the WebView,
    // which would otherwise sit there as a blank white page.
    var loaded by remember { mutableStateOf(false) }
    // Cleared only where this screen asks for a page, never in onPageStarted. After a failed request the
    // WebView loads its own error page, and that fires onPageStarted and onPageFinished a second time: clearing
    // the flag there let the error page count as a load, the cover came down, and Try again left a blank white
    // screen instead of saying the unit could not be reached.
    val attemptFailed = remember { mutableStateOf(false) }
    // Counts the load attempts, so each one gets its own patience timer below.
    var loadAttempt by remember { mutableStateOf(0) }
    // The page asks things with alert() and confirm(). A bare WebView answers those with a system dialog titled
    // with the raw origin; this holds the question until the app's own dialog below answers it.
    val jsRequest = remember { mutableStateOf<JsRequest?>(null) }

    // v2.1.7: when the current attempt started, so the automatic retries below can tell a fresh one from a stale one.
    val attemptStartedAt = remember { mutableStateOf(android.os.SystemClock.elapsedRealtime()) }

    // v2.1.9: whether the attempt in hand has put a new page in the view, and whether it has finished. An
    // attempt that is abandoned - the next one starting before it got anywhere - still reports "finished",
    // and the page from before is still sitting in the view with its Altura title. That used to count as the
    // unit's page arriving: after the unit restarted, Reload brought the old page back, showing values from
    // before the restart as if they were live. Now both are needed, and both are cleared with every attempt.
    val pageCommitted = remember { mutableStateOf(false) }
    val pageFinished = remember { mutableStateOf(false) }

    // The one way the user starts a load (Reload, Try again), so the one place the message is cleared.
    val startLoad: () -> Unit = {
        viewModel.unitFilePicked = false
        attemptFailed.value = false
        pageCommitted.value = false
        pageFinished.value = false
        loadError = null
        loaded = false
        loadAttempt++
        attemptStartedAt.value = android.os.SystemClock.elapsedRealtime()
        web?.loadUrl(unitUrl)
    }

    // v2.1.7: the page used to be asked for once, when this screen opened, and then only when Reload or Try
    // again was tapped - so after joining the unit's Wi-Fi the screen sat on "Can't reach the unit" until
    // someone tapped. This is the same request made by the screen itself. It leaves the message and the
    // 12 s patience timer alone, so the cover does not flicker between its two lines on every retry; the
    // page arriving is the only thing that changes what is shown.
    val autoRetry: () -> Unit = {
        attemptFailed.value = false
        pageCommitted.value = false
        pageFinished.value = false
        attemptStartedAt.value = android.os.SystemClock.elapsedRealtime()
        web?.loadUrl(unitUrl)
    }
    val currentAutoRetry = rememberUpdatedState(autoRetry)

    // v2.1.8: the app's own connection to the unit's hotspot (see UnitLink).
    // v2.9.2: it belongs to the view model now and outlives this screen, so coming back from another
    // tab finds the unit still joined. The view model gives the network back five minutes after this
    // screen was last open, and when the app closes.
    val link = viewModel.unitLink
    // Set when a scanned code was not a unit's; shown on the cover until the next scan or join.
    var scanNote by remember { mutableStateOf<String?>(null) }
    DisposableEffect(Unit) {
        link.onLinked = { currentAutoRetry.value() }
        // v2.1.9: the unit's network going away (the unit restarted, the hotspot was switched off, out of
        // range) puts the cover back at once, with Connect on it, instead of leaving the last page up
        // looking live.
        link.onLost = {
            viewModel.unitFilePicked = false
            loaded = false
            loadError = "Lost the connection to the unit."
        }
        link.holdInternet()
        onDispose {
            link.onLinked = null
            link.onLost = null
        }
    }
    // The in-app scanner for the code on the unit's GPX LOG screen. A good code is saved and joined at once.
    val scanLauncher = rememberLauncherForActivityResult(ScanContract()) { result ->
        val text = result.contents
        if (text != null) {
            val wifi = parseUnitWifiQr(text)
            if (wifi == null) {
                scanNote = "That is not an Altura unit's code."
            } else {
                scanNote = null
                link.save(wifi)
                if (android.os.Build.VERSION.SDK_INT >= android.os.Build.VERSION_CODES.Q) link.join()
            }
        }
    }
    // v2.9.3: Android 8 and 9 need storage permission before the download service may write to the
    // public Downloads folder. Asked for at the first download; the arrow is tapped again after.
    val storagePermission = rememberLauncherForActivityResult(ActivityResultContracts.RequestPermission()) { granted ->
        Toast.makeText(
            ctx,
            if (granted) "Storage allowed. Tap the download arrow again."
            else "Without storage permission the file cannot be saved.",
            Toast.LENGTH_LONG
        ).show()
    }
    val startScan: () -> Unit = {
        scanLauncher.launch(
            ScanOptions()
                .setDesiredBarcodeFormats(ScanOptions.QR_CODE)
                .setPrompt("Scan the QR code on the unit's GPX LOG screen")
                .setBeepEnabled(false)
                .setOrientationLocked(true)
        )
    }

    // v2.1.7: while the page has not arrived, keep trying - 3 s after an attempt that failed, 6 s after one
    // that has neither arrived nor failed. Covers joining by QR code and the wait for Android's
    // "Stay connected?" answer. Ends the moment the unit's page is in; a question from the page holds it off.
    LaunchedEffect(loaded) {
        while (!loaded) {
            kotlinx.coroutines.delay(1_000)
            if (loaded || jsRequest.value != null) continue
            val age = android.os.SystemClock.elapsedRealtime() - attemptStartedAt.value
            if ((attemptFailed.value && age >= RETRY_AFTER_FAILURE_MS) || age >= RETRY_AFTER_STALL_MS) {
                currentAutoRetry.value()
            }
        }
    }

    // v2.1.7: coming back to the app - from Wi-Fi settings, or from the camera after the QR code - retries
    // straight away instead of waiting for the next timed attempt.
    @Suppress("DEPRECATION")
    val lifecycleOwner = LocalLifecycleOwner.current
    DisposableEffect(lifecycleOwner) {
        val observer = LifecycleEventObserver { _, event ->
            if (event == Lifecycle.Event.ON_RESUME && !loaded && jsRequest.value == null &&
                android.os.SystemClock.elapsedRealtime() - attemptStartedAt.value >= RETRY_ON_RESUME_MIN_AGE_MS
            ) {
                currentAutoRetry.value()
            }
        }
        lifecycleOwner.lifecycle.addObserver(observer)
        onDispose { lifecycleOwner.lifecycle.removeObserver(observer) }
    }

    // On the wrong network a request to the unit's address can neither succeed nor fail for a long time.
    // Rather than leave "Looking for the unit..." up forever, after a while the cover says plainly that the
    // unit cannot be reached. A page that arrives later still takes the screen as usual.
    LaunchedEffect(loadAttempt) {
        kotlinx.coroutines.delay(12_000)
        if (!loaded) loadError = "Can't reach the unit at " + UNIT_HOST + "."
    }

    // Back walks the page's own history first, then leaves the screen (handled by the caller).
    BackHandler(enabled = canGoBack) { web?.goBack() }

    // The app bar's Reload acts on this screen while it is open.
    DisposableEffect(Unit) {
        viewModel.rallyReload = startLoad
        onDispose {
            viewModel.rallyReload = null
            viewModel.unitFilePicked = false
            // A question still on screen when the user leaves would hold the page waiting for an answer forever.
            jsRequest.value?.result?.cancel()
            jsRequest.value = null
        }
    }

    // A row carrying the host name, Wi-Fi and Reload used to sit here. It drew as a blank white bar until the
    // page first painted - which, when the unit was unreachable, was the whole time anyone looked at it - and it
    // was a third stacked bar above a page that brings its own header and tabs. Reload is in the app bar now, and
    // the cover below already names the host and offers Wi-Fi settings, which is the only time either is any use.
    Column(modifier = Modifier.fillMaxSize()) {
        Box(modifier = Modifier.fillMaxSize()) {
        AndroidView(
            modifier = Modifier.fillMaxSize(),
            factory = { context ->
                WebView(context).apply {
                    // v2.9.1: without explicit match-parent parameters the WebView reports a viewport
                    // height of zero, so every vh in the unit's page is zero too. The ride's track is
                    // capped at max-height:70vh and collapsed to nothing, while the map, with a fixed
                    // height, still showed.
                    layoutParams = android.view.ViewGroup.LayoutParams(
                        android.view.ViewGroup.LayoutParams.MATCH_PARENT,
                        android.view.ViewGroup.LayoutParams.MATCH_PARENT
                    )
                    // Until the unit's page paints, the WebView itself is what shows - including the sliver under
                    // the gesture bar that the cover does not reach. Dark, to match the cover, instead of white.
                    setBackgroundColor(coverBackground)
                    settings.javaScriptEnabled = true
                    settings.domStorageEnabled = true
                    settings.useWideViewPort = true
                    settings.loadWithOverviewMode = true
                    webViewClient = object : WebViewClient() {
                        override fun shouldOverrideUrlLoading(view: WebView, request: WebResourceRequest): Boolean {
                            if (request.url.host == UNIT_HOST) return false
                            // The page footer links to GPXSee and the Play Store: those belong in a real browser.
                            runCatching { context.startActivity(Intent(Intent.ACTION_VIEW, request.url)) }
                            return true
                        }
                        // v2.1.8: what the unit's page loads from the internet - the map library and its tiles -
                        // is fetched over mobile data, because the unit's own network has no internet. Anything
                        // for the unit itself, and any whole-page navigation, is left to the WebView as before.
                        override fun shouldInterceptRequest(view: WebView, request: WebResourceRequest): android.webkit.WebResourceResponse? {
                            if (request.isForMainFrame || request.url.host == UNIT_HOST) return null
                            return link.fetchOverInternet(request)
                        }
                        // v2.1.9: a new page from the unit is now in the view (see pageCommitted above).
                        override fun onPageCommitVisible(view: WebView, url: String) {
                            if (Uri.parse(url).host == UNIT_HOST) {
                                pageCommitted.value = true
                                if (pageFinished.value && !attemptFailed.value &&
                                    view.title?.contains("Altura", ignoreCase = true) == true
                                ) {
                                    loaded = true
                                    loadError = null
                                }
                            }
                        }
                        override fun onPageFinished(view: WebView, url: String) {
                            canGoBack = view.canGoBack()
                            if (Uri.parse(url).host == UNIT_HOST) pageFinished.value = true
                            // onPageFinished also fires for the browser's own error page, and on another network
                            // a request to this address can even "finish" as an empty document with no error at
                            // all. The one thing that marks a real arrival is the unit's own page, which titles
                            // itself Altura - so nothing counts as loaded until that title is in hand.
                            if (!attemptFailed.value && pageCommitted.value && Uri.parse(url).host == UNIT_HOST &&
                                view.title?.contains("Altura", ignoreCase = true) == true
                            ) {
                                loaded = true
                                loadError = null
                            }
                        }
                        override fun onReceivedError(view: WebView, request: WebResourceRequest, error: WebResourceError) {
                            if (request.isForMainFrame) {
                                attemptFailed.value = true
                                loaded = false
                                loadError = "Can't reach the unit at " + UNIT_HOST + "."
                            }
                        }
                        // The unit answering with an error is still the unit not giving us a page.
                        override fun onReceivedHttpError(view: WebView, request: WebResourceRequest, response: android.webkit.WebResourceResponse) {
                            if (request.isForMainFrame) {
                                attemptFailed.value = true
                                loaded = false
                                loadError = "The unit answered with an error (" + response.statusCode + ")."
                            }
                        }
                    }
                    webChromeClient = object : WebChromeClient() {
                        override fun onJsAlert(view: WebView, url: String, message: String, result: android.webkit.JsResult): Boolean {
                            jsRequest.value = JsRequest(message, result, false)
                            return true
                        }
                        override fun onJsConfirm(view: WebView, url: String, message: String, result: android.webkit.JsResult): Boolean {
                            jsRequest.value = JsRequest(message, result, true)
                            return true
                        }
                        // Without this the FIRMWARE tab's Browse button does nothing at all.
                        override fun onShowFileChooser(
                            view: WebView,
                            callback: ValueCallback<Array<Uri>>,
                            params: FileChooserParams
                        ): Boolean {
                            val activity = context as? MainActivity ?: return false
                            return activity.showFileChooser(callback, params)
                        }
                    }
                    // The download arrows on RIDES and RUNS are plain links the unit marks as an attachment.
                    setDownloadListener { url, userAgent, contentDisposition, mimeType, _ ->
                        val name = URLUtil.guessFileName(url, contentDisposition, mimeType)
                        // v2.1.8: on the app's own connection the file is fetched here; Android's download
                        // service cannot reach a network only the app holds.
                        if (link.unitNetwork != null && android.os.Build.VERSION.SDK_INT >= android.os.Build.VERSION_CODES.Q) {
                            Toast.makeText(context, "Saving " + name + " to Downloads", Toast.LENGTH_SHORT).show()
                            link.download(url, name, mimeType, userAgent) { ok ->
                                if (!ok) Toast.makeText(context, "Could not save " + name, Toast.LENGTH_SHORT).show()
                            }
                            return@setDownloadListener
                        }
                        if (android.os.Build.VERSION.SDK_INT < android.os.Build.VERSION_CODES.Q &&
                            androidx.core.content.ContextCompat.checkSelfPermission(
                                context, android.Manifest.permission.WRITE_EXTERNAL_STORAGE
                            ) != android.content.pm.PackageManager.PERMISSION_GRANTED
                        ) {
                            storagePermission.launch(android.Manifest.permission.WRITE_EXTERNAL_STORAGE)
                            return@setDownloadListener
                        }
                        val saved = runCatching {
                            val request = DownloadManager.Request(Uri.parse(url))
                                .setTitle(name)
                                .setMimeType(mimeType)
                                .addRequestHeader("User-Agent", userAgent)
                                .setNotificationVisibility(DownloadManager.Request.VISIBILITY_VISIBLE_NOTIFY_COMPLETED)
                                .setDestinationInExternalPublicDir(Environment.DIRECTORY_DOWNLOADS, name)
                            (context.getSystemService(Context.DOWNLOAD_SERVICE) as DownloadManager).enqueue(request)
                        }.isSuccess
                        Toast.makeText(
                            context,
                            if (saved) "Saving " + name + " to Downloads" else "Could not save " + name,
                            Toast.LENGTH_SHORT
                        ).show()
                    }
                    loadUrl(unitUrl)
                    web = this
                }
            },
            // v2.9.4: each visit to this tab built a WebView and left the last one to the garbage
            // collector, which does not free what a WebView holds outside the heap. onRelease is
            // Compose's own hook for this and runs once the view has left the hierarchy.
            onRelease = { view ->
                if (web === view) web = null
                runCatching {
                    view.stopLoading()
                    view.webChromeClient = WebChromeClient()
                    view.loadUrl("about:blank")
                    view.destroy()
                }
            }
        )
        if (!loaded) {
            // v2.5.0: one state, one headline, one thing to do. The cover used to print the same paragraph
            // under every state and then offer four actions of equal weight.
            val joining = link.state == UnitLink.State.JOINING
            val joinFailed = link.state == UnitLink.State.FAILED
            val known = link.saved
            // v2.9.2: the unit's network is already held - the usual case now when coming back from
            // another tab - and its page is on the way. Without this the cover offered Connect for
            // the half second the page took to arrive.
            val opening = link.state == UnitLink.State.LINKED && loadError == null &&
                !attemptFailed.value && scanNote == null
            val busy = joining || opening
            val failure: String? = if (busy) null else when {
                link.state == UnitLink.State.FAILED -> "Couldn't join " + (known?.ssid ?: "the unit")
                scanNote != null -> scanNote
                loadError != null -> loadError
                else -> null
            }
            val scheme = MaterialTheme.colorScheme
            Box(modifier = Modifier.fillMaxSize().background(scheme.background)) {
                Column(
                    modifier = Modifier.fillMaxSize().padding(start = 24.dp, end = 24.dp, top = 24.dp, bottom = 84.dp),
                    verticalArrangement = Arrangement.Center,
                    horizontalAlignment = Alignment.CenterHorizontally
                ) {
                    Box(
                        modifier = Modifier.size(96.dp).background(scheme.surfaceVariant, CircleShape),
                        contentAlignment = Alignment.Center
                    ) {
                        if (busy) {
                            CircularProgressIndicator(
                                modifier = Modifier.size(46.dp),
                                color = scheme.primary,
                                strokeWidth = 3.dp
                            )
                        } else {
                            Icon(
                                imageVector = when {
                                    failure != null -> Icons.Filled.WifiOff
                                    known == null && link.canJoin -> Icons.Filled.QrCodeScanner
                                    else -> Icons.Filled.Wifi
                                },
                                contentDescription = null,
                                tint = if (failure != null) scheme.error else scheme.primary,
                                modifier = Modifier.size(46.dp)
                            )
                        }
                    }

                    Spacer(modifier = Modifier.height(22.dp))

                    if (known != null && failure == null && !busy) {
                        Text(
                            "YOUR UNIT",
                            style = MaterialTheme.typography.labelSmall,
                            fontWeight = FontWeight.SemiBold,
                            color = scheme.primary
                        )
                        Spacer(modifier = Modifier.height(5.dp))
                    }

                    Text(
                        when {
                            joining -> "Joining " + (known?.ssid ?: "the unit")
                            opening -> "Opening " + (known?.ssid ?: "the unit")
                            failure != null -> failure
                            known != null -> known.ssid
                            else -> "Connect to your unit"
                        },
                        style = MaterialTheme.typography.titleLarge,
                        fontWeight = FontWeight.Bold,
                        color = scheme.onBackground,
                        textAlign = TextAlign.Center
                    )

                    Spacer(modifier = Modifier.height(9.dp))

                    if (failure != null) {
                        // The three things that are actually wrong when the unit will not answer.
                        if (!failure.contains(UNIT_HOST)) {
                            Text(
                                UNIT_HOST,
                                style = MaterialTheme.typography.bodySmall,
                                color = scheme.onSurfaceVariant
                            )
                        }
                        Spacer(modifier = Modifier.height(14.dp))
                        Column(modifier = Modifier.widthIn(max = 320.dp)) {
                            CoverCheck("Is the unit powered and past its splash screen?")
                            CoverCheck("Is the hotspot switched on under MENU?")
                            CoverCheck(
                                "Is this phone on " + (known?.ssid ?: "the unit's network") +
                                    " rather than your home Wi-Fi?"
                            )
                        }
                        if (joinFailed && known != null) {
                            Spacer(modifier = Modifier.height(8.dp))
                            Text(
                                "If the unit was factory reset or its password changed, scan its QR code again.",
                                style = MaterialTheme.typography.bodySmall,
                                color = scheme.onSurfaceVariant,
                                textAlign = TextAlign.Center,
                                modifier = Modifier.widthIn(max = 320.dp)
                            )
                        }
                    } else {
                        Text(
                            when {
                                joining -> "This takes a few seconds. Approve Android's prompt if it appears."
                                opening -> "Loading the unit's pages."
                                known != null -> "Switch the hotspot on from the unit's MENU, then tap Connect."
                                link.canJoin -> "Switch the hotspot on from the unit's MENU, then scan the QR code on its " +
                                    "GPX LOG screen. After the first time it is one tap."
                                else -> "Switch the hotspot on from the unit's MENU, then join that Wi-Fi network on this phone."
                            },
                            style = MaterialTheme.typography.bodySmall,
                            color = scheme.onSurfaceVariant,
                            textAlign = TextAlign.Center,
                            modifier = Modifier.widthIn(max = 320.dp)
                        )
                    }

                    if (!busy) {
                        Spacer(modifier = Modifier.height(26.dp))
                        Column(
                            modifier = Modifier.widthIn(max = 320.dp).fillMaxWidth(),
                            horizontalAlignment = Alignment.CenterHorizontally
                        ) {
                            if (link.canJoin) {
                                val connect = {
                                    scanNote = null
                                    if (known == null) startScan()
                                    else if (android.os.Build.VERSION.SDK_INT >= android.os.Build.VERSION_CODES.Q) link.join()
                                }
                                val connectLabel = when {
                                    known == null -> "Scan the unit's QR code"
                                    failure != null -> "Connect to " + known.ssid
                                    else -> "Connect"
                                }
                                // v2.6.3: the filled button is whatever is most likely to work from here.
                                // Once the app holds the unit's network the join is not the problem, so
                                // reloading leads and rejoining becomes the fallback.
                                val reloadLeads = failure != null && !joinFailed && link.state == UnitLink.State.LINKED
                                if (reloadLeads) {
                                    Button(
                                        onClick = startLoad,
                                        modifier = Modifier.fillMaxWidth(),
                                        colors = alturaButtonColors()
                                    ) { Text("Try again") }
                                    Spacer(modifier = Modifier.height(8.dp))
                                    OutlinedButton(onClick = connect, modifier = Modifier.fillMaxWidth()) {
                                        Text(connectLabel)
                                    }
                                } else {
                                    Button(
                                        onClick = connect,
                                        modifier = Modifier.fillMaxWidth(),
                                        colors = alturaButtonColors()
                                    ) { Text(connectLabel) }
                                    if (failure != null && !joinFailed) {
                                        Spacer(modifier = Modifier.height(8.dp))
                                        OutlinedButton(onClick = startLoad, modifier = Modifier.fillMaxWidth()) {
                                            Text("Try again")
                                        }
                                    }
                                }
                                TextButton(onClick = { scanNote = null; if (known == null) startLoad() else startScan() }) {
                                    Text(
                                        when {
                                            known == null -> "Already on its Wi-Fi? Try again"
                                            joinFailed -> "Scan the unit's QR code again"
                                            else -> "Scan a different unit"
                                        }
                                    )
                                }
                            } else {
                                Button(onClick = startLoad, modifier = Modifier.fillMaxWidth(), colors = alturaButtonColors()) { Text("Try again") }
                            }
                        }
                    }
                }

                // Demoted, but never further than a thumb's reach.
                Row(
                    modifier = Modifier.align(Alignment.BottomCenter).padding(bottom = 18.dp),
                    horizontalArrangement = Arrangement.spacedBy(6.dp)
                ) {
                    TextButton(onClick = {
                        runCatching { ctx.startActivity(Intent(Settings.ACTION_WIFI_SETTINGS)) }
                    }) { Text("Wi-Fi settings", style = MaterialTheme.typography.bodySmall) }
                    if (link.canJoin && !busy && failure == null) {
                        TextButton(onClick = startLoad) {
                            Text("Try again", style = MaterialTheme.typography.bodySmall)
                        }
                    }
                }
            }
        }
        }
    }

    jsRequest.value?.let { req ->
        val answerOk = { req.result.confirm(); jsRequest.value = null }
        val answerCancel = { req.result.cancel(); jsRequest.value = null }
        if (req.needsCancel) {
            AlertDialog(
                onDismissRequest = answerCancel,
                title = { Text("Unit") },
                text = { Text(req.message) },
                confirmButton = { Button(onClick = answerOk, colors = alturaButtonColors()) { Text("OK") } },
                dismissButton = { TextButton(onClick = answerCancel) { Text("Cancel") } }
            )
        } else {
            AlertDialog(
                onDismissRequest = answerOk,
                title = { Text("Unit") },
                text = { Text(req.message) },
                confirmButton = { Button(onClick = answerOk, colors = alturaButtonColors()) { Text("OK") } }
            )
        }
    }
}
