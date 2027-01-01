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
import android.webkit.WebResourceRequest
import android.webkit.WebResourceResponse
import android.webkit.WebSettings
import android.webkit.WebView
import android.webkit.WebViewClient
import androidx.activity.result.contract.ActivityResultContracts
import androidx.appcompat.app.AppCompatActivity
import androidx.core.content.ContextCompat
import androidx.core.view.WindowCompat
import androidx.core.view.WindowInsetsCompat
import androidx.core.view.WindowInsetsControllerCompat
import androidx.webkit.WebViewAssetLoader
import org.json.JSONArray
import org.json.JSONObject
import java.util.concurrent.atomic.AtomicBoolean
import kotlin.math.abs

/**
 * Fullscreen landscape WebView host for the Defender L663 Pixel 8/9 road-test prototype.
 * Serves the single-source-of-truth L663 HTML/SVG UI via WebViewAssetLoader (HTTPS local origin)
 * backed by real Android BLE OBDLink CX telemetry, Pixel GPS, IMU/Compass, and Lux sensor.
 */
class MainActivity : AppCompatActivity() {

    companion object {
        private const val APP_HOST = "appassets.androidplatform.net"
        private const val APP_URL = "https://$APP_HOST/assets/index.html?mode=android"
    }

    private lateinit var webView: WebView
    private lateinit var bleManager: ObdBleManager
    private lateinit var sensorsManager: VehicleSensorsManager

    private val mainHandler = Handler(Looper.getMainLooper())
    private val pushScheduled = AtomicBoolean(false)
    @Volatile private var pageLoaded = false

    private val requiredPermissions = arrayOf(
        Manifest.permission.BLUETOOTH_SCAN,
        Manifest.permission.BLUETOOTH_CONNECT,
        Manifest.permission.ACCESS_FINE_LOCATION,
        Manifest.permission.ACCESS_COARSE_LOCATION
    )

    private val permissionLauncher = registerForActivityResult(
        ActivityResultContracts.RequestMultiplePermissions()
    ) { _ ->
        syncPermissionsAndStart()
    }

