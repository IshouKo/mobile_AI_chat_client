package com.example.ai_mobile.tts

import android.util.Log
import com.facebook.react.bridge.Promise
import com.facebook.react.bridge.ReactApplicationContext
import com.facebook.react.bridge.ReactContextBaseJavaModule
import com.facebook.react.bridge.ReactMethod
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.launch
import kotlinx.coroutines.sync.Mutex
import kotlinx.coroutines.sync.withLock

class OnnxTTSModule(reactContext: ReactApplicationContext) :
    ReactContextBaseJavaModule(reactContext) {

    private var nativeHandle: Long = 0
    private val scope = CoroutineScope(SupervisorJob() + Dispatchers.IO)
    private val initMutex = Mutex()

    override fun getName(): String = "OnnxTTS"

    @ReactMethod
    fun initialize(voice: String, promise: Promise) {
        scope.launch {
            initMutex.withLock {
                try {
                    // Destroy existing engine if any
                    if (nativeHandle != 0L) {
                        nativeDestroy(nativeHandle)
                        nativeHandle = 0
                    }

                    val context = reactApplicationContext

                    // Extract assets (skips if already done for this version)
                    Log.i(TAG, "Extracting assets...")
                    val extractor = AssetExtractor(context)
                    val assetDir = extractor.extractAssets(object : AssetExtractor.ProgressListener {
                        override fun onProgress(current: Int, total: Int, fileName: String) {
                            Log.i(TAG, "Extracting [$current/$total]: $fileName")
                        }
                    })
                    Log.i(TAG, "Assets extracted to: $assetDir")

                    // Select hparams file based on voice
                    val hparamsFile = when (voice) {
                        "itaman" -> "hparams_itaman.json"
                        else -> "hparams.json"  // kiriyama (default)
                    }

                    Log.i(TAG, "Initializing with voice=$voice, hparams=$hparamsFile")
                    if (!nativeLibLoaded) {
                        promise.reject("INIT_FAILED", "Native TTS library not available")
                        return@withLock
                    }

                    val handle = nativeCreate(assetDir, hparamsFile)
                    if (handle == 0L) {
                        promise.reject("INIT_FAILED", "Native TTS engine initialization failed")
                        return@withLock
                    }

                    nativeHandle = handle
                    Log.i(TAG, "TTS engine initialized successfully for voice: $voice")
                    promise.resolve(true)
                } catch (e: Throwable) {
                    Log.e(TAG, "Initialize failed: ${e.message}", e)
                    promise.reject("INIT_ERROR", e.message, e as? Exception)
                }
            }
        }
    }

    @ReactMethod
    fun synthesizeWavBase64(text: String, promise: Promise) {
        scope.launch {
            try {
                if (nativeHandle == 0L) {
                    promise.reject("NOT_INITIALIZED", "TTS engine not initialized")
                    return@launch
                }

                Log.i(TAG, "Synthesizing: $text")
                val wavBase64 = nativeSynthesizeWavBase64(nativeHandle, text)
                if (wavBase64 == null) {
                    promise.reject("SYNTH_FAILED", "Synthesis returned null")
                    return@launch
                }

                Log.i(TAG, "Synthesis complete: ${wavBase64.length} base64 chars")
                promise.resolve(wavBase64)
            } catch (e: Exception) {
                Log.e(TAG, "Synthesis failed: ${e.message}", e)
                promise.reject("SYNTH_ERROR", e.message, e)
            }
        }
    }

    @ReactMethod
    fun switchVoice(voice: String, promise: Promise) {
        scope.launch {
            initMutex.withLock {
                try {
                    // Destroy current engine
                    if (nativeHandle != 0L) {
                        nativeDestroy(nativeHandle)
                        nativeHandle = 0
                        Log.i(TAG, "Previous engine destroyed for voice switch")
                    }

                    val context = reactApplicationContext
                    val extractor = AssetExtractor(context)
                    val assetDir = extractor.extractAssets()

                    val hparamsFile = when (voice) {
                        "itaman" -> "hparams_itaman.json"
                        else -> "hparams.json"
                    }

                    if (!nativeLibLoaded) {
                        promise.reject("SWITCH_FAILED", "Native TTS library not available")
                        return@withLock
                    }

                    Log.i(TAG, "Switching to voice=$voice, hparams=$hparamsFile")
                    val handle = nativeCreate(assetDir, hparamsFile)
                    if (handle == 0L) {
                        promise.reject("SWITCH_FAILED", "Failed to initialize voice: $voice")
                        return@withLock
                    }

                    nativeHandle = handle
                    Log.i(TAG, "Voice switched to: $voice")
                    promise.resolve(true)
                } catch (e: Throwable) {
                    Log.e(TAG, "Voice switch failed: ${e.message}", e)
                    promise.reject("SWITCH_ERROR", e.message, e as? Exception)
                }
            }
        }
    }

    @ReactMethod
    fun destroy(promise: Promise) {
        scope.launch {
            try {
                if (nativeHandle != 0L) {
                    nativeDestroy(nativeHandle)
                    nativeHandle = 0
                    Log.i(TAG, "TTS engine destroyed")
                }
                promise.resolve(true)
            } catch (e: Exception) {
                Log.e(TAG, "Destroy failed: ${e.message}", e)
                promise.reject("DESTROY_ERROR", e.message, e)
            }
        }
    }

    override fun onCatalystInstanceDestroy() {
        super.onCatalystInstanceDestroy()
        if (nativeHandle != 0L) {
            nativeDestroy(nativeHandle)
            nativeHandle = 0
        }
    }

    // JNI native methods
    private external fun nativeCreate(assetDir: String, hparamsFile: String): Long
    private external fun nativeSynthesize(handle: Long, text: String): FloatArray?
    private external fun nativeSynthesizeWavBase64(handle: Long, text: String): String?
    private external fun nativeDestroy(handle: Long)

    companion object {
        private const val TAG = "OnnxTTSModule"
        var nativeLibLoaded = false
            private set

        init {
            try {
                System.loadLibrary("tts_native")
                nativeLibLoaded = true
            } catch (e: UnsatisfiedLinkError) {
                Log.w(TAG, "tts_native library not available: ${e.message}")
                nativeLibLoaded = false
            }
        }
    }
}
