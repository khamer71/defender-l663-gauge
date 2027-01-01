# Keep JavascriptInterface methods if minify is ever enabled
-keepclassmembers class com.defenderl663.gauge.MainActivity$AndroidBridge {
    @android.webkit.JavascriptInterface <methods>;
}
