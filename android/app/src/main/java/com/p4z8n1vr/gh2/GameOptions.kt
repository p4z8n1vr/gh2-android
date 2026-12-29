package com.p4z8n1vr.gh2

import java.io.File

internal enum class Renderer(val argument: String) {
    AUTO("auto"), VULKAN("vulkan"), OPENGL("opengl");

    companion object {
        fun fromPreference(value: String?) = entries.firstOrNull { it.argument == value } ?: AUTO
    }
}

internal enum class AntiAliasing(val samples: Int = 1) {
    OFF, MSAA_2X(2), MSAA_4X(4), MSAA_8X(8), FXAA, TAA;

    companion object {
        fun fromPreference(value: String?, legacySamples: Int) =
            entries.firstOrNull { it.name == value } ?: when (legacySamples) {
                1 -> OFF
                2 -> MSAA_2X
                8 -> MSAA_8X
                else -> MSAA_4X
            }
    }
}

internal data class GameOptions(
    val fps: Int = 60,
    val height: Int = 720,
    val antiAliasing: AntiAliasing = AntiAliasing.MSAA_4X,
    val fsr: Boolean = false,
    val overlay: Int = 0,
    val vsync: Boolean = true,
    val wide: Boolean = true,
    val fastBoot: Boolean = false,
    val renderer: Renderer = Renderer.AUTO,
) {
    fun arguments(root: File, disc: File, nativeDir: String, driver: File?, language: String) = buildList {
        addAll(listOf("--language", language))
        addAll(listOf("--data", root.absolutePath, "--fps", fps.toString(), "--height", height.toString(),
            "--msaa", antiAliasing.samples.toString(), "--overlay", overlay.toString(), "--renderer", renderer.argument))
        if (antiAliasing == AntiAliasing.FXAA) add("--fxaa")
        if (antiAliasing == AntiAliasing.TAA) add("--taa")
        if (fsr) add("--fsr")
        if (!vsync) add("--no-vsync")
        if (!wide) add("--classic-aspect")
        if (fastBoot) add("--fast-boot")
        if (renderer != Renderer.OPENGL && driver != null) addAll(listOf("--driver", nativeDir, driver.absolutePath))
        add(disc.absolutePath)
    }.toTypedArray()
}
