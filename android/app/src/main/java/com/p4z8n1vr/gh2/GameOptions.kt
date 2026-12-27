package com.p4z8n1vr.gh2

import java.io.File

internal enum class Renderer(val argument: String) {
    AUTO("auto"), VULKAN("vulkan"), OPENGL("opengl");

    companion object {
        fun fromPreference(value: String?) = entries.firstOrNull { it.argument == value } ?: AUTO
    }
}

internal data class GameOptions(
    val fps: Int = 60,
    val height: Int = 720,
    val samples: Int = 4,
    val overlay: Int = 0,
    val vsync: Boolean = true,
    val wide: Boolean = true,
    val fastBoot: Boolean = false,
    val renderer: Renderer = Renderer.AUTO,
) {
    fun arguments(root: File, disc: File, nativeDir: String, driver: File?, language: String) = buildList {
        addAll(listOf("--language", language))
        addAll(listOf("--data", root.absolutePath, "--fps", fps.toString(), "--height", height.toString(),
            "--msaa", samples.toString(), "--overlay", overlay.toString(), "--renderer", renderer.argument))
        if (!vsync) add("--no-vsync")
        if (!wide) add("--classic-aspect")
        if (fastBoot) add("--fast-boot")
        if (renderer != Renderer.OPENGL && driver != null) addAll(listOf("--driver", nativeDir, driver.absolutePath))
        add(disc.absolutePath)
    }.toTypedArray()
}
