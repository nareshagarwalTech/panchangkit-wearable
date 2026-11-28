plugins {
    alias(libs.plugins.android.application)
    alias(libs.plugins.kotlin.android)
}

val releaseVersionCode = (findProperty("releaseVersionCode") as String?)?.toInt() ?: 1
val releaseVersionName = (findProperty("releaseVersionName") as String?) ?: "1.0.0"

android {
    namespace = "com.nareshagarwal.panchangkit.wear"
    compileSdk = 35

    defaultConfig {
        applicationId = "com.nareshagarwal.panchangkit" // must match :mobile for Data Layer pairing
        minSdk = 33 // Wear OS 4
        targetSdk = 34
        // Overridden by the release workflow: -PreleaseVersionCode=N -PreleaseVersionName=x.y.z
        versionCode = releaseVersionCode * 10 + 1 // must differ from :mobile, same applicationId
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
            isMinifyEnabled = true
            proguardFiles(getDefaultProguardFile("proguard-android-optimize.txt"))
            signingConfig = signingConfigs.findByName("release")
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
