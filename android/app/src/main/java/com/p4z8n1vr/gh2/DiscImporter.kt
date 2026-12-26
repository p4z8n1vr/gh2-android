package com.p4z8n1vr.gh2

import android.app.Application
import android.net.Uri
import android.os.storage.StorageManager
import android.provider.OpenableColumns
import android.util.Log
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import androidx.lifecycle.AndroidViewModel
import androidx.lifecycle.viewModelScope
import java.io.File
import java.io.IOException
import kotlinx.coroutines.CancellationException
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.Job
import kotlinx.coroutines.currentCoroutineContext
import kotlinx.coroutines.ensureActive
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext

data class CopyProgress(val bytes: Long, val total: Long?)

// Retain a single import across activity recreation without holding the Activity.
class DiscImporter(private val app: Application) : AndroidViewModel(app) {
    private val formats = setOf("iso", "bin", "chd")
    private val directory = File(app.filesDir, "PUT_DISC_HERE")
    private fun disc(format: String) = File(directory, "GH2.$format")
    private fun staging(format: String) = File(app.filesDir, "incoming.$format")
    private fun installed() = formats.map(::disc).filter { it.isFile }.maxByOrNull { it.lastModified() }

    private var job: Job? = null
    var image by mutableStateOf<File?>(null)
        private set
    var progress by mutableStateOf<CopyProgress?>(null)
        private set
    var error by mutableStateOf<Int?>(null)
        private set

    init {
        // Recover space if the process died during a multi-gigabyte copy.
        formats.forEach { staging(it).delete() }
        image = installed()
    }

    fun cancel() = job?.cancel()

    fun startImport(uri: Uri) {
        if (progress != null) return
        error = null
        progress = CopyProgress(0, null)
        job = viewModelScope.launch {
            try {
                withContext(Dispatchers.IO) { copyAndCheck(uri) }
            } catch (e: CancellationException) {
                throw e
            } catch (e: ImportFailure) {
                error = e.messageId
            } catch (e: LinkageError) {
                Log.e("Guitar Hero 2", "Could not load game libraries", e)
                error = R.string.library_error
            } catch (e: Exception) {
                Log.w("Guitar Hero 2", "Disc import failed", e)
                error = R.string.copy_error
            } finally {
                image = installed()
                progress = null
            }
        }
    }

    private suspend fun copyAndCheck(uri: Uri) {
        val resolver = app.contentResolver
        val columns = arrayOf(OpenableColumns.DISPLAY_NAME, OpenableColumns.SIZE)
        val (format, size) = resolver.query(uri, columns, null, null, null)?.use { cursor ->
            if (!cursor.moveToFirst()) throw IOException()
            val name = cursor.getString(cursor.getColumnIndexOrThrow(OpenableColumns.DISPLAY_NAME))
            val sizeColumn = cursor.getColumnIndex(OpenableColumns.SIZE)
            val length = if (sizeColumn < 0 || cursor.isNull(sizeColumn)) null else cursor.getLong(sizeColumn)
            name.substringAfterLast('.', "").lowercase() to length?.takeIf { it > 0 }
        } ?: throw IOException()
        if (format !in formats) throw ImportFailure(R.string.format_error)
        if (size != null) {
            val storage = app.getSystemService(StorageManager::class.java)
            val volume = storage.getUuidForPath(app.filesDir)
            if (size > storage.getAllocatableBytes(volume)) throw ImportFailure(R.string.space_error)
        }

        val tmp = staging(format)
        try {
            val input = resolver.openInputStream(uri) ?: throw IOException()
            input.use {
                tmp.outputStream().use { output ->
                    val buffer = ByteArray(1024 * 1024)
                    var copied = 0L
                    while (true) {
                        currentCoroutineContext().ensureActive()
                        val read = input.read(buffer)
                        if (read < 0) break
                        output.write(buffer, 0, read)
                        copied += read
                        progress = CopyProgress(copied, size)
                    }
                    if (copied == 0L || (size != null && copied != size)) throw IOException()
                    output.fd.sync()
                }
            }
            currentCoroutineContext().ensureActive()
            System.loadLibrary("SDL3")
            System.loadLibrary("main")
            if (!matchesBuild(tmp.absolutePath)) throw ImportFailure(R.string.disc_error)

            currentCoroutineContext().ensureActive()
            directory.mkdirs()
            // Both paths are on internal storage. Only publish a complete file.
            if (!tmp.renameTo(disc(format))) throw IOException()
            (formats - format).forEach { disc(it).delete() }
        } finally {
            tmp.delete()
        }
    }

    private external fun matchesBuild(path: String): Boolean
    private class ImportFailure(val messageId: Int) : Exception()
}
