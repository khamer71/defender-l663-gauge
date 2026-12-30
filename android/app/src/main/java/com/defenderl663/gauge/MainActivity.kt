package com.defenderl663.gauge

import android.Manifest
import android.annotation.SuppressLint
import android.content.ClipData
import android.content.ClipboardManager
import android.content.ContentValues
import android.content.Context
import android.content.pm.PackageManager
import android.os.Bundle
import android.os.Environment
import android.os.Handler
import android.os.Looper
import android.provider.MediaStore
import android.view.Surface
import android.view.WindowManager
import android.webkit.JavascriptInterface
import android.webkit.WebSettings
import android.webkit.WebView
import android.webkit.WebViewClient
import androidx.activity.result.contract.ActivityResultContracts
import androidx.appcompat.app.AppCompatActivity
import androidx.core.content.ContextCompat
import androidx.core.view.WindowCompat
import androidx.core.view.WindowInsetsCompat
import androidx.core.view.WindowInsetsControllerCompat
import org.json.JSONArray
import org.json.JSONObject
import java.util.concurrent.atomic.AtomicBoolean

/**
 * Fullscreen landscape WebView host for the Defender L663 Pixel 8/9 road-test prototype.
 * Renders the single-source-of-truth L663 HTML/SVG UI (synced from sim/web_preview/index.html)
 * backed by real Android BLE OBDLink CX telemetry, Pixel GPS, IMU/Compass, and Lux sensor.
 */
class MainActivity : AppCompatActivity() {

    private lateinit var webView: WebView
    private lateinit var bleManager: ObdBleManager
    private lateinit var sensorsManager: VehicleSensorsManager

    private val mainHandler = Handler(Looper.getMainLooper())
    private val pushScheduled = AtomicBoolean(false)
    @Volatile private var pageLoaded = false

    private val requiredPermissions = arrayOf(
        Manifest.permission.BLUETOOTH_SCAN,
        Manifest.permission.BLUETOOTH_CONNECT,
        Manifest.permission.ACCESS_FINE_LOCATION
    )

    private val permissionLauncher = registerForActivityResult(
        ActivityResultContracts.RequestMultiplePermissions()
    ) { results ->
        val btOk = (results[Manifest.permission.BLUETOOTH_SCAN] == true || hasPerm(Manifest.permission.BLUETOOTH_SCAN)) &&
            (results[Manifest.permission.BLUETOOTH_CONNECT] == true || hasPerm(Manifest.permission.BLUETOOTH_CONNECT))
        if (btOk) {
            bleManager.start()
        }
        if (results[Manifest.permission.ACCESS_FINE_LOCATION] == true || hasPerm(Manifest.permission.ACCESS_FINE_LOCATION)) {
            sensorsManager.startGps()
        }
    }

