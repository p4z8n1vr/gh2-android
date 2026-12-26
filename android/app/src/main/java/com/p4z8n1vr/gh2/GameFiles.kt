package com.p4z8n1vr.gh2

import java.io.File
import java.nio.file.Files

internal class GameFiles(val root: File, private val legacy: File) {
    val formats = setOf("iso", "bin", "chd")
    private val saves = setOf("save.bin", "settings.ini", "state.ini", "input.ini", "GHClassic.ps2")
    val isoFolder = root.resolve("ISO")

    fun prepare() {
        Files.createDirectories(root.toPath())
        check(root.canWrite())
        for (name in saves) {
            val old = legacy.resolve(name)
            val dest = root.resolve(name)
            if (!old.isFile || dest.exists()) continue
            val temp = File.createTempFile(".migration", ".tmp", root)
            try {
                old.copyTo(temp, overwrite = true)
                Files.move(temp.toPath(), dest.toPath())
            } finally {
                temp.delete()
            }
        }
    }

    fun candidates() = sequenceOf(root, isoFolder, legacy.resolve("PUT_DISC_HERE"))
        .flatMap { dir ->
            dir.listFiles().orEmpty().filter {
                !it.isHidden && it.extension.lowercase() in formats && it.isFile &&
                    it.name !in saves && it.name != "pipelines.bin"
            }.sortedWith(compareBy<File> { !it.name.equals("GH2.iso", true) }.thenBy { it.name })
        }

    fun publish(temp: File, extension: String): File {
        require(extension in formats)
        var dest = root.resolve("GH2.$extension")
        var index = 2
        while (dest.exists()) dest = root.resolve("GH2-${index++}.$extension")
        return Files.move(temp.toPath(), dest.toPath()).toFile()
    }
}
