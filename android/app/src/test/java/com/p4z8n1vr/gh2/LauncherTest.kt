package com.p4z8n1vr.gh2

import android.content.pm.ActivityInfo
import java.io.ByteArrayOutputStream
import java.io.File
import java.util.UUID
import java.util.zip.ZipEntry
import java.util.zip.ZipOutputStream
import org.junit.Assert.*
import org.junit.Rule
import org.junit.Test
import org.junit.rules.TemporaryFolder

class LauncherTest {
    @get:Rule val temp = TemporaryFolder()

    @Test fun gameEntersLandscapeOnlyWhenFullscreen() {
        assertEquals(ActivityInfo.SCREEN_ORIENTATION_SENSOR_LANDSCAPE, gameOrientation(multiWindow = false))
        assertEquals(ActivityInfo.SCREEN_ORIENTATION_UNSPECIFIED, gameOrientation(multiWindow = true))
    }

    @Test fun sharedStorageMigratesWithoutReplacingProgress() {
        val legacy = temp.newFolder("private")
        val root = temp.root.resolve("GH2")
        val files = GameFiles(root, legacy)
        legacy.resolve("save.bin").writeText("old")
        legacy.resolve("settings.ini").writeText("old settings")
        files.prepare()
        assertEquals("old", root.resolve("save.bin").readText())
        root.resolve("save.bin").writeText("career")
        files.prepare()
        assertEquals("career", root.resolve("save.bin").readText())
        assertEquals("old settings", root.resolve("settings.ini").readText())
        assertEquals("old", legacy.resolve("save.bin").readText())
    }

    @Test fun scanSkipsSavesAndUnfinishedCopiesAndRetainsPrivateFallback() {
        val files = GameFiles(temp.newFolder("GH2"), temp.newFolder("old"))
        listOf("save.bin", "pipelines.bin", ".incoming.iso", "a.BIN", "GH2.iso", "bad.txt").forEach {
            files.root.resolve(it).createNewFile()
        }
        files.isoFolder.mkdir()
        files.isoFolder.resolve("my disc.ChD").createNewFile()
        temp.newFolder("old", "PUT_DISC_HERE").resolve("legacy.iso").createNewFile()
        assertEquals(listOf("GH2.iso", "a.BIN", "my disc.ChD", "legacy.iso"), files.candidates().map { it.name }.toList())
    }

    @Test fun publishingDoesNotClobberUnrecognizedImages() {
        val files = GameFiles(temp.newFolder("GH2"), temp.newFolder("old"))
        files.root.resolve("GH2.iso").writeText("existing")
        val src = files.root.resolve(".incoming.iso").apply { writeText("valid") }
        val result = files.publish(src, "iso")
        assertEquals("valid", result.readText())
        assertEquals("existing", files.root.resolve("GH2.iso").readText())
        assertFalse(src.exists())
    }

    @Test fun renderArgumentsPreservePathsAndOptionalFlags() {
        val disc = File("/storage/emulated/0/GH2/my disc.iso")
        val root = disc.parentFile!!
        val system = GameOptions().arguments(root, disc, "/libs", null, "en").toList()
        assertEquals(listOf("--language", "en", "--data", root.path, "--fps", "60", "--height", "720", "--msaa", "4",
            "--overlay", "0", "--renderer", "auto", disc.path), system)
        val custom = GameOptions(120, 1080, 2, 3, vsync = false, wide = false, fastBoot = true,
            renderer = Renderer.VULKAN)
        assertEquals(listOf("--language", "id", "--data", root.path, "--fps", "120", "--height", "1080", "--msaa", "2",
            "--overlay", "3", "--renderer", "vulkan", "--no-vsync", "--classic-aspect", "--fast-boot", "--driver", "/libs",
            "/private/vk.so", disc.path), custom.arguments(root, disc, "/libs", File("/private/vk.so"), "id").toList())
    }

