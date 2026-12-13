package com.alturarally.button.ui

import android.content.ContentValues
import android.content.Context
import android.net.ConnectivityManager
import android.net.Network
import android.net.NetworkCapabilities
import android.net.NetworkRequest
import android.net.wifi.WifiNetworkSpecifier
import android.os.Build
import android.os.Handler
import android.os.Looper
import android.provider.MediaStore
import android.webkit.WebResourceRequest
import android.webkit.WebResourceResponse
import androidx.annotation.RequiresApi
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import java.io.ByteArrayInputStream
import java.net.HttpURLConnection
import java.net.URL

/** A unit's hotspot, as the QR code on its GPX LOG screen gives it. */
data class UnitWifi(val ssid: String, val pass: String)

/**
 * Reads the join code a unit draws on its GPX LOG screen: "WIFI:T:WPA;S:<ssid>;P:<password>;;".
 *
 * Only an Altura unit's code is accepted. The app sends all of its own traffic over the network it joins this
 * way, so a code for some other Wi-Fi network is refused rather than saved.
 */
fun parseUnitWifiQr(text: String): UnitWifi? {
    if (!text.startsWith("WIFI:", ignoreCase = true)) return null
    val fields = HashMap<Char, String>()
    var i = 5
    while (i < text.length) {
        if (text[i] == ';') { i++; continue }
        if (i + 1 >= text.length || text[i + 1] != ':') return null
        val key = text[i].uppercaseChar()
        i += 2
        val value = StringBuilder()
        while (i < text.length && text[i] != ';') {
            // A backslash protects the character after it (\; \: \\ \, \").
            if (text[i] == '\\' && i + 1 < text.length) i++
            value.append(text[i])
            i++
        }
        i++
        fields[key] = value.toString()
    }
    val ssid = fields['S'] ?: return null
    val pass = fields['P'] ?: return null
    if (!ssid.startsWith("ALTURA-")) return null
    // WPA2 passphrases are 8 to 63 characters; anything else cannot be asked for.
    if (pass.length !in 8..63) return null
    return UnitWifi(ssid, pass)
}

/**
 * v2.1.8: the app's own connection to a unit's hotspot, and the phone's internet beside it.
 *
 * Joining through Wi-Fi settings moves the whole phone onto a network with no internet: Android asks whether to
 * stay, and the MAP tab has nothing to fetch its tiles through. Here the app asks Android for the unit's network
 * for itself only. The rest of the phone stays where it was, there is no "no internet" question, and after the
 * first approval Android joins without asking.
 *
 * Android does not route an app's traffic over a network it asked for like this, so while it is up the app's
 * traffic is bound to it. The few things the unit's page loads from the internet (the map library and its tiles)
 * are then fetched here over mobile data and handed to the page.
 *
 * Joining this way needs Android 10. Below that the screen works as it always did, through Wi-Fi settings.
 */
class UnitLink(context: Context) {
    enum class State { IDLE, JOINING, LINKED, FAILED }

    private val app = context.applicationContext
    private val cm = app.getSystemService(Context.CONNECTIVITY_SERVICE) as ConnectivityManager
    private val prefs = app.getSharedPreferences("unit_wifi", Context.MODE_PRIVATE)
    private val main = Handler(Looper.getMainLooper())

    /** The unit whose code was last scanned, kept on this phone only. */
    var saved by mutableStateOf(loadSaved())
        private set
    var state by mutableStateOf(State.IDLE)
        private set

    /** The unit's network while the app holds it; null when the phone joined through Wi-Fi settings or not at all. */
    @Volatile
    var unitNetwork: Network? = null
        private set

    /** Mobile data, held while the screen is open so the map has somewhere to fetch from. */
    @Volatile
    private var internet: Network? = null

    private var unitCallback: ConnectivityManager.NetworkCallback? = null
    private var internetCallback: ConnectivityManager.NetworkCallback? = null

    /** Called on the main thread the moment the unit's network is up. */
    var onLinked: (() -> Unit)? = null

    /** v2.1.9: called on the main thread when the unit's network, once up, goes away. */
    var onLost: (() -> Unit)? = null

    val canJoin: Boolean get() = Build.VERSION.SDK_INT >= Build.VERSION_CODES.Q

    private fun loadSaved(): UnitWifi? {
        val ssid = prefs.getString("ssid", null) ?: return null
        val pass = prefs.getString("pass", null) ?: return null
        return UnitWifi(ssid, pass)
    }

    fun save(wifi: UnitWifi) {
        prefs.edit().putString("ssid", wifi.ssid).putString("pass", wifi.pass).apply()
        saved = wifi
    }

    /** Asks Android for the saved unit's network. The first time for a unit, Android shows its own approval. */
    @RequiresApi(Build.VERSION_CODES.Q)
    fun join() {
        val wifi = saved ?: return
        leave()
        val specifier = try {
            WifiNetworkSpecifier.Builder().setSsid(wifi.ssid).setWpa2Passphrase(wifi.pass).build()
        } catch (e: IllegalArgumentException) {
            state = State.FAILED
            return
        }
        val request = NetworkRequest.Builder()
            .addTransportType(NetworkCapabilities.TRANSPORT_WIFI)
            .removeCapability(NetworkCapabilities.NET_CAPABILITY_INTERNET)
            .setNetworkSpecifier(specifier)
            .build()
        val callback = object : ConnectivityManager.NetworkCallback() {
            override fun onAvailable(network: Network) {
                if (unitCallback !== this) return
                unitNetwork = network
                cm.bindProcessToNetwork(network)
                state = State.LINKED
                onLinked?.invoke()
            }
            override fun onLost(network: Network) {
                if (unitCallback !== this) return
                // The hotspot went away (switched off, or out of range). Let go, so the app is not left bound
                // to a network that no longer exists; Connect asks again.
                leave()
                onLost?.invoke()
            }
            // The approval was declined, or the unit's network was not found.
            override fun onUnavailable() {
                if (unitCallback !== this) return
                leave()
                state = State.FAILED
            }
        }
        unitCallback = callback
        state = State.JOINING
        try {
            cm.requestNetwork(request, callback, main)
        } catch (e: RuntimeException) {
            unitCallback = null
            state = State.FAILED
        }
    }

