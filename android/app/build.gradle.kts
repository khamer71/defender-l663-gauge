plugins {
    id("com.android.application")
    id("org.jetbrains.kotlin.android")
}

val generatedWebAssetsDir = layout.buildDirectory.dir("generated/webAssets")

val syncWebUiAsset = tasks.register<Copy>("syncWebUiAsset") {
    from(rootProject.file("../sim/web_preview/index.html"))
    into(generatedWebAssetsDir)
}

android {
    namespace = "com.defenderl663.gauge"
    compileSdk = 35

    defaultConfig {
        applicationId = "com.defenderl663.gauge"
        minSdk = 31
        targetSdk = 35
        versionCode = 2
        versionName = "0.2.0-pixel"
    }

    buildTypes {
        release {
            isMinifyEnabled = false
            proguardFiles(
                getDefaultProguardFile("proguard-android-optimize.txt"),
                "proguard-rules.pro"
            )
        }
    }

    sourceSets {
        getByName("main").assets.srcDir(generatedWebAssetsDir)
    }

    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }

    kotlinOptions {
        jvmTarget = "17"
    }
}

tasks.named("preBuild") {
    dependsOn(syncWebUiAsset)
}

dependencies {
    implementation("androidx.core:core-ktx:1.15.0")
    implementation("androidx.appcompat:appcompat:1.7.0")
    implementation("androidx.webkit:webkit:1.12.1")
    implementation("org.jetbrains.kotlinx:kotlinx-coroutines-android:1.9.0")

    testImplementation("junit:junit:4.13.2")
}
