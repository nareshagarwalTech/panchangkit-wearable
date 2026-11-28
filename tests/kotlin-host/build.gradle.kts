// Compiles android-wearos/core's Kotlin sources on a plain JVM and runs them against the
// host build of libpanchang_jni, so the Kotlin <-> C contract is checked without an emulator.
//   tests/jni/run_host_jni_test.sh && gradle -p tests/kotlin-host run
plugins {
    kotlin("jvm") version "2.0.21"
    application
}

repositories { mavenCentral() }

kotlin {
    jvmToolchain(17)
    sourceSets["main"].kotlin.srcDir("../../android-wearos/core/src/main/kotlin")
}

application {
    mainClass.set("HostCheckKt")
    applicationDefaultJvmArgs = listOf("-Djava.library.path=${rootDir.resolve("../jni/out").canonicalPath}")
}
