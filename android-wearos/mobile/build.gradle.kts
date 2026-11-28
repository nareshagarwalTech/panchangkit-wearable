plugins {
    alias(libs.plugins.android.application)
    alias(libs.plugins.kotlin.android)
    alias(libs.plugins.kotlin.compose)
}

val releaseVersionCode = (findProperty("releaseVersionCode") as String?)?.toInt() ?: 1
val releaseVersionName = (findProperty("releaseVersionName") as String?) ?: "1.0.0"

android {
    namespace = "com.nareshagarwal.panchangkit.mobile"
    compileSdk = 35

    defaultConfig {
        // Phone and watch APKs must share an applicationId for the Data Layer to pair them.
        applicationId = "com.nareshagarwal.panchangkit"
        minSdk = 26
        targetSdk = 35
        // Overridden by the release workflow: -PreleaseVersionCode=N -PreleaseVersionName=x.y.z
        versionCode = releaseVersionCode * 10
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
    buildFeatures { compose = true }
    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }
    kotlinOptions { jvmTarget = "17" }
}

dependencies {
    implementation(project(":core"))
    implementation(platform(libs.androidx.compose.bom))
    implementation(libs.androidx.compose.material3)
    implementation(libs.androidx.compose.ui)
    implementation(libs.androidx.compose.ui.tooling.preview)
    implementation(libs.androidx.activity.compose)
    implementation(libs.androidx.lifecycle.runtime.ktx)
    implementation(libs.play.services.wearable)
    implementation(libs.kotlinx.coroutines.play.services)
}
