plugins {
    id("com.android.application") version "8.9.1"
    id("org.jetbrains.kotlin.android") version "2.1.20"
}
android {
    namespace = "dev.near"
    ndkVersion = "27.2.12479018"
    externalNativeBuild { cmake { path = file("../../../CMakeLists.txt") } }
    compileSdk = 35
    sourceSets.getByName("main").assets.srcDir("../../../licenses")
    defaultConfig {
        applicationId = "dev.near.chat"
        minSdk = 29
        ndk { abiFilters += listOf("arm64-v8a", "x86_64") }
        externalNativeBuild { cmake { arguments += "-DANDROID_STL=c++_static" } }
        targetSdk = 35
        versionCode = 27
        versionName = "0.6.24"
    }
    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }
    kotlinOptions { jvmTarget = "17" }
}

dependencies {
    implementation("dev.rikka.shizuku:provider:13.1.5")
    implementation("dev.rikka.shizuku:api:13.1.5")
}
