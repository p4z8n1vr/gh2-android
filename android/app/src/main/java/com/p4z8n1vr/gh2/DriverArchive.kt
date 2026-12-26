package com.p4z8n1vr.gh2

import java.io.File
import java.io.InputStream
import java.util.zip.ZipInputStream

/** Accept a flat AdrenoTools package. Never extract paths or links from the archive. */
internal object DriverArchive {
    private val libraryName = Regex("[A-Za-z0-9_][A-Za-z0-9_.+-]{0,126}\\.so")
    private const val MAX_BYTES = 128L * 1024 * 1024
    private const val META_LIMIT = 65536L

    fun extract(input: InputStream, destination: File): String {
        require(destination.mkdir())
        val entries = mutableSetOf<String>()
        var remaining = MAX_BYTES
        ZipInputStream(input.buffered()).use { stream ->
            val buffer = ByteArray(65536)
            while (true) {
                val entry = stream.nextEntry ?: break
                val name = entry.name
                require(entries.add(name) && entries.size <= 32 && !entry.isDirectory)
                val metadata = name == "meta.json"
                require(metadata || libraryName.matches(name))
                val target = destination.resolve(name)
                target.outputStream().use { output ->
                    check(target.setReadOnly())
                    var written = 0L
                    while (true) {
                        val count = stream.read(buffer)
                        if (count < 0) break
                        remaining -= count
                        written += count
                        require(remaining >= 0 && (!metadata || written <= META_LIMIT))
                        output.write(buffer, 0, count)
                    }
                }
                if (!metadata) require(isArm64(target))
            }
        }
        require("meta.json" in entries)
        return destination.resolve("meta.json").readText()
    }

    fun library(directory: File, name: String): File {
        require(libraryName.matches(name))
        return directory.resolve(name).also { require(it.isFile && isArm64(it)) }
    }

    private fun isArm64(file: File): Boolean {
        val header = file.inputStream().use { it.readNBytes(64) }
        // ELF64, little endian, shared object, EM_AARCH64.
        return header.size == 64 && header.take(7) == listOf<Byte>(127, 69, 76, 70, 2, 1, 1) &&
            header[16].toInt() == 3 && header[17].toInt() == 0 &&
            header[18] == 183.toByte() && header[19].toInt() == 0
    }
}
