package com.p4z8n1vr.gh2

import android.app.Application
import android.net.Uri
import android.os.Build
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import androidx.core.content.edit
import androidx.lifecycle.AndroidViewModel
import androidx.lifecycle.viewModelScope
import java.io.File
import java.util.UUID
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext
import org.json.JSONObject

internal class DriverManager(private val app: Application) : AndroidViewModel(app) {
    private val prefs = app.getSharedPreferences("drivers", 0)
    private val root = app.filesDir.resolve("drivers")
    private data class Driver(val name: String, val library: File)

    private fun readDriver(folder: File, json: String): Driver {
        val metadata = JSONObject(json)
        require(metadata.optInt("minApi", 0) <= Build.VERSION.SDK_INT)
        val library = DriverArchive.library(folder, metadata.getString("libraryName"))
        return Driver(metadata.optString("name").trim().take(80).ifBlank { library.name }, library)
    }

    private var installed by mutableStateOf(runCatching {
        val id = UUID.fromString(prefs.getString("installed", null)).toString()
        val folder = root.resolve(id)
        readDriver(folder, folder.resolve("meta.json").readText())
    }.getOrNull())
    val name get() = installed?.name
    var enabled by mutableStateOf(installed != null && prefs.getBoolean("enabled", false))
        private set
    val active get() = installed?.library?.takeIf { enabled && it.isFile }
    var installing by mutableStateOf(false)
        private set
    var failed by mutableStateOf(false)
        private set

    fun select(custom: Boolean) {
        enabled = custom && installed != null
        prefs.edit { putBoolean("enabled", enabled) }
    }

    fun install(uri: Uri) {
        if (installing) return
        installing = true
        failed = false
        val folder = root.resolve(UUID.randomUUID().toString())
        viewModelScope.launch {
            try {
                val driver = withContext(Dispatchers.IO) {
                    root.mkdirs()
                    val json = checkNotNull(app.contentResolver.openInputStream(uri)).use {
                        DriverArchive.extract(it, folder)
                    }
                    val next = readDriver(folder, json)
                    check(prefs.edit().putString("installed", folder.name).putBoolean("enabled", true).commit())
                    next
                }
                val previous = installed?.library?.parentFile
                installed = driver
                enabled = true
                withContext(Dispatchers.IO) { previous?.deleteRecursively() }
            } catch (e: kotlinx.coroutines.CancellationException) {
                throw e
            } catch (_: Exception) {
                failed = true
                withContext(Dispatchers.IO) { folder.deleteRecursively() }
            } finally {
                installing = false
            }
        }
    }
}
