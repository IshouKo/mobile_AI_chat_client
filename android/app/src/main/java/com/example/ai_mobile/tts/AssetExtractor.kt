package com.example.ai_mobile.tts

import android.content.Context
import android.util.Log
import java.io.File
import java.io.FileOutputStream
import java.io.IOException

class AssetExtractor(private val context: Context) {

    interface ProgressListener {
        fun onProgress(current: Int, total: Int, fileName: String)
    }

    /**
     * Extract all files from assets/tts/ to internal storage.
     * Returns the path to the extracted directory.
     */
    fun extractAssets(listener: ProgressListener? = null): String {
        val outputDir = File(context.filesDir, "tts")

        // Check if already extracted (version marker)
        val versionFile = File(outputDir, ".version")
        val currentVersion = getAppVersion()
        if (versionFile.exists() && versionFile.readText() == currentVersion) {
            Log.i(TAG, "Assets already extracted for version $currentVersion")
            return outputDir.absolutePath
        }

        Log.i(TAG, "Extracting assets to ${outputDir.absolutePath}")

        // Clean previous extraction
        if (outputDir.exists()) {
            outputDir.deleteRecursively()
        }
        outputDir.mkdirs()

        // List all files in assets/tts/
        val assetFiles = listAssetFiles("tts")
        val totalFiles = assetFiles.size
        Log.i(TAG, "Found $totalFiles files to extract")

        assetFiles.forEachIndexed { index, assetPath ->
            val fileName = assetPath.removePrefix("tts/")
            listener?.onProgress(index + 1, totalFiles, fileName)

            val outputFile = File(outputDir, fileName)
            outputFile.parentFile?.mkdirs()

            try {
                context.assets.open(assetPath).use { input ->
                    FileOutputStream(outputFile).use { output ->
                        input.copyTo(output, bufferSize = 8192)
                    }
                }
            } catch (e: IOException) {
                Log.e(TAG, "Failed to extract $assetPath: ${e.message}")
                throw e
            }
        }

        // Write version marker
        versionFile.writeText(currentVersion)
        Log.i(TAG, "Asset extraction complete")

        return outputDir.absolutePath
    }

    /**
     * Recursively list all files under the given asset directory.
     */
    private fun listAssetFiles(path: String): List<String> {
        val result = mutableListOf<String>()
        val children = context.assets.list(path) ?: return result

        if (children.isEmpty()) {
            // It's a file, not a directory
            result.add(path)
        } else {
            // It's a directory; recurse
            for (child in children) {
                result.addAll(listAssetFiles("$path/$child"))
            }
        }
        return result
    }

    private fun getAppVersion(): String {
        return try {
            val pInfo = context.packageManager.getPackageInfo(context.packageName, 0)
            "${pInfo.versionName}-${pInfo.longVersionCode}"
        } catch (e: Exception) {
            "1.0-1"
        }
    }

    companion object {
        private const val TAG = "AssetExtractor"
    }
}