    @SuppressLint("SetJavaScriptEnabled")
    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)

        window.addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
        hideSystemBars()

        webView = WebView(this).apply {
            setBackgroundColor(0xFF000000.toInt())
            settings.javaScriptEnabled = true
            settings.domStorageEnabled = true
            settings.cacheMode = WebSettings.LOAD_NO_CACHE
            settings.allowFileAccess = true
            settings.useWideViewPort = true
            settings.loadWithOverviewMode = true
            addJavascriptInterface(AndroidBridge(), "DefenderAndroid")
            webViewClient = object : WebViewClient() {
                override fun onPageFinished(view: WebView, url: String) {
                    pageLoaded = true
                    scheduleTelemetryPush()
                }
            }
        }
        setContentView(webView)

        sensorsManager = VehicleSensorsManager(
            context = this,
            getDisplayRotation = { display?.rotation ?: Surface.ROTATION_90 },
            onSensorUpdated = { scheduleTelemetryPush() }
        )

        bleManager = ObdBleManager(
            context = this,
            onTelemetryUpdated = { scheduleTelemetryPush() },
            onDtcResult = { dtcs -> pushDtcsToWeb(dtcs) },
            onProbeProgress = { payload -> pushProbeUpdateToWeb(payload) }
        )

        webView.loadUrl("file:///android_asset/index.html?mode=android")

        sensorsManager.startSensors()
        val missing = requiredPermissions.filter { !hasPerm(it) }
        if (missing.isEmpty()) {
            bleManager.start()
            sensorsManager.startGps()
        } else {
            permissionLauncher.launch(missing.toTypedArray())
        }
    }

    override fun onWindowFocusChanged(hasFocus: Boolean) {
        super.onWindowFocusChanged(hasFocus)
        if (hasFocus) hideSystemBars()
    }

    override fun onDestroy() {
        mainHandler.removeCallbacksAndMessages(null)
        sensorsManager.stopAll()
        bleManager.stop()
        webView.destroy()
        super.onDestroy()
    }

    private fun hasPerm(perm: String): Boolean =
        ContextCompat.checkSelfPermission(this, perm) == PackageManager.PERMISSION_GRANTED

    private fun hideSystemBars() {
        WindowCompat.setDecorFitsSystemWindows(window, false)
        val controller = WindowInsetsControllerCompat(window, window.decorView)
        controller.systemBarsBehavior =
            WindowInsetsControllerCompat.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE
        controller.hide(WindowInsetsCompat.Type.systemBars())
    }

    private fun scheduleTelemetryPush() {
        if (!pageLoaded) return
        if (pushScheduled.compareAndSet(false, true)) {
            mainHandler.postDelayed({
                pushScheduled.set(false)
                pushTelemetryNow()
            }, 100L) // Smooth 10 Hz cap
        }
    }

    private fun pushTelemetryNow() {
        if (!pageLoaded) return
        val valuesObj = JSONObject()
        val validObj = JSONObject()
        for ((k, v) in bleManager.parserState.values) {
            valuesObj.put(k, v.toDouble())
        }
        for ((k, ok) in bleManager.parserState.valid) {
            validObj.put(k, ok)
        }
        validObj.put("speed", sensorsManager.gpsFixValid)
        validObj.put("gpsHeading", sensorsManager.gpsFixValid)
        valuesObj.put("speed", sensorsManager.gpsSpeedMph.toDouble())
        valuesObj.put("gpsHeading", sensorsManager.gpsHeadingDeg.toDouble())

        val payload = JSONObject().apply {
            put("obdConnected", bleManager.isConnected)
            put("obdStatusText", bleManager.statusText)
            put("obdInfoLine", bleManager.infoLine)
            put("values", valuesObj)
            put("valid", validObj)
            put("imuValid", sensorsManager.imuValid)
            put("pitchRaw", sensorsManager.pitchRawDeg.toDouble())
            put("rollRaw", sensorsManager.rollRawDeg.toDouble())
            put("heading", sensorsManager.headingDeg.toDouble())
            put("compCalLevel", sensorsManager.magCalLevel)
            put("gpsFixValid", sensorsManager.gpsFixValid)
            put("gpsSatellites", sensorsManager.gpsSatellites)
            put("speed", sensorsManager.gpsSpeedMph.toDouble())
            put("gpsHeading", sensorsManager.gpsHeadingDeg.toDouble())
            put("elevFt", sensorsManager.elevFt.toDouble())
            put("lat", sensorsManager.lat)
            put("lon", sensorsManager.lon)
            put("lux", sensorsManager.lux.toDouble())
        }
        val escaped = JSONObject.quote(payload.toString())
        webView.evaluateJavascript("window.onAndroidTelemetry($escaped);", null)
    }

    private fun pushDtcsToWeb(dtcs: List<ObdProtocol.DtcEntry>) {
        val arr = JSONArray()
        for (d in dtcs) {
            arr.put(JSONObject().apply {
                put("code", d.code)
                put("desc", d.desc)
            })
        }
        val payload = JSONObject().put("dtcs", arr).toString()
        val escaped = JSONObject.quote(payload)
        mainHandler.post {
            if (pageLoaded) {
                webView.evaluateJavascript("window.onAndroidDtcs($escaped);", null)
            }
        }
    }

    private fun pushProbeUpdateToWeb(payload: JSONObject) {
        val escaped = JSONObject.quote(payload.toString())
        mainHandler.post {
            if (pageLoaded) {
                webView.evaluateJavascript("window.onAndroidPidProbeUpdate($escaped);", null)
            }
        }
    }

    private fun saveJsonToDownloads(fileName: String, content: String): String? {
        return try {
            val values = ContentValues().apply {
                put(MediaStore.Downloads.DISPLAY_NAME, fileName)
                put(MediaStore.Downloads.MIME_TYPE, "application/json")
                put(MediaStore.Downloads.RELATIVE_PATH, Environment.DIRECTORY_DOWNLOADS)
            }
            val uri = contentResolver.insert(MediaStore.Downloads.EXTERNAL_CONTENT_URI, values)
                ?: return null
            contentResolver.openOutputStream(uri)?.use { out ->
                out.write(content.toByteArray(Charsets.UTF_8))
            }
            "Downloads/$fileName"
        } catch (_: Exception) {
            null
        }
    }

    inner class AndroidBridge {
        @JavascriptInterface
        fun scanDtcs() {
            bleManager.scanDtcs()
        }

        @JavascriptInterface
        fun clearDtcs() {
            bleManager.clearDtcs()
        }

        @JavascriptInterface
        fun forgetBleBonds() {
            bleManager.forgetAndRescan()
        }

        @JavascriptInterface
        fun runPidProbe() {
            bleManager.runPidProbe { name, json -> saveJsonToDownloads(name, json) }
        }

        @JavascriptInterface
        fun setScreenBrightness(level: Double) {
            val clamped = level.toFloat().coerceIn(0.12f, 1.0f)
            mainHandler.post {
                val lp = window.attributes
                if (kotlin.math.abs(lp.screenBrightness - clamped) > 0.02f) {
                    lp.screenBrightness = clamped
                    window.attributes = lp
                }
            }
        }

        @JavascriptInterface
        fun copyToClipboard(text: String) {
            mainHandler.post {
                val cm = getSystemService(Context.CLIPBOARD_SERVICE) as ClipboardManager
                cm.setPrimaryClip(ClipData.newPlainText("Defender P400 PID Report", text))
            }
        }
    }
}
