package com.p4z8n1vr.gh2

import android.app.Application
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import androidx.core.content.edit
import androidx.lifecycle.AndroidViewModel
import androidx.lifecycle.viewModelScope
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
    const val CREDITS = "$SOURCE/blob/main/CREDITS.md"
    const val LICENSE = "$SOURCE/blob/main/LICENSE"
}

// Keep the check and any dismissal across launcher configuration changes.
internal class ReleaseUpdates(app: Application) : AndroidViewModel(app) {
    private val prefs = app.getSharedPreferences("updates", 0)
    var available by mutableStateOf<String?>(null)
        private set

    init {
        viewModelScope.launch {
            available = withContext(Dispatchers.IO) {
                latestUpdate()?.takeUnless { it == prefs.getString("ignored", null) }
            }
        }
    }

    fun dismiss() {
        available = null
    }

    fun ignore() {
        val version = available ?: return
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

        private fun latestUpdate(): String? {
            val installed = version(BuildConfig.VERSION_NAME) ?: return null
            val release = fetchRelease() ?: return null
            if (release.opt("draft") != false || release.opt("prerelease") != false) return null
            val latest = version(release.optString("tag_name")) ?: return null
            val first = latest.indices.firstOrNull { latest[it] != installed[it] } ?: return null
            return if (latest[first] > installed[first]) latest.joinToString(".") else null
        }

        private fun fetchRelease(): JSONObject? {
            try {
                val connection = api.toURL().openConnection() as HttpURLConnection
                try {
                    connection.connectTimeout = 5000
                    connection.readTimeout = 5000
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
