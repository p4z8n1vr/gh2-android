plugins {
    id("com.android.application")
    id("org.jetbrains.kotlin.plugin.compose")
}

val repo = rootDir.parentFile
fun gitOutput(vararg args: String) = providers.exec {
    workingDir(repo)
    commandLine("git", *args)
}.standardOutput.asText.get().trim()

check(gitOutput("rev-parse", "--is-shallow-repository") == "false") {
    "Full Git history is required for versionCode. Run git fetch --unshallow."
}
val commitCount = gitOutput("rev-list", "--count", "HEAD").toInt()
val signingEnv = listOf("GH2_KEYSTORE", "GH2_KEYSTORE_PASSWORD", "GH2_KEY_ALIAS", "GH2_KEY_PASSWORD")
    .associateWith { providers.environmentVariable(it).orNull?.takeIf(String::isNotBlank) }
val signRelease = signingEnv.values.all { it != null }
val jobs = providers.environmentVariable("CMAKE_BUILD_PARALLEL_LEVEL").orElse("2")
val recompile = tasks.register<Exec>("recompile") {
    group = "build"
    description = "Translate the local US retail PS2 executable to C++ on the host."
    workingDir(repo)
    commandLine(providers.environmentVariable("PYTHON").orElse("python3").get(), "tools/recompile.py")
    environment("CMAKE_BUILD_PARALLEL_LEVEL", jobs.get())
    inputs.files(
        repo.resolve("assets/SLUS_214.47"),
        repo.resolve("config/gh2-retail.symbols"),
        repo.resolve("config/stub-denylist.txt"),
        repo.resolve("config/executables.toml"),
        repo.resolve("tools/recompile.py"),
        repo.resolve("tools/symbolize.py"),
        repo.resolve("cmake/dep_cache.cmake"),
    )
    inputs.files(fileTree(repo.resolve("lib/PS2Recomp")) {
        include("CMakeLists.txt", "ps2xAnalyzer/**", "ps2xRecomp/**")
    })
    outputs.dir(repo.resolve("build/android-recomp"))
}

// The game target is configured from the list of translated source files.
tasks.configureEach {
    if (name.startsWith("configureCMake")) dependsOn(recompile)
}

android {
    namespace = "com.p4z8n1vr.gh2"
    compileSdk {
        version = release(37) {
            minorApiLevel = 2
            sdkExtension = 25
        }
    }
    buildToolsVersion = "37.0.0"
    ndkVersion = "30.0.16248370"

    defaultConfig {
        applicationId = "com.p4z8n1vr.gh2"
        minSdk = 33
        targetSdk = 37
        versionCode = commitCount
        versionName = providers.fileContents(rootProject.layout.projectDirectory.file("version.txt")).asText.get().trim()
        ndk { abiFilters += "arm64-v8a" }
        externalNativeBuild.cmake {
            targets += listOf("GHClassic", "SDL3-shared", "gh2vulkan", "main_hook", "hook_impl")
            arguments += listOf(
                "-DANDROID_STL=c++_static",
                "-DCMAKE_POLICY_VERSION_MINIMUM=3.5",
                "-DCMAKE_PROJECT_TOP_LEVEL_INCLUDES=${repo.invariantSeparatorsPath}/cmake/dep_cache.cmake",
                "-DGHC_DEP_CACHE=${repo.invariantSeparatorsPath}/build/.cache/GHClassic/deps",
                "-DCMAKE_JOB_POOLS=compile=${jobs.get()}",
                "-DCMAKE_JOB_POOL_COMPILE=compile",
            )
        }
    }

    // AdrenoTools needs the hook libraries extracted under nativeLibraryDir.
    packaging.jniLibs.useLegacyPackaging = true
    val releaseKey = if (signRelease) {
        signingConfigs.create("release") {
            storeFile = repo.resolve(signingEnv.getValue("GH2_KEYSTORE")!!)
            storePassword = signingEnv.getValue("GH2_KEYSTORE_PASSWORD")
            keyAlias = signingEnv.getValue("GH2_KEY_ALIAS")
            keyPassword = signingEnv.getValue("GH2_KEY_PASSWORD")
        }
    } else {
        logger.warn("GH2 release credentials incomplete. Using the local debug certificate.")
        signingConfigs.getByName("debug")
    }
    releaseKey.apply {
        enableV1Signing = true
        enableV2Signing = true
        enableV3Signing = true
    }
    buildTypes.getByName("release") {
        signingConfig = releaseKey
        isMinifyEnabled = true
        isShrinkResources = true
        proguardFiles(getDefaultProguardFile("proguard-android-optimize.txt"), "proguard-rules.pro")
    }

    externalNativeBuild.cmake {
        path = repo.resolve("CMakeLists.txt")
        version = "4.4.5"
    }
    sourceSets["main"].java.directories += "../SDL/android-project/app/src/main/java"
    buildFeatures { compose = true }
    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }
}

dependencies {
    testImplementation("junit:junit:4.13.2")
    implementation(platform("androidx.compose:compose-bom:2026.12.00"))
    implementation("androidx.activity:activity-compose:1.13.1")
    implementation("androidx.core:core-ktx:1.20.0")
    implementation("androidx.customview:customview:1.2.0")
    implementation("androidx.lifecycle:lifecycle-viewmodel:2.11.1")
    implementation("androidx.compose.material3:material3")
}
