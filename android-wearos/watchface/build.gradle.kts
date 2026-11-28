plugins {
    alias(libs.plugins.android.application)
}

// Watch Face Format faces are resource-only: no Kotlin, no dex. The Wear OS renderer
// interprets res/raw/watchface.xml, which is what makes the face cheap in ambient mode.
android {
    namespace = "com.nareshagarwal.panchangkit.watchface"
    compileSdk = 35

    defaultConfig {
        applicationId = "com.nareshagarwal.panchangkit.watchface"
        minSdk = 33 // WFF version 1 == Wear OS 4
        targetSdk = 34
        versionCode = 1
        versionName = "1.0.0"
    }

    buildTypes {
        release {
            isMinifyEnabled = true // strips nothing here, but shrinks resources
            isShrinkResources = false
        }
    }
}
