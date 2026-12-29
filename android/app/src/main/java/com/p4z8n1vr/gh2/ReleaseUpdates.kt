package com.p4z8n1vr.gh2

import android.app.Application
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import androidx.core.content.edit
import androidx.lifecycle.AndroidViewModel
import androidx.lifecycle.viewModelScope
import com.p4z8n1vr.gh2.UpdateResult.Available
import com.p4z8n1vr.gh2.UpdateResult.Current
import com.p4z8n1vr.gh2.UpdateResult.Failed
import java.io.IOException
import java.net.HttpURLConnection
import java.net.URI
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext
import org.json.JSONException
import org.json.JSONObject

private const val REPO = "p4z8n1vr/gh2-android"

internal object ProjectLinks {
    const val SOURCE = "https://github.com/$REPO"
    const val RELEASE = "$SOURCE/releases/latest"
}

internal sealed interface UpdateResult {
    data class Available(val version: String) : UpdateResult
    data object Current : UpdateResult
    data object Failed : UpdateResult
}

// Keep the check and any dismissal across launcher configuration changes.
internal class ReleaseUpdates(app: Application) : AndroidViewModel(app) {
    private val prefs = app.getSharedPreferences("updates", 0)
    var result by mutableStateOf<UpdateResult?>(null)
        private set
    var manual by mutableStateOf(false)
        private set
    private var request = check()

    private fun check() = viewModelScope.launch {
        val (update, ignored) = withContext(Dispatchers.IO) {
            latestUpdate() to prefs.getString("ignored", null)
        }
        // Ignore applies only to automatic prompts.
        if (manual || (update is Available && update.version != ignored)) result = update
    }

    fun checkNow() {
        manual = true
        result = null
        // A tap during the startup request can use the same response.
        if (!request.isActive) request = check()
    }

    fun dismiss() {
        request.cancel()
        manual = false
        result = null
    }

    fun ignore() {
        val version = (result as? Available)?.version ?: return
        prefs.edit { putString("ignored", version) }
        dismiss()
    }

    companion object {
        private val api = URI("https://api.github.com/repos/$REPO/releases/latest")
        private val versionTag = Regex("""[vV]?([0-9]+)\.([0-9]+)\.([0-9]+)""")

        private fun version(tag: String): List<Int>? {
            val match = versionTag.matchEntire(tag) ?: return null
            return match.groupValues.drop(1).map { it.toIntOrNull() ?: return null }
        }

        private fun latestUpdate(): UpdateResult {
            val installed = version(BuildConfig.VERSION_NAME) ?: return Failed
            val release = fetchRelease() ?: return Failed
            if (release.opt("draft") != false || release.opt("prerelease") != false) return Failed
            val latest = version(release.optString("tag_name")) ?: return Failed
            val first = latest.indices.firstOrNull { latest[it] != installed[it] } ?: return Current
            return if (latest[first] > installed[first]) Available(latest.joinToString(".")) else Current
        }

        private fun fetchRelease(): JSONObject? {
            try {
                val connection = api.toURL().openConnection() as HttpURLConnection
                try {
                    connection.connectTimeout = 5000
                    connection.readTimeout = 5000
                    connection.useCaches = false
                    connection.instanceFollowRedirects = false
                    connection.setRequestProperty("Accept", "application/vnd.github+json")
                    connection.setRequestProperty("User-Agent", "GH2-Android")
                    if (connection.responseCode != HttpURLConnection.HTTP_OK) return null
                    return connection.inputStream.bufferedReader().use { JSONObject(it.readText()) }
                } finally {
                    connection.disconnect()
                }
            } catch (_: IOException) {
                return null
            } catch (_: JSONException) {
                return null
            } catch (_: SecurityException) {
                return null
            }
        }
    }
}