    /** Gives the unit's network back and puts the app's traffic back on the phone's own connection. */
    fun leave() {
        val callback = unitCallback
        unitCallback = null
        if (callback != null) runCatching { cm.unregisterNetworkCallback(callback) }
        if (unitNetwork != null) runCatching { cm.bindProcessToNetwork(null) }
        unitNetwork = null
        state = State.IDLE
    }

    /** Asks for mobile data to be kept up while the screen is open, whatever Wi-Fi the phone is on. */
    fun holdInternet() {
        if (internetCallback != null) return
        val request = NetworkRequest.Builder()
            .addTransportType(NetworkCapabilities.TRANSPORT_CELLULAR)
            .addCapability(NetworkCapabilities.NET_CAPABILITY_INTERNET)
            .build()
        val callback = object : ConnectivityManager.NetworkCallback() {
            override fun onAvailable(network: Network) { internet = network }
            override fun onLost(network: Network) { if (internet == network) internet = null }
        }
        internetCallback = callback
        try {
            cm.requestNetwork(request, callback)
        } catch (e: RuntimeException) {
            internetCallback = null
        }
    }

    fun releaseInternet() {
        val callback = internetCallback
        internetCallback = null
        internet = null
        if (callback != null) runCatching { cm.unregisterNetworkCallback(callback) }
    }

    /**
     * Fetches something the unit's page asked the internet for - the map library, a map tile - over mobile data.
     * Returns null when there is no mobile data or the request is not a plain GET, which leaves it to the WebView
     * exactly as before. Runs on the WebView's own background thread.
     */
    fun fetchOverInternet(request: WebResourceRequest): WebResourceResponse? {
        val network = internet ?: return null
        if (!request.method.equals("GET", ignoreCase = true)) return null
        val scheme = request.url.scheme
        if (scheme != "https" && scheme != "http") return null
        return try {
            val conn = network.openConnection(URL(request.url.toString())) as HttpURLConnection
            conn.connectTimeout = 8_000
            conn.readTimeout = 15_000
            conn.instanceFollowRedirects = true
            for ((name, value) in request.requestHeaders) {
                // Left to the connection, which then unpacks a compressed answer itself.
                if (!name.equals("Accept-Encoding", ignoreCase = true)) conn.setRequestProperty(name, value)
            }
            val code = conn.responseCode
            // A WebView answer cannot be a redirect; one the connection did not follow goes back to the WebView.
            if (code in 300..399) {
                conn.disconnect()
                return null
            }
            val body = (if (code >= 400) conn.errorStream else conn.inputStream) ?: ByteArrayInputStream(ByteArray(0))
            val contentType = conn.contentType
            val mime = contentType?.substringBefore(';')?.trim()?.ifEmpty { null }
            val charset = contentType?.substringAfter("charset=", "")?.substringBefore(';')?.trim()?.trim('"')?.ifEmpty { null }
            val headers = HashMap<String, String>()
            for ((name, values) in conn.headerFields) {
                if (name == null || values == null) continue
                if (name.equals("Content-Encoding", ignoreCase = true) || name.equals("Content-Length", ignoreCase = true)) continue
                headers[name] = values.joinToString(", ")
            }
            val reason = conn.responseMessage?.takeIf { it.isNotBlank() } ?: "OK"
            WebResourceResponse(mime, charset, code, reason, headers, body)
        } catch (e: Exception) {
            null
        }
    }

    /**
     * Saves a ride or run from the unit to Downloads over the app's own connection. Android's download service
     * runs outside the app and cannot see a network only the app holds, so it cannot do this one.
     */
    @RequiresApi(Build.VERSION_CODES.Q)
    fun download(url: String, name: String, mimeType: String?, userAgent: String?, done: (Boolean) -> Unit) {
        val network = unitNetwork
        if (network == null) {
            done(false)
            return
        }
        Thread {
            val resolver = app.contentResolver
            val values = ContentValues().apply {
                put(MediaStore.Downloads.DISPLAY_NAME, name)
                if (!mimeType.isNullOrBlank()) put(MediaStore.Downloads.MIME_TYPE, mimeType)
                put(MediaStore.Downloads.IS_PENDING, 1)
            }
            val target = runCatching { resolver.insert(MediaStore.Downloads.EXTERNAL_CONTENT_URI, values) }.getOrNull()
            var ok = false
            if (target != null) {
                try {
                    val conn = network.openConnection(URL(url)) as HttpURLConnection
                    conn.connectTimeout = 8_000
                    conn.readTimeout = 30_000
                    if (!userAgent.isNullOrBlank()) conn.setRequestProperty("User-Agent", userAgent)
                    if (conn.responseCode in 200..299) {
                        conn.inputStream.use { input ->
                            resolver.openOutputStream(target)?.use { output -> input.copyTo(output) }
                                ?: throw java.io.IOException("no output")
                        }
                        val finished = ContentValues().apply { put(MediaStore.Downloads.IS_PENDING, 0) }
                        resolver.update(target, finished, null, null)
                        ok = true
                    }
                    conn.disconnect()
                } catch (e: Exception) {
                    ok = false
                }
                if (!ok) runCatching { resolver.delete(target, null, null) }
            }
            main.post { done(ok) }
        }.start()
    }
}
