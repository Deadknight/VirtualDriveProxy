plugins { id("com.android.application") }
android {
    namespace = "com.virtualdrive.proxy.controller"
    compileSdk = 36
    defaultConfig {
        applicationId = "com.virtualdrive.proxy.controller"
        minSdk = 26
        targetSdk = 35
        versionCode = 4
        versionName = "0.1.3"
    }
    compileOptions { sourceCompatibility = JavaVersion.VERSION_17; targetCompatibility = JavaVersion.VERSION_17 }
}
dependencies { implementation("com.squareup.okhttp3:okhttp:4.12.0") }
