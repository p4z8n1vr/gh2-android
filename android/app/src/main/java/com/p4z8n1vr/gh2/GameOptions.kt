package com.p4z8n1vr.gh2

import java.io.File

internal data class GameOptions(
    val fps: Int = 60,
    val height: Int = 720,
    val samples: Int = 4,
    val overlay: Int = 0,
    val vsync: Boolean = true,
    val wide: Boolean = true,
    val fastBoot: Boolean = false,
) {
    fun arguments(root: File, disc: File, nativeDir: String, driver: File?) = buildList {
        addAll(listOf("--data", root.absolutePath, "--fps", fps.toString(), "--height", height.toString(),
            "--msaa", samples.toString(), "--overlay", overlay.toString()))
        if (!vsync) add("--no-vsync")
        if (!wide) add("--classic-aspect")
        if (fastBoot) add("--fast-boot")
        if (driver != null) addAll(listOf("--driver", nativeDir, driver.absolutePath))
        add(disc.absolutePath)
    }.toTypedArray()
}
