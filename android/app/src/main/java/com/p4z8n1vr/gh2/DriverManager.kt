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
import kotlinx.coroutines.CancellationException
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.launch
import kotlinx.coroutines.sync.Mutex
import kotlinx.coroutines.sync.withLock
import kotlinx.coroutines.withContext
import org.json.JSONObject

internal class DriverManager(private val app: Application) : AndroidViewModel(app) {
    private val prefs = app.getSharedPreferences("drivers", 0)
    private val store = DriverStore(
        root = app.filesDir.resolve("drivers"),
        installedId = { prefs.getString("installed", null) },
        saveId = ::saveDriverId,
    )

    // DriverStore rolls back the install if the synchronous write fails.
    private fun saveDriverId(id: String?): Boolean {
        val editor = if (id == null) {
            prefs.edit().remove("installed").remove("enabled")
        } else {
            prefs.edit().putString("installed", id).putBoolean("enabled", true)
        }
        return editor.commit()
    }

    private data class Driver(val name: String, val library: File)

    private fun readDriver(folder: File, json: String): Driver {
        val metadata = JSONObject(json)
        require(metadata.optInt("minApi", 0) <= Build.VERSION.SDK_INT)
        val library = DriverArchive.library(folder, metadata.getString("libraryName"))
        return Driver(metadata.optString("name").trim().take(80).ifBlank { library.name }, library)
    }

    private fun load(folder: File?) = folder?.let {
        runCatching { readDriver(it, it.resolve("meta.json").readText()) }.getOrNull()
    }

    private var folder by mutableStateOf(store.installed())
    private var installed by mutableStateOf(load(folder))
    val packageId get() = folder?.name
    val name get() = installed?.name
    var enabled by mutableStateOf(installed != null && prefs.getBoolean("enabled", false))
        private set
    val active get() = installed?.library?.takeIf { enabled && it.isFile }
    var busyMessage by mutableStateOf<Int?>(null)
        private set
    var error by mutableStateOf<Int?>(null)
        private set

    fun select(custom: Boolean) {
        if (busyMessage != null || installed == null) return
        enabled = custom
        prefs.edit { putBoolean("enabled", custom) }
    }

    fun install(uri: Uri) {
        if (folder != null) return
        change(R.string.driver_busy, R.string.driver_error) {
            checkNotNull(app.contentResolver.openInputStream(uri)).use { input ->
                store.install(input) { dir, json -> readDriver(dir, json) }
            }
        }
    }

    fun remove(id: String) {
        val target = folder?.takeIf { it.name == id } ?: return
        change(R.string.driver_removing, R.string.driver_remove_error) { store.remove(target) }
    }

    private fun change(progress: Int, failure: Int, action: () -> Unit) {
        if (busyMessage != null) return
        busyMessage = progress
        error = null
        viewModelScope.launch {
            try {
                val (current, driver, failed) = withContext(Dispatchers.IO) {
                    changes.withLock {
                        val failed = try {
                            action()
                            false
                        } catch (e: CancellationException) {
                            throw e
                        } catch (_: Exception) {
                            true
                        }
                        val current = store.installed()
                        Triple(current, load(current), failed)
                    }
                }
                folder = current
                installed = driver
                enabled = driver != null && prefs.getBoolean("enabled", false)
                if (failed) error = failure
            } finally {
                busyMessage = null
            }
        }
    }

    private companion object {
        // Activity recreation can overlap an outstanding archive copy.
        val changes = Mutex()
    }
}
