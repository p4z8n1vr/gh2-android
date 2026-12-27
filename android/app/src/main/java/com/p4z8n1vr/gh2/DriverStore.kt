package com.p4z8n1vr.gh2

import java.io.File
import java.io.InputStream
import java.nio.file.Files
import java.util.UUID

/** One installed package, independent of whether the launcher has enabled it. */
internal class DriverStore(
    private val root: File,
    private val installedId: () -> String?,
    private val saveId: (String?) -> Boolean,
) {
    private fun packageFolder(id: String): File? {
        val uuid = runCatching { UUID.fromString(id) }.getOrNull() ?: return null
        if (uuid.toString() != id) return null
        return root.resolve(id).takeIf { it.isDirectory && !Files.isSymbolicLink(it.toPath()) }
    }

    fun installed(): File? = installedId()?.let(::packageFolder)

    // Only folders created by this installer are eligible for cleanup. Interrupted
    // imports and older versions can leave unreferenced UUID directories behind.
    private fun cleanUnused(keep: File?) {
        for (entry in checkNotNull(root.listFiles())) {
            if (entry != keep && packageFolder(entry.name) != null) check(entry.deleteRecursively())
        }
    }

    fun install(input: InputStream, validate: (File, String) -> Unit) {
        check(installed() == null)
        Files.createDirectories(root.toPath())
        cleanUnused(null)
        val folder = root.resolve(UUID.randomUUID().toString())
        var published = false
        try {
            val json = DriverArchive.extract(input, folder)
            validate(folder, json)
            check(saveId(folder.name))
            published = true
        } finally {
            if (!published) folder.deleteRecursively()
        }
    }

    fun remove(folder: File) {
        check(folder == installed())
        cleanUnused(folder)
        check(folder.deleteRecursively())
        check(saveId(null))
    }
}