    @SuppressLint("SetJavaScriptEnabled")
    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)

        window.addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
        hideSystemBars()

        val assetLoader = WebViewAssetLoader.Builder()
            .setDomain(APP_HOST)
            .addPathHandler("/assets/", WebViewAssetLoader.AssetsPathHandler(this))
            .build()

        webView = WebView(this).apply {
            setBackgroundColor(0xFF000000.toInt())
            settings.javaScriptEnabled = true
            settings.domStorageEnabled = true
            settings.cacheMode = WebSettings.LOAD_NO_CACHE
            settings.allowFileAccess = false
            settings.allowContentAccess = false
            settings.useWideViewPort = true
            settings.loadWithOverviewMode = true
            addJavascriptInterface(AndroidBridge(), "DefenderAndroid")
            webViewClient = object : WebViewClient() {
                override fun shouldInterceptRequest(
                    view: WebView,
                    request: WebResourceRequest
                ): WebResourceResponse? = assetLoader.shouldInterceptRequest(request.url)

                override fun shouldOverrideUrlLoading(
                    view: WebView,
                    request: WebResourceRequest
                ): Boolean {
                    // Block navigation away from our local appassets origin while JS bridge is attached
                    return request.url.host != APP_HOST
                }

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
            onDtcResult = { dtcs, err -> pushDtcsToWeb(dtcs, err) },
            onProbeProgress = { payload -> pushProbeUpdateToWeb(payload) }
        )

        webView.loadUrl(APP_URL)

        val missing = requiredPermissions.filter { !hasPerm(it) }
        if (missing.isEmpty()) {
            syncPermissionsAndStart()
        } else {
            permissionLauncher.launch(missing.toTypedArray())
        }
    }

    override fun onStart() {
        super.onStart()
        sensorsManager.startSensors()
        syncPermissionsAndStart()
    }

    override fun onStop() {
        sensorsManager.stopAll()
        super.onStop()
    }

    override fun onWindowFocusChanged(hasFocus: Boolean) {
        super.onWindowFocusChanged(hasFocus)
        if (hasFocus) hideSystemBars()
    }

    override fun onDestroy() {
        pageLoaded = false
        sensorsManager.stopAll()
        bleManager.stop()
        mainHandler.removeCallbacksAndMessages(null)
        webView.removeJavascriptInterface("DefenderAndroid")
        webView.destroy()
        super.onDestroy()
    }

    private fun hasPerm(perm: String): Boolean =
        ContextCompat.checkSelfPermission(this, perm) == PackageManager.PERMISSION_GRANTED

    private fun syncPermissionsAndStart() {
        val btOk = hasPerm(Manifest.permission.BLUETOOTH_SCAN) &&
            hasPerm(Manifest.permission.BLUETOOTH_CONNECT)
        if (btOk) {
            bleManager.start()
        } else {
            bleManager.setPermissionDenied()
        }

        if (hasPerm(Manifest.permission.ACCESS_FINE_LOCATION) ||
            hasPerm(Manifest.permission.ACCESS_COARSE_LOCATION)
        ) {
            sensorsManager.startGps()
        }
    }

    private fun hideSystemBars() {
        WindowCompat.setDecorFitsSystemWindows(window, false)
        val controller = WindowInsetsControllerCompat(window, window.decorView)
        controller.systemBarsBehavior =
            WindowInsetsControllerCompat.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE
        controller.hide(WindowInsetsCompat.Type.systemBars())
    }

    private fun scheduleTelemetryPush() {
        if (!pageLoaded || isDestroyed) return
        if (pushScheduled.compareAndSet(false, true)) {
            mainHandler.postDelayed({
                pushScheduled.set(false)
                pushTelemetryNow()
            }, 100L) // Smooth 10 Hz cap
        }
    }

    private fun pushTelemetryNow() {
        if (!pageLoaded || isDestroyed) return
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

        val st = bleManager.parserState
        val chassisObj: JSONObject
        val mhevHealthObj: JSONObject
        synchronized(st.extLock) {
            chassisObj = JSONObject().apply {
                put("tirePsi", JSONArray().apply { for (v in st.tirePsi) put(v.toDouble()) })
                put("tirePsiValid", JSONArray().apply { for (v in st.tirePsiValid) put(v) })
                put("tireTempF", JSONArray().apply { for (v in st.tireTempF) put(v.toDouble()) })
                put("tireTempValid", JSONArray().apply { for (v in st.tireTempValid) put(v) })
                put("airSpringPsi", JSONArray().apply { for (v in st.airSpringPsi) put(v.toDouble()) })
                put("airSpringValid", JSONArray().apply { for (v in st.airSpringValid) put(v) })
                put("suspHeightRaw", st.suspHeightRaw)
                put("suspHeightValid", st.suspHeightValid)
                put("terrainModeRaw", st.terrainModeRaw)
                put("terrainModeValid", st.terrainModeValid)
                put("gearRaw", st.gearRaw)
                put("gearValid", st.gearValid)
                put("tcaseHighRange", st.tcaseHighRange)
                put("tcaseRawPos", st.tcaseRawPos)
                put("tcaseValid", st.tcaseValid)
                put("engineTorqueLbFt", st.engineTorqueLbFt.toDouble())
                put("engineTorqueValid", st.engineTorqueValid)
                put("wheelSpeedMph", JSONArray().apply { for (v in st.wheelSpeedMph) put(v.toDouble()) })
                put("wheelSpeedValid", st.wheelSpeedValid)
            }
            mhevHealthObj = JSONObject().apply {
                put("packV", st.mhevPackV.toDouble())
                put("packVValid", st.mhevPackVValid)
                put("cellMaxMv", st.mhevCellMaxMv)
                put("cellMinMv", st.mhevCellMinMv)
                put("cellsValid", st.mhevCellsValid)
                put("tempMaxF", st.mhevTempMaxF.toDouble())
                put("tempMinF", st.mhevTempMinF.toDouble())
                put("tempValid", st.mhevTempValid)
            }
        }

        val payload = JSONObject().apply {
            put("obdConnected", bleManager.isConnected)
            put("obdStatusText", bleManager.statusText)
            put("obdInfoLine", bleManager.infoLine)
            put("values", valuesObj)
            put("valid", validObj)
            put("chassis", chassisObj)
            put("mhevHealth", mhevHealthObj)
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

    private fun pushDtcsToWeb(dtcs: List<ObdProtocol.DtcEntry>?, error: String?) {
        val obj = JSONObject()
        if (error != null) {
            obj.put("error", error)
        } else {
            val arr = JSONArray()
            for (d in dtcs.orEmpty()) {
                arr.put(JSONObject().apply {
                    put("code", d.code)
                    put("desc", d.desc)
                })
            }
            obj.put("dtcs", arr)
        }
        val escaped = JSONObject.quote(obj.toString())
        mainHandler.post {
            if (pageLoaded && !isDestroyed) {
                webView.evaluateJavascript("window.onAndroidDtcs($escaped);", null)
            }
        }
    }

    private fun pushProbeUpdateToWeb(payload: JSONObject) {
        val escaped = JSONObject.quote(payload.toString())
        mainHandler.post {
            if (pageLoaded && !isDestroyed) {
                webView.evaluateJavascript("window.onAndroidPidProbeUpdate($escaped);", null)
            }
        }
    }

    private fun pushSnapshotToWeb(payload: JSONObject) {
        val escaped = JSONObject.quote(payload.toString())
        mainHandler.post {
            if (pageLoaded && !isDestroyed) {
                webView.evaluateJavascript("window.onAndroidSignalSnapshot($escaped);", null)
            }
        }
    }

    private fun pushDevExportResultToWeb(payload: JSONObject) {
        val escaped = JSONObject.quote(payload.toString())
        mainHandler.post {
            if (pageLoaded && !isDestroyed) {
                webView.evaluateJavascript("window.onAndroidDevExportResult($escaped);", null)
            }
        }
    }

    private fun saveJsonToDownloads(fileName: String, content: String): String? {
        val values = ContentValues().apply {
            put(MediaStore.Downloads.DISPLAY_NAME, fileName)
            put(MediaStore.Downloads.MIME_TYPE, "application/json")
            put(MediaStore.Downloads.RELATIVE_PATH, Environment.DIRECTORY_DOWNLOADS)
            put(MediaStore.Downloads.IS_PENDING, 1)
        }
        val uri = contentResolver.insert(MediaStore.Downloads.EXTERNAL_CONTENT_URI, values)
            ?: return null
        return try {
            contentResolver.openOutputStream(uri)?.use { out ->
                out.write(content.toByteArray(Charsets.UTF_8))
                out.flush()
            } ?: throw IllegalStateException("Failed to open Downloads OutputStream")
            val done = ContentValues().apply { put(MediaStore.Downloads.IS_PENDING, 0) }
            contentResolver.update(uri, done, null, null)
            "Downloads/$fileName"
        } catch (_: Exception) {
            try { contentResolver.delete(uri, null, null) } catch (_: Exception) {}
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
        fun startTccmScan() {
            bleManager.runTccmDiscovery(recheckHitsOnly = false) { name, json -> saveJsonToDownloads(name, json) }
        }

        @JavascriptInterface
        fun startTccmRecheck() {
            bleManager.runTccmDiscovery(recheckHitsOnly = true) { name, json -> saveJsonToDownloads(name, json) }
        }

        @JavascriptInterface
        fun cancelPidProbe() {
            bleManager.cancelProbe()
        }

        @JavascriptInterface
        fun captureSignalSnapshot() {
            bleManager.runFastSignalSnapshot { payload -> pushSnapshotToWeb(payload) }
        }

        @JavascriptInterface
        fun exportDevSession(fileName: String, jsonContent: String) {
            val base = fileName.replace(Regex("[^A-Za-z0-9._-]"), "_").trim('_')
            val safeName = if (base.endsWith(".json", ignoreCase = true)) base else "${base.ifEmpty { "DefenderL663_dev_session" }}.json"
            val savedPath = saveJsonToDownloads(safeName, jsonContent)
            mainHandler.post {
                if (!isDestroyed) {
                    val cm = getSystemService(Context.CLIPBOARD_SERVICE) as ClipboardManager
                    cm.setPrimaryClip(ClipData.newPlainText("Defender L663 Dev Signal Session", jsonContent))
                }
            }
            pushDevExportResultToWeb(JSONObject().apply {
                put("ok", true)
                put("savedPath", savedPath ?: "")
                put("copiedToClipboard", true)
            })
        }

        @JavascriptInterface
        fun setScreenBrightness(level: Double) {
            val target = if (level < 0.0) {
                WindowManager.LayoutParams.BRIGHTNESS_OVERRIDE_NONE
            } else {
                level.toFloat().coerceIn(0.12f, 1.0f)
            }
            mainHandler.post {
                if (isDestroyed) return@post
                val lp = window.attributes
                if (abs(lp.screenBrightness - target) > 0.02f) {
                    lp.screenBrightness = target
                    window.attributes = lp
                }
            }
        }

        @JavascriptInterface
        fun copyToClipboard(text: String) {
            mainHandler.post {
                if (isDestroyed) return@post
                val cm = getSystemService(Context.CLIPBOARD_SERVICE) as ClipboardManager
                cm.setPrimaryClip(ClipData.newPlainText("Defender P400 PID Report", text))
            }
        }
    }
}