    @Test fun openGlSkipsTheVulkanDriver() {
        val root = File("/storage/emulated/0/GH2")
        val disc = root.resolve("disc.iso")
        val options = GameOptions(renderer = Renderer.fromPreference("opengl"))
        val args = options.arguments(root, disc, "/libs", File("/private/vk.so"), "id")
        assertEquals(listOf("--renderer", "opengl", disc.path), args.takeLast(3))
        assertEquals(Renderer.AUTO, Renderer.fromPreference(null))
        assertEquals(Renderer.AUTO, Renderer.fromPreference("unknown"))
    }

    private fun archive(name: String, library: ByteArray, metadata: ByteArray = "{}".toByteArray()) =
        ByteArrayOutputStream().apply {
            ZipOutputStream(this).use { zip ->
                zip.putNextEntry(ZipEntry("meta.json"))
                zip.write(metadata)
                zip.putNextEntry(ZipEntry(name))
                zip.write(library)
            }
        }.toByteArray().inputStream()

    private val elf = ByteArray(64).apply {
        byteArrayOf(127, 69, 76, 70, 2, 1, 1).copyInto(this)
        this[16] = 3
        this[18] = 183.toByte()
    }

    @Test fun driverMustBeInsidePrivatePackage() {
        val destination = temp.root.resolve("driver")
        assertEquals("{}", DriverArchive.extract(archive("vulkan.adreno.so", elf), destination))
        assertEquals(64L, DriverArchive.library(destination, "vulkan.adreno.so").length())
        assertThrows(IllegalArgumentException::class.java) { DriverArchive.library(destination, "../other.so") }
    }

    @Test fun oneDriverUntilRemovedEvenAfterRestart() {
        val root = temp.newFolder("drivers")
        val source = temp.newFile("original.zip").apply { writeBytes(archive("first.so", elf).readBytes()) }
        var id: String? = null
        fun store() = DriverStore(root, { id }, { id = it; true })
        source.inputStream().use { input ->
            store().install(input) { folder, _ -> DriverArchive.library(folder, "first.so") }
        }
        val first = requireNotNull(store().installed())
        assertThrows(IllegalStateException::class.java) {
            store().install(archive("second.so", elf)) { _, _ -> fail("Second driver must be rejected") }
        }
        assertEquals(listOf(first), root.listFiles()!!.toList())
        assertTrue(first.resolve("first.so").isFile)
        store().remove(first)
        assertNull(id)
        assertNull(store().installed())
        assertFalse(first.exists())
        assertTrue(source.isFile)

        store().install(archive("second.so", elf)) { _, _ -> }
        val second = requireNotNull(store().installed())
        assertThrows(IllegalStateException::class.java) { store().remove(first) }
        assertTrue(second.resolve("second.so").isFile)
        assertEquals(listOf(second), root.listFiles()!!.toList())
    }

    @Test fun interruptedOrInvalidInstallDoesNotOccupyTheDriverSlot() {
        val root = temp.newFolder("drivers")
        val orphan = root.resolve(UUID.randomUUID().toString()).apply { mkdir() }
        val unrelated = root.resolve("other").apply { mkdir() }
        val store = DriverStore(root, { null }, { false })
        assertThrows(IllegalArgumentException::class.java) {
            store.install(archive("invalid.so", byteArrayOf())) { _, _ -> }
        }
        assertThrows(IllegalArgumentException::class.java) {
            store.install(archive("lib.so", elf)) { folder, _ -> DriverArchive.library(folder, "missing.so") }
        }
        assertThrows(IllegalStateException::class.java) {
            store.install(archive("lib.so", elf)) { _, _ -> }
        }
        assertFalse(orphan.exists())
        assertEquals(listOf(unrelated), root.listFiles()!!.toList())
        assertNull(store.installed())
    }

    @Test fun rejectsUnsafeArchivesAndWrongAbi() {
        val invalid = listOf(archive("../outside.so", elf), archive("sub/lib.so", elf),
            archive("lib.so", elf.clone().apply { this[18] = 62 }), archive("lib.so", ByteArray(10)),
            archive("lib.so", elf, ByteArray(65537)))
        invalid.forEachIndexed { index, input ->
            assertThrows(IllegalArgumentException::class.java) {
                DriverArchive.extract(input, temp.root.resolve("bad$index"))
            }
        }
        assertFalse(temp.root.resolve("outside.so").exists())
    }
}
