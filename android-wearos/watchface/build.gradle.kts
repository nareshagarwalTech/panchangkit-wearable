plugins {
    alias(libs.plugins.android.application)
}

// Watch Face Format faces are resource-only: no Kotlin, no dex. The Wear OS renderer
// interprets res/raw/watchface.xml, which is what makes the face cheap in ambient mode.
val releaseVersionCode = (findProperty("releaseVersionCode") as String?)?.toInt() ?: 1
val releaseVersionName = (findProperty("releaseVersionName") as String?) ?: "1.0.0"

android {
    namespace = "com.nareshagarwal.panchangkit.watchface"
    compileSdk = 35

    defaultConfig {
        applicationId = "com.nareshagarwal.panchangkit.watchface"
        minSdk = 33 // WFF version 1 == Wear OS 4
        targetSdk = 34
        // Overridden by the release workflow: -PreleaseVersionCode=N -PreleaseVersionName=x.y.z
        versionCode = releaseVersionCode
        versionName = releaseVersionName
    }

    // Release signing comes from the environment so no key material lives in the repository.
    // Locally and in CI without the secrets, release builds are simply left unsigned.
    val keystoreFile = System.getenv("PANCHANG_KEYSTORE_FILE")
    signingConfigs {
        if (!keystoreFile.isNullOrBlank()) {
            create("release") {
                storeFile = file(keystoreFile)
                storePassword = System.getenv("PANCHANG_KEYSTORE_PASSWORD")
                keyAlias = System.getenv("PANCHANG_KEY_ALIAS")
                keyPassword = System.getenv("PANCHANG_KEY_PASSWORD")
            }
        }
    }

    buildTypes {
        release {
            isMinifyEnabled = false // resource-only: there is no code to shrink
            signingConfig = signingConfigs.findByName("release")
        }
    }
}
