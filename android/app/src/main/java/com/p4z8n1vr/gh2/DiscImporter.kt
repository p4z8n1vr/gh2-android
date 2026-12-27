package com.p4z8n1vr.gh2

import android.app.Application
import android.net.Uri
import android.os.Environment
import android.os.FileObserver
import android.os.StatFs
import android.os.storage.StorageManager
import android.provider.OpenableColumns
import android.system.ErrnoException
import android.system.OsConstants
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
import kotlinx.coroutines.isActive
import kotlinx.coroutines.currentCoroutineContext
import kotlinx.coroutines.ensureActive
import kotlinx.coroutines.launch
import kotlinx.coroutines.delay
import kotlinx.coroutines.withContext

data class CopyProgress(val bytes: Long, val total: Long?)

// Retain a single import across activity recreation without holding the Activity.
class DiscImporter(private val app: Application) : AndroidViewModel(app) {
    private val files = GameFiles(File(Environment.getExternalStorageDirectory(), "GH2"), app.filesDir)
    val directory get() = files.root
    private var observer: FileObserver? = null
    private var scan: Job? = null
    var access by mutableStateOf(false)
        private set
    var scanning by mutableStateOf(false)
        private set
    private var job: Job? = null
    var image by mutableStateOf<File?>(null)
        private set
    var progress by mutableStateOf<CopyProgress?>(null)
        private set
    var error by mutableStateOf<Int?>(null)
        private set

    fun refresh() {
        if (progress != null) return
        access = Environment.isExternalStorageManager()
        error = null
        observer?.stopWatching()
        scan?.cancel()
        scanning = access
        image = null
        if (!access) return
        scan = viewModelScope.launch {
            try {
                withContext(Dispatchers.IO) { files.prepare() }
                val folders = listOf(directory, files.isoFolder).filter { it.isDirectory }
                observer = object : FileObserver(folders, CLOSE_WRITE or MOVED_TO or MOVED_FROM or DELETE or CREATE or DELETE_SELF) {
                    override fun onEvent(event: Int, path: String?) {
                        if (path != null && (path.startsWith(".") ||
                            (path != "ISO" && path.substringAfterLast('.').lowercase() !in files.formats))) return
                        val source = this
                        viewModelScope.launch {
                            delay(350)
                            if (observer === source && !(event == MOVED_TO && path == image?.name)) refresh()
                        }
                    }
                }.also { it.startWatching() }
                val (match, any) = withContext(Dispatchers.IO) {
                    var any = false
                    val match = files.candidates().firstOrNull { any = true; validate(it) }
                    match to any
                }
                image = match
                if (match == null && any) error = R.string.disc_error
            } catch (e: CancellationException) {
                throw e
            } catch (e: LinkageError) {
                error = R.string.library_error
            } catch (e: Exception) {
                error = R.string.folder_error
            } finally {
                if (currentCoroutineContext().isActive) scanning = false
            }
        }
    }

    override fun onCleared() {
        observer?.stopWatching()
    }

    private fun validate(file: File): Boolean {
        System.loadLibrary("SDL3")
        System.loadLibrary("main")
        return matchesBuild(file.absolutePath)
    }

    fun cancel() = job?.cancel()

    fun startImport(uri: Uri) {
        if (!access || progress != null) return
        scan?.cancel()
        scanning = false
        error = null
        progress = CopyProgress(0, null)
        job = viewModelScope.launch {
            try {
                image = withContext(Dispatchers.IO) { copyAndCheck(uri) }
            } catch (e: CancellationException) {
                throw e
            } catch (e: ImportFailure) {
                error = e.messageId
            } catch (e: LinkageError) {
                Log.e("Guitar Hero 2", "Could not load game libraries", e)
                error = R.string.library_error
            } catch (e: Exception) {
                val errno = generateSequence<Throwable>(e) { it.cause }
                    .filterIsInstance<ErrnoException>().firstOrNull()?.errno
                error = if (errno == OsConstants.ENOSPC || errno == OsConstants.EDQUOT) {
                    R.string.space_error
                } else {
                    Log.w("Guitar Hero 2", "Disc import failed", e)
                    R.string.copy_error
                }
            } finally {
                progress = null
            }
        }
    }

    private fun prepareSpace(size: Long) {
        // Only ask Android to reclaim cache if the copy would otherwise fail.
        if (size <= StatFs(directory.path).availableBytes) return
        val storage = app.getSystemService(StorageManager::class.java)
        try {
            val volume = storage.getUuidForPath(directory)
            if (size > storage.getAllocatableBytes(volume)) throw ImportFailure(R.string.space_error)
            storage.allocateBytes(volume, size)
        } catch (_: IOException) {
            throw ImportFailure(R.string.space_error)
        }
    }

    private suspend fun copyAndCheck(uri: Uri): File {
        val resolver = app.contentResolver
        val columns = arrayOf(OpenableColumns.DISPLAY_NAME, OpenableColumns.SIZE)
        val (format, size) = resolver.query(uri, columns, null, null, null)?.use { cursor ->
            if (!cursor.moveToFirst()) throw IOException()
            val name = cursor.getString(cursor.getColumnIndexOrThrow(OpenableColumns.DISPLAY_NAME))
            val sizeColumn = cursor.getColumnIndex(OpenableColumns.SIZE)
            val length = if (sizeColumn < 0 || cursor.isNull(sizeColumn)) null else cursor.getLong(sizeColumn)
            name.substringAfterLast('.', "").lowercase() to length?.takeIf { it > 0 }
        } ?: throw IOException()
        if (format !in files.formats) throw ImportFailure(R.string.format_error)
        if (size != null) prepareSpace(size)
        val tmp = File.createTempFile(".incoming", ".$format", directory)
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
            if (!validate(tmp)) throw ImportFailure(R.string.disc_error)
            currentCoroutineContext().ensureActive()
            return files.publish(tmp, format)
        } finally {
            tmp.delete()
        }
    }

    private external fun matchesBuild(path: String): Boolean
    private class ImportFailure(val messageId: Int) : Exception()
}
