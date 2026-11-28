plugins {
    alias(libs.plugins.android.application)
    alias(libs.plugins.kotlin.android)
}

android {
    namespace = "com.nareshagarwal.panchangkit.wear"
    compileSdk = 35

    defaultConfig {
        applicationId = "com.nareshagarwal.panchangkit" // must match :mobile for Data Layer pairing
        minSdk = 33 // Wear OS 4
        targetSdk = 34
        versionCode = 1
        versionName = "1.0.0"
    }

    buildTypes {
        release {
            isMinifyEnabled = true
            proguardFiles(getDefaultProguardFile("proguard-android-optimize.txt"))
        }
    }
    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }
    kotlinOptions { jvmTarget = "17" }
}

dependencies {
    implementation(project(":core"))
    implementation(libs.wear.complications.datasource.ktx)
    implementation(libs.play.services.wearable)
}
