package com.p4z8n1vr.gh2

import java.io.File

internal enum class Renderer(val argument: String) {
    AUTO("auto"), VULKAN("vulkan"), OPENGL("opengl");

    companion object {
        fun fromPreference(value: String?) = entries.firstOrNull { it.argument == value } ?: AUTO
    }
}

internal enum class AntiAliasing {
    OFF, MSAA, FXAA, TAA;

    companion object {
        val samples = listOf(2, 4, 8)

        fun fromPreference(name: String?, count: Int) =
            entries.firstOrNull { it.name == name } ?: if (count == 1) OFF else MSAA

        fun legacySamples(name: String?, count: Int) = when (name) {
            "MSAA_2X" -> 2
            "MSAA_4X" -> 4
            "MSAA_8X" -> 8
            else -> count
        }
    }
}

internal enum class Upscaling {
    OFF, FSR1, FSR2;

    companion object {
        fun fromPreference(name: String?, legacyFsr: Boolean) =
            entries.firstOrNull { it.name == name } ?: if (legacyFsr) FSR1 else OFF
    }
}

internal data class GameOptions(
    val fps: Int = 60,
    val height: Int = 720,
    val antiAliasing: AntiAliasing = AntiAliasing.MSAA,
    val samples: Int = 4,
    val fxaaQuality: Int = 1,
    val taaQuality: Int = 1,
    val upscaling: Upscaling = Upscaling.OFF,
    val fsr1Quality: Int = 1,
    val fsr2Quality: Int = 0,
    val anisotropy: Int = 1,
    val overlay: Int = 0,
    val vsync: Boolean = true,
    val wide: Boolean = true,
    val fastBoot: Boolean = false,
    val renderer: Renderer = Renderer.AUTO,
) {
    companion object {
        val anisotropyLevels = listOf(1, 2, 4, 8, 16)
    }

    // Keep the Vulkan selection when switching temporarily to OpenGL ES.
    val activeUpscaling get() =
        if (renderer == Renderer.OPENGL && upscaling == Upscaling.FSR2) Upscaling.FSR1 else upscaling

    fun arguments(root: File, disc: File, nativeDir: String, driver: File?, language: String) = buildList {
        val aa = if (activeUpscaling == Upscaling.FSR2) AntiAliasing.OFF else antiAliasing
        val count = if (aa == AntiAliasing.MSAA) samples else 1
        addAll(listOf("--language", language))
        addAll(listOf("--data", root.absolutePath, "--fps", fps.toString(), "--height", height.toString(),
            "--msaa", count.toString(), "--overlay", overlay.toString(), "--renderer", renderer.argument))
        if (aa == AntiAliasing.FXAA) addAll(listOf("--fxaa", "--aa-quality", fxaaQuality.toString()))
        if (aa == AntiAliasing.TAA) addAll(listOf("--taa", "--aa-quality", taaQuality.toString()))
        when (activeUpscaling) {
            Upscaling.OFF -> Unit
            Upscaling.FSR1 -> addAll(listOf("--fsr", "--fsr-quality", fsr1Quality.toString()))
            Upscaling.FSR2 -> addAll(listOf("--fsr2", "--fsr-quality", fsr2Quality.toString()))
        }
        if (anisotropy > 1) addAll(listOf("--anisotropy", anisotropy.toString()))
        if (!vsync) add("--no-vsync")
        if (!wide) add("--classic-aspect")
        if (fastBoot) add("--fast-boot")
        if (renderer != Renderer.OPENGL && driver != null) addAll(listOf("--driver", nativeDir, driver.absolutePath))
        add(disc.absolutePath)
    }.toTypedArray()
}
