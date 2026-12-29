import java.security.MessageDigest
import java.util.zip.ZipFile
import java.util.zip.ZipInputStream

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
val gameAbi = "arm64-v8a"
val sdlDistribution = configurations.create("sdlDistribution") {
    isCanBeConsumed = false
}
val sdlVersion = "3.4.22"
val sdlRevision = gitOutput("-C", "android/SDL", "rev-parse", "HEAD")
val sdlDir = layout.buildDirectory.dir("sdl")
val prepareSdl = tasks.register("prepareSdl") {
    description = "Extract the matching Java and ARM64 libraries from the official SDL Android archive."
    inputs.files(sdlDistribution)
    inputs.property("revision", sdlRevision)
    inputs.property("abi", gameAbi)
    outputs.dir(sdlDir)
    doLast {
        val zip = sdlDistribution.singleFile
        val sha = MessageDigest.getInstance("SHA-256").digest(zip.readBytes()).toHexString()
        check(sha == "803fe14168ce74c638b16a1188d845e893cc52f934795af4cd934861907c3907") {
            "SDL Android archive checksum mismatch"
        }
        ZipFile(zip).use { release ->
            val revision = release.getInputStream(release.getEntry(".git-hash")).bufferedReader().use { it.readText().trim() }
            check(revision == sdlRevision) { "SDL Android archive and C++ headers are from different revisions" }
            val entries = mutableMapOf(
                "classes.jar" to "SDL3.jar",
                "prefab/modules/SDL3-shared/libs/android.$gameAbi/libSDL3.so" to "libSDL3.so",
            )
            ZipInputStream(release.getInputStream(release.getEntry("SDL3-$sdlVersion.aar"))).use { aar ->
                while (entries.isNotEmpty()) {
                    val entry = checkNotNull(aar.nextEntry) { "Missing SDL files: ${entries.keys}" }
                    val output = entries.remove(entry.name) ?: continue
                    sdlDir.get().file(output).asFile.outputStream().use { aar.copyTo(it) }
                }
            }
        }
    }
}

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
    if (name.startsWith("configureCMake")) dependsOn(recompile, prepareSdl)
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
        ndk {
            // ChromeOS x86_64 is outside the ARM64 runtime and Adreno loader targets.
            //noinspection ChromeOsAbiSupport
            abiFilters += gameAbi
        }
        externalNativeBuild.cmake {
            targets += listOf("GHClassic", "gh2vulkan", "main_hook", "hook_impl")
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
    buildFeatures {
        compose = true
        buildConfig = true
    }
    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }
}

androidComponents.onVariants { variant ->
    val output = variant.outputs.single()
    val suffix = "${gameAbi}_${variant.name}.apk"
    output.outputFileName.set(output.versionName.map { version -> "GH2_v${version}_$suffix" })
}

dependencies {
    sdlDistribution("org.libsdl:SDL3:$sdlVersion@zip")
    implementation(files(sdlDir.map { it.file("SDL3.jar") }).builtBy(prepareSdl))
    implementation(platform("androidx.compose:compose-bom:2026.12.00"))
    implementation("androidx.activity:activity-compose:1.13.1")
    implementation("androidx.core:core-ktx:1.20.0")
    implementation("androidx.customview:customview:1.2.0")
    implementation("androidx.lifecycle:lifecycle-viewmodel:2.11.1")
    implementation("androidx.compose.material3:material3")
}
