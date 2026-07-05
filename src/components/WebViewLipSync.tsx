/**
 * WebView-based Lip Sync Component
 *
 * Full pipeline matching the webapp implementation:
 * 1. Load processFrame WASM module for preprocessing/postprocessing
 * 2. Load video frames from avatar video
 * 3. Load facial landmarks from .lms files
 * 4. WASM preprocessing: setCurrentFrameAndLandmarks + preprocessFrame
 * 5. ONNX inference with facegen_v2_ultra_mini.onnx
 * 6. WASM postprocessing: postprocessFrame
 * 7. Synchronized audio playback with frame rendering
 */

import React, { useRef, useCallback, useImperativeHandle, forwardRef, useState, useEffect } from 'react';
import { View, StyleSheet, Text, ActivityIndicator } from 'react-native';
import { WebView } from 'react-native-webview';
import { areTTSAssetsCached, downloadTTSAssets, getCachedTTSData } from '../utils/assetCacheManager';

import { ENV } from '../config/env';

// Server base URL for assets
const getAssetServer = () => ENV.API_BASE_URL;

interface TTSDownloadProgress {
  file: string;
  progress: number;
  totalFiles: number;
  currentFile: number;
}

interface WebViewLipSyncProps {
  avatarId?: string;
  gender?: 'male' | 'female';
  avatarAssetPath?: string; // Custom avatar path like '/assets/backend-development/avatars/custom-avatar'
  onReady?: () => void;
  onTTSReady?: () => void; // Called when TTS WASM model is loaded and ready
  onTTSDownloadProgress?: (progress: TTSDownloadProgress) => void; // Called during TTS model download
  onError?: (error: string) => void;
  onSpeakStart?: () => void;
  onSpeakEnd?: () => void;
  onAudioSynthesized?: (wavBase64: string) => void; // Called when TTS audio is ready for native ML lip sync (no mel)
  onAudioWithMelSynthesized?: (wavBase64: string, melBase64: string, melTimeSteps: number, melChannels: number) => void; // Called with audio + pre-computed mel
  // Style props for visible WebView (Option A)
  style?: any;
  pointerEvents?: 'none' | 'auto' | 'box-none';
}

export interface WebViewLipSyncRef {
  speak: (text: string) => Promise<void>;
  speakWithAudio: (audioBase64: string) => Promise<void>;
  stop: () => void;
  resumeAudio: () => void;
  isReady: () => boolean;
  isTTSReady: () => boolean;
}

const WebViewLipSync = forwardRef<WebViewLipSyncRef, WebViewLipSyncProps>(({
  avatarId,
  gender = 'female',
  avatarAssetPath,
  onReady,
  onTTSReady,
  onTTSDownloadProgress,
  onError,
  onSpeakStart,
  onSpeakEnd,
  onAudioSynthesized,
  onAudioWithMelSynthesized,
  style,
  pointerEvents = 'none',
}, ref) => {
  // Build avatar paths - use custom path if provided, otherwise use gender-based default
  const avatarBasePath = avatarAssetPath || (gender === 'male'
    ? '/assets/common/avatars/male-default'
    : '/assets/common/avatars/female-default');

  // All useRef hooks first (maintain consistent order)
  const webViewRef = useRef<WebView>(null);
  const onTTSDownloadProgressRef = useRef(onTTSDownloadProgress);
  const avatarBasePathRef = useRef(avatarBasePath);

  // All useState hooks (maintain consistent order)
  const [isModelReady, setIsModelReady] = useState(false);
  const [isTTSReady, setIsTTSReady] = useState(false);
  const [isTTSCachedLocally, setIsTTSCachedLocally] = useState(false);
  const [isDownloadingAssets, setIsDownloadingAssets] = useState(false);
  const [downloadError, setDownloadError] = useState<string | null>(null);
  const [assetsReady, setAssetsReady] = useState(false);

  // Keep ref in sync with latest callback
  useEffect(() => {
    onTTSDownloadProgressRef.current = onTTSDownloadProgress;
  }, [onTTSDownloadProgress]);

  // Download all required assets for offline use
  useEffect(() => {
    // TTS WASM download disabled — native ONNX TTS handles synthesis now
    // Just mark assets as ready so the rest of WebViewLipSync (facegen, mel) loads
    setAssetsReady(true);
  }, [gender]); // Only re-run when gender changes

  // Send cached TTS data to WebView when it's ready and cache is available
  // TEMPORARILY DISABLED: bypassing local cache to diagnose TTS WASM crash
  // The local cache may have stale JS/WASM that's incompatible with the server .data file
  useEffect(() => {
    if (isModelReady) {
      console.log('[WebViewLipSync] TTS: skipping local cache, will fetch from server');
      // Don't send local TTS data — let WebView fetch everything from server
    }
  }, [isModelReady, gender]);

  // Send avatar change to WebView when path changes (without reloading WebView)
  useEffect(() => {
    if (avatarBasePathRef.current !== avatarBasePath && isModelReady) {
      console.log(`[WebViewLipSync] Avatar changed to: ${avatarBasePath}`);
      avatarBasePathRef.current = avatarBasePath;
      webViewRef.current?.postMessage(JSON.stringify({
        type: 'loadAvatar',
        avatarBasePath: avatarBasePath,
      }));
    } else {
      avatarBasePathRef.current = avatarBasePath;
    }
  }, [avatarBasePath, isModelReady]);

  // Default avatar path for initial load (gender-based)
  const defaultAvatarBasePath = gender === 'male'
    ? '/assets/common/avatars/male-default'
    : '/assets/common/avatars/female-default';

  // HTML content with full lip sync pipeline using TFLite
  // Note: Uses default avatar path for initial load. Avatar changes are handled
  // via postMessage('loadAvatar') to avoid reloading the entire WebView.
  const htmlContent = `
<!DOCTYPE html>
<html>
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <!-- ONNX Runtime for mel-spectrogram (async — not needed for TTS) -->
  <script async src="${getAssetServer()}/assets/common/packages/onnxruntime/ort.min.js"></script>
  <!-- TensorFlow.js for TFLite inference (async — not needed for TTS) -->
  <script async src="https://cdn.jsdelivr.net/npm/@tensorflow/tfjs@4.10.0/dist/tf.min.js"></script>
  <script async src="https://cdn.jsdelivr.net/npm/@tensorflow/tfjs-tflite@0.0.1-alpha.10/dist/tf-tflite.min.js"></script>
  <!-- processFrame WASM (async — not needed for TTS) -->
  <script async src="${getAssetServer()}/assets/common/wasm/processFrame/processFrameDynamicCustom.js"></script>
</head>
<body style="margin:0;padding:0;overflow:hidden;background:transparent;">
<!-- Idle video loop (visible when not speaking) -->
<video id="idleVideo" style="position:absolute;top:0;left:0;width:100%;height:100%;object-fit:cover;" crossorigin="anonymous" muted playsinline loop autoplay></video>
<!-- Display canvas for lip sync frames (visible when speaking) -->
<canvas id="displayCanvas" style="position:absolute;top:0;left:0;width:100%;height:100%;object-fit:cover;display:none;"></canvas>
<!-- Hidden helper elements for frame extraction -->
<video id="sourceVideo" style="display:none;" crossorigin="anonymous" muted playsinline></video>
<canvas id="frameCanvas" style="display:none;"></canvas>
<script>
  // Configuration
  const ASSET_SERVER = '${getAssetServer()}';
  let AVATAR_BASE_PATH = '${defaultAvatarBasePath}';
  const FPS = 10;
  const MEL_CHANNELS = 80;
  const MEL_STEP_SIZE = 16;
  const MEL_IDX_MULTIPLIER = MEL_CHANNELS / FPS; // 8.0

  // State
  let melSession = null;      // ONNX for mel-spectrogram
  let melSessionReady = false; // Whether ONNX mel session loaded (independent of face gen)
  let tfliteModel = null;     // TFLite for facegen
  let processFrameModule = null;
  let isProcessing = false;
  let modelsReady = false;
  let facegenAvailable = false; // Whether face gen pipeline is usable (WASM+ONNX+TFLite)

  // TTS Worker state - runs in separate thread for better performance
  let ttsWorker = null;
  let ttsReady = false;
  let synthesisTimeoutId = null;
  let lastSynthesisText = '';

  // Local TTS cache (sent from React Native)
  let localTTSData = null; // { jsContent, wasmBase64, dataBase64 }

  // Frame loading state
  let videoElement = null;
  let frameCanvas = null;
  let frameCtx = null;
  let frameCache = new Map();
  let landmarks = new Map();
  let frameCount = 0;
  let currentFrameIndex = 0;
  let isReversing = false;

  // WASM memory pointers
  let resultPtr = null;
  let imgBatchPtr = null;
  let frameDataPtr = null;
  let landmarksDataPtr = null;
  let frameWidth = 0;
  let frameHeight = 0;

  // Frame Worker pool for parallel frame generation
  let frameWorkers = [];       // Array of { worker, ready }
  const NUM_FRAME_WORKERS = 3;
  let tfliteModelBuffer = null; // Retained for cloning to workers
  let wasmScriptText = null;    // processFrame WASM script text for workers

  // Display canvas for direct rendering (Option A: visible WebView)
  let displayCanvas = null;
  let displayCtx = null;

  // Web Audio API for in-WebView audio playback
  let audioContext = null;
  let currentAudioSource = null; // AudioBufferSourceNode

  // Idle video element
  let idleVideoElement = null;

  // Debug logging (safe — won't throw if ReactNativeWebView not ready)
  function log(msg) {
    try {
      window.ReactNativeWebView.postMessage(JSON.stringify({ type: 'log', message: msg }));
    } catch (e) {
      console.log('[WebViewLipSync]', msg);
    }
  }

  function sendError(msg) {
    try {
      window.ReactNativeWebView.postMessage(JSON.stringify({ type: 'error', message: msg }));
    } catch (e) {
      console.error('[WebViewLipSync]', msg);
    }
  }

  // Catch any unhandled errors and forward to RN
  window.onerror = function(msg, url, line, col, error) {
    log('UNHANDLED ERROR: ' + msg + ' at ' + url + ':' + line + ':' + col);
    return false;
  };

  // Initialize ONNX mel session in background (non-blocking)
  async function initializeMelSession() {
    try {
      if (typeof ort === 'undefined') {
        log('ONNX Runtime not loaded yet, waiting...');
        // Wait up to 30s for ort.min.js to load (it's async)
        for (var i = 0; i < 60; i++) {
          await new Promise(function(r) { setTimeout(r, 500); });
          if (typeof ort !== 'undefined') break;
        }
        if (typeof ort === 'undefined') {
          log('ONNX Runtime never loaded — mel will use JS fallback');
          return;
        }
      }
      ort.env.wasm.wasmPaths = ASSET_SERVER + '/assets/common/packages/onnxruntime/';
      ort.env.wasm.numThreads = 1;
      log('ONNX Runtime configured: single-threaded WASM');

      log('Loading stft_mel.onnx...');
      var melModelUrl = ASSET_SERVER + '/assets/common/packages/udh/stft_mel.onnx';
      melSession = await ort.InferenceSession.create(melModelUrl, {
        executionProviders: ['wasm'],
        graphOptimizationLevel: 'all'
      });
      melSessionReady = true;
      log('stft_mel.onnx loaded (mel session ready)');
    } catch (onnxError) {
      log('ONNX mel init failed (RN will use JS fallback): ' + onnxError.message);
    }
  }

  // Initialize face generation components in background (non-blocking)
  async function initializeFaceGen() {
    try {
      // Wait for async scripts to load
      if (typeof CustomModuleName === 'undefined' || typeof tf === 'undefined' || typeof tflite === 'undefined') {
        log('Waiting for face gen scripts to load...');
        for (var i = 0; i < 60; i++) {
          await new Promise(function(r) { setTimeout(r, 500); });
          if (typeof CustomModuleName !== 'undefined' && typeof tf !== 'undefined' && typeof tflite !== 'undefined') break;
        }
        if (typeof CustomModuleName === 'undefined' || typeof tf === 'undefined' || typeof tflite === 'undefined') {
          log('Face gen scripts never loaded — native ML will handle this');
          return;
        }
      }

      // Initialize processFrame WASM module
      log('Initializing processFrame WASM module...');
      processFrameModule = await CustomModuleName({
        locateFile: function(path) {
          return ASSET_SERVER + '/assets/common/wasm/processFrame/' + path;
        }
      });
      log('processFrame WASM module loaded');

      // Fetch processFrame WASM script text for embedding in frame workers
      try {
        var wasmScriptResp = await fetch(ASSET_SERVER + '/assets/common/wasm/processFrame/processFrameDynamicCustom.js');
        wasmScriptText = await wasmScriptResp.text();
        log('WASM script text fetched: ' + wasmScriptText.length + ' chars');
      } catch (e) {
        log('Warning: Could not fetch WASM script text for workers: ' + e.message);
      }

      // Initialize TensorFlow.js
      log('Initializing TensorFlow.js...');
      await tf.ready();

      // Set TFLite WASM path
      tflite.setWasmPath(ASSET_SERVER + '/assets/common/packages/tflite/tfjs-tflite-0.9/');
      log('TFLite WASM path set');

      // Load facegen TFLite model
      var facegenPath = AVATAR_BASE_PATH + '/face/facegen_v2_ultra_mini.tflite';
      log('Loading TFLite facegen model: ' + facegenPath);

      var modelResponse = await fetch(ASSET_SERVER + facegenPath);
      var modelBuffer = await modelResponse.arrayBuffer();
      tfliteModelBuffer = modelBuffer.slice(0);
      tfliteModel = await tflite.loadTFLiteModel(modelBuffer, {
        enableProfiling: false
      });
      log('TFLite facegen model loaded');

      // Initialize display canvas for rendering
      displayCanvas = document.getElementById('displayCanvas');

      // Initialize video and canvas
      videoElement = document.getElementById('sourceVideo');
      frameCanvas = document.getElementById('frameCanvas');
      frameCtx = frameCanvas.getContext('2d', { willReadFrequently: true });

      // Load video
      var videoPath = AVATAR_BASE_PATH + '/face/full_body_video_10fps.mp4';
      log('Loading video: ' + videoPath);
      try {
        await loadVideo(ASSET_SERVER + videoPath);
        log('Video loaded: ' + frameWidth + 'x' + frameHeight);
        log('Loading landmarks...');
        await loadLandmarks();
        log('Landmarks loaded: ' + landmarks.size + ' frames');
      } catch (videoError) {
        log('Video/landmarks not available: ' + videoError.message);
      }

      // Allocate WASM memory
      var resultSize = frameWidth * frameHeight * 3;
      resultPtr = processFrameModule._malloc(resultSize);
      imgBatchPtr = processFrameModule._malloc(6 * 160 * 160 * 4);
      if (!resultPtr || !imgBatchPtr) {
        throw new Error('Failed to allocate WASM memory');
      }

      // Preload ALL video frames
      log('Preloading all ' + frameCount + ' video frames...');
      for (var batch = 0; batch < frameCount; batch += 10) {
        await loadFrameBatch(batch);
      }
      log('All ' + frameCache.size + ' video frames preloaded');

      modelsReady = true;
      facegenAvailable = true;
      window.ReactNativeWebView.postMessage(JSON.stringify({ type: 'ready' }));

      // Initialize display canvas, idle video, and AudioContext
      displayCanvas.width = 1024;
      displayCanvas.height = 1024;
      displayCtx = displayCanvas.getContext('2d');
      log('Display canvas initialized (1024x1024)');

      var idleVideoUrl = ASSET_SERVER + AVATAR_BASE_PATH + '/face/full_body_video_10fps.mp4';
      idleVideoElement = document.getElementById('idleVideo');
      idleVideoElement.src = idleVideoUrl;
      idleVideoElement.play().catch(function(e) { log('Idle video autoplay blocked: ' + e.message); });
      log('Idle video started: ' + idleVideoUrl);

      // Create frame workers for parallel generation (non-blocking)
      if (wasmScriptText && tfliteModelBuffer && frameWidth > 0) {
        try {
          await createFrameWorkers();
        } catch (e) {
          log('Frame workers failed, will use sequential fallback: ' + e.message);
        }
      } else {
        log('Skipping frame workers (missing prerequisites), using sequential fallback');
      }

    } catch (facegenError) {
      log('Face generation init failed (native ML will handle this): ' + facegenError.message);
    }
  }

  // Initialize everything — TTS FIRST, then heavy stuff in background
  async function initialize() {
    try {
      log('Starting initialization with avatar path: ' + AVATAR_BASE_PATH);

      // AudioContext (needed for TTS playback in WebView)
      try {
        audioContext = new (window.AudioContext || window.webkitAudioContext)();
        log('AudioContext created, state: ' + audioContext.state);
      } catch (e) {
        log('Warning: Could not create AudioContext: ' + e.message);
      }

      // TTS disabled — native ONNX TTS handles synthesis now
      // initializeTTS();

      // ONNX mel session in background (non-blocking, doesn't block TTS)
      initializeMelSession();

      // Face generation in background (non-blocking, native ML handles this anyway)
      initializeFaceGen();

    } catch (e) {
      log('Initialization error: ' + e.message);
      sendError('Failed to initialize: ' + e.message);
    }
  }

  // Convert base64 to Blob URL
  function base64ToBlobUrl(base64, mimeType) {
    const binaryString = atob(base64);
    const bytes = new Uint8Array(binaryString.length);
    for (let i = 0; i < binaryString.length; i++) {
      bytes[i] = binaryString.charCodeAt(i);
    }
    const blob = new Blob([bytes], { type: mimeType });
    return URL.createObjectURL(blob);
  }

  // Initialize TTS in Web Worker for better performance
  async function initializeTTS() {
    if (ttsWorker || ttsReady) return;

    try {
      log('Initializing TTS Worker...');

      let wasmScriptContent;
      let wasmBlobUrl = null;
      let dataBlobUrl = null;

      // Check if we have local TTS data from cache
      if (localTTSData && localTTSData.jsContent) {
        log('Using locally cached TTS files');
        wasmScriptContent = localTTSData.jsContent;

        // Create blob URLs for wasm and data files
        if (localTTSData.wasmBase64) {
          log('Creating WASM blob URL...');
          wasmBlobUrl = base64ToBlobUrl(localTTSData.wasmBase64, 'application/wasm');
        }
        // Note: dataBase64 may be null for large files (190MB+) that cause OOM
        // In that case, the WebView will fetch from server and use HTTP cache
        if (localTTSData.dataBase64) {
          log('Creating DATA blob URL (this may take a moment)...');
          dataBlobUrl = base64ToBlobUrl(localTTSData.dataBase64, 'application/octet-stream');
        } else {
          log('DATA file will use HTTP cache (too large for memory)');
        }
        log('Local TTS setup complete: WASM=' + (wasmBlobUrl ? 'local' : 'server') + ', DATA=' + (dataBlobUrl ? 'local' : 'http-cache'));
      } else {
        // Fall back to fetching from server
        log('No local cache, fetching from server...');

        // Determine voice model path based on gender
        const voiceModelPath = '${gender}' === 'male'
          ? '/assets/common/avatars/male-default/voice/'
          : '/assets/common/avatars/female-default/voice/';

        const modelDir = ASSET_SERVER + voiceModelPath;
        const cacheBust = '?v=' + Date.now();
        const scriptPath = modelDir + 'mb_istft_vits_example.js' + cacheBust;

        log('Fetching TTS WASM script (cache-busted): ' + scriptPath);

        // Fetch the WASM script content with cache-busting
        const response = await fetch(scriptPath);
        if (!response.ok) {
          throw new Error('Failed to fetch WASM script: HTTP ' + response.status);
        }
        wasmScriptContent = await response.text();
      }

      log('TTS script ready: ' + wasmScriptContent.length + ' chars');

      // Determine model directory - use server if no blob URLs
      const voiceModelPath = '${gender}' === 'male'
        ? '/assets/common/avatars/male-default/voice/'
        : '/assets/common/avatars/female-default/voice/';
      const modelDir = ASSET_SERVER + voiceModelPath;

      // Create Worker code that includes the WASM script inline
      // Use string concatenation to avoid nested template string issues
      // Note: WASM script declares "var Module", so we set up Module properties BEFORE including it
      const workerCode = [
        '// TTS Worker - WASM runs in separate thread',
        'var initialized = false;',
        'const MODEL_DIR = "' + modelDir + '";',
        'const CACHE_BUST = "?v=' + Date.now() + '";',
        wasmBlobUrl ? 'const WASM_BLOB_URL = "' + wasmBlobUrl + '";' : 'const WASM_BLOB_URL = null;',
        dataBlobUrl ? 'const DATA_BLOB_URL = "' + dataBlobUrl + '";' : 'const DATA_BLOB_URL = null;',
        '',
        '// Set up Module BEFORE WASM script (WASM script checks if Module exists)',
        'var Module = {',
        '  setStatus: function(text) {',
        '    self.postMessage({ type: "status", text: text });',
        '  },',
        '  locateFile: function(path) {',
        '    // Use local blob URLs if available, otherwise fetch from server',
        '    if (path.endsWith(".wasm") && WASM_BLOB_URL) {',
        '      console.log("[TTS Worker] Using local WASM blob");',
        '      return WASM_BLOB_URL;',
        '    }',
        '    if (path.endsWith(".data")) {',
        '      if (DATA_BLOB_URL) {',
        '        console.log("[TTS Worker] Using local DATA blob");',
        '        return DATA_BLOB_URL;',
        '      }',
        '      // Force fresh download with cache-busting to avoid corrupt HTTP cache',
        '      console.log("[TTS Worker] DATA file: fresh download from server (cache-busted)");',
        '      return MODEL_DIR + path + CACHE_BUST;',
        '    }',
        '    console.log("[TTS Worker] Loading from server:", path);',
        '    return MODEL_DIR + path + CACHE_BUST;',
        '  },',
        '  onRuntimeInitialized: function() {',
        '    console.log("[TTS Worker] WASM runtime initialized");',
        '    initialized = true;',
        '    self.postMessage({ type: "initialized" });',
        '  },',
        '  onAbort: function(what) {',
        '    console.error("[TTS Worker] WASM aborted:", what);',
        '    self.postMessage({ type: "error", error: "WASM aborted: " + what });',
        '  },',
        '  print: function(text) { console.log("[TTS]", text); },',
        '  printErr: function(text) { console.error("[TTS]", text); }',
        '};',
        '',
        '// Embedded WASM script (will use existing Module object)',
        wasmScriptContent,
        '',
        '// Message handler',
        'self.onmessage = function(e) {',
        '  console.log("[TTS Worker] Received message:", e.data.type);',
        '  const { type, data } = e.data;',
        '  if (type === "synthesize") {',
        '    console.log("[TTS Worker] Processing synthesize request, initialized=" + initialized);',
        '    if (!initialized) {',
        '      console.error("[TTS Worker] Not initialized yet!");',
        '      self.postMessage({ type: "error", error: "TTS not initialized" });',
        '      return;',
        '    }',
        '    try {',
        '      synthesizeAudio(data);',
        '    } catch (err) {',
        '      console.error("[TTS Worker] synthesizeAudio threw:", err);',
        '      self.postMessage({ type: "error", error: err.message });',
        '    }',
        '  }',
        '};',
        '',
        'function synthesizeAudio(data) {',
        '  const { text, tempo } = data;',
        '  console.log("[TTS Worker] Synthesizing:", text.substring(0, 30));',
        '  try {',
        '    const audioSizePtr = Module._malloc(4);',
        '    const generateAudio = Module.cwrap("generateAudio", null, ["string", "number", "number"]);',
        '    const getAudioData = Module.cwrap("getAudioData", "number", ["number"]);',
        '    generateAudio(text, audioSizePtr, tempo || 1.0);',
        '    const audioPtr = getAudioData(audioSizePtr);',
        '    const audioSize = Module.getValue(audioSizePtr, "i32");',
        '    if (audioSize <= 0) {',
        '      throw new Error("Failed to generate audio (size: " + audioSize + ")");',
        '    }',
        '    const audioData = new Float32Array(Module.HEAPF32.buffer, audioPtr, audioSize);',
        '    const audioDataCopy = new Float32Array(audioData);',
        '    Module._free(audioSizePtr);',
        '    console.log("[TTS Worker] Audio generated:", audioDataCopy.length, "samples");',
        '    self.postMessage({',
        '      type: "synthesized",',
        '      audioData: audioDataCopy.buffer',
        '    }, [audioDataCopy.buffer]);',
        '  } catch (error) {',
        '    console.error("[TTS Worker] Synthesis error:", error);',
        '    self.postMessage({ type: "error", error: error.message });',
        '  }',
        '}'
      ].join('\\n');

      // Create Worker from Blob
      const blob = new Blob([workerCode], { type: 'application/javascript' });
      const workerUrl = URL.createObjectURL(blob);
      ttsWorker = new Worker(workerUrl);

      ttsWorker.onmessage = async function(e) {
        log('TTS Worker message received: ' + e.data.type);
        const { type, audioData, error, text } = e.data;

        if (type === 'initialized') {
          log('TTS Worker ready');
          ttsReady = true;
          window.ReactNativeWebView.postMessage(JSON.stringify({ type: 'ttsReady' }));
        } else if (type === 'synthesized') {
          // Clear timeout - synthesis succeeded
          clearSynthesisTimeout();
          var ttsTs = window._ttsSentenceTs || Date.now();
          log('[TIMING] VITS synthesis complete +' + (Date.now() - ttsTs) + 'ms, samples: ' + (audioData.byteLength / 4));
          window._pipelineStartTime = Date.now();
          try {
            // Convert Float32Array to WAV base64
            const float32Data = new Float32Array(audioData);
            const wavBase64 = float32ToWavBase64(float32Data, 22050);
            log('[TIMING] WAV base64 encoded +' + (Date.now() - ttsTs) + 'ms');

            if (!facegenAvailable) {
              // Face gen not available — send audio (+ mel if available) to React Native
              if (melSessionReady && melSession) {
                // Compute mel spectrogram via ONNX (async, non-blocking for RN)
                log('[TIMING] ONNX mel start +' + (Date.now() - ttsTs) + 'ms (' + float32Data.length + ' samples)');
                try {
                  var melStartMs = Date.now();
                  var melResult = await computeMelSpectrogram(float32Data);
                  var melElapsed = Date.now() - melStartMs;
                  log('[TIMING] ONNX mel done +' + (Date.now() - ttsTs) + 'ms (' + melResult.timeSteps + ' timeSteps in ' + melElapsed + 'ms)');

                  // Encode mel Float32Array as base64 for transfer
                  var melBytes = new Uint8Array(melResult.data.buffer);
                  var melBinary = '';
                  for (var mi = 0; mi < melBytes.length; mi++) {
                    melBinary += String.fromCharCode(melBytes[mi]);
                  }
                  var melBase64 = btoa(melBinary);
                  log('Mel base64 size: ' + melBase64.length + ' chars');

                  log('[TIMING] Sending audio+mel to RN +' + (Date.now() - ttsTs) + 'ms');
                  window.ReactNativeWebView.postMessage(JSON.stringify({
                    type: 'ttsAudioWithMel',
                    wavBase64: wavBase64,
                    melBase64: melBase64,
                    melTimeSteps: melResult.timeSteps,
                    melChannels: melResult.channels,
                    sampleCount: float32Data.length,
                    tsSentence: ttsTs
                  }));
                  return;
                } catch (melErr) {
                  log('ONNX mel failed, sending audio only: ' + melErr.message);
                }
              }

              // Fallback: send audio without mel (RN will use JS mel)
              log('[TIMING] Sending audio (no mel) to RN +' + (Date.now() - ttsTs) + 'ms (' + float32Data.length + ' samples)');
              window.ReactNativeWebView.postMessage(JSON.stringify({
                type: 'ttsAudio',
                wavBase64: wavBase64,
                sampleCount: float32Data.length,
                tsSentence: ttsTs
              }));
              return;
            }

            // Process the audio through WebView lip sync pipeline
            processAudio(wavBase64);
          } catch (convErr) {
            log('Error converting audio: ' + convErr.message);
            window.ReactNativeWebView.postMessage(JSON.stringify({ type: 'ttsError', message: convErr.message }));
          }
        } else if (type === 'error') {
          // Clear timeout - synthesis failed but Worker responded
          clearSynthesisTimeout();
          log('TTS Worker error: ' + error);
          window.ReactNativeWebView.postMessage(JSON.stringify({ type: 'ttsError', message: error }));
        } else if (type === 'status') {
          log('TTS Status: ' + text);
        }
      };

      ttsWorker.onerror = function(e) {
        log('TTS Worker fatal error: ' + e.message);
        window.ReactNativeWebView.postMessage(JSON.stringify({ type: 'ttsError', message: e.message }));
      };

      log('TTS Worker created, waiting for initialization...');

    } catch (e) {
      log('TTS initialization error: ' + e.message);
      window.ReactNativeWebView.postMessage(JSON.stringify({ type: 'ttsError', message: e.message }));
    }
  }

  // Convert Float32Array to WAV base64
  function float32ToWavBase64(samples, sampleRate) {
    const buffer = new ArrayBuffer(44 + samples.length * 2);
    const view = new DataView(buffer);

    // WAV header
    writeString(view, 0, 'RIFF');
    view.setUint32(4, 36 + samples.length * 2, true);
    writeString(view, 8, 'WAVE');
    writeString(view, 12, 'fmt ');
    view.setUint32(16, 16, true);
    view.setUint16(20, 1, true);
    view.setUint16(22, 1, true);
    view.setUint32(24, sampleRate, true);
    view.setUint32(28, sampleRate * 2, true);
    view.setUint16(32, 2, true);
    view.setUint16(34, 16, true);
    writeString(view, 36, 'data');
    view.setUint32(40, samples.length * 2, true);

    // Audio data
    let offset = 44;
    for (let i = 0; i < samples.length; i++) {
      const s = Math.max(-1, Math.min(1, samples[i]));
      view.setInt16(offset, s < 0 ? s * 0x8000 : s * 0x7FFF, true);
      offset += 2;
    }

    // Convert to base64
    let binary = '';
    const bytes = new Uint8Array(buffer);
    for (let i = 0; i < bytes.byteLength; i++) {
      binary += String.fromCharCode(bytes[i]);
    }
    return btoa(binary);
  }

  function writeString(view, offset, string) {
    for (let i = 0; i < string.length; i++) {
      view.setUint8(offset + i, string.charCodeAt(i));
    }
  }

  // Load video element
  async function loadVideo(videoUrl) {
    return new Promise((resolve, reject) => {
      videoElement.onloadedmetadata = async () => {
        frameCanvas.width = videoElement.videoWidth;
        frameCanvas.height = videoElement.videoHeight;
        frameWidth = videoElement.videoWidth;
        frameHeight = videoElement.videoHeight;

        try {
          await videoElement.play();
          videoElement.pause();
          resolve();
        } catch (e) {
          // Autoplay might be blocked, continue anyway
          log('Video autoplay blocked, continuing...');
          resolve();
        }
      };
      videoElement.onerror = (e) => reject(new Error('Failed to load video'));
      videoElement.src = videoUrl;
    });
  }

  // Load all landmarks
  async function loadLandmarks() {
    const landmarksDir = AVATAR_BASE_PATH + '/face/landmarks';

    for (let i = 0; i < 100; i++) {
      const url = ASSET_SERVER + landmarksDir + '/' + i + '.lms';
      try {
        const response = await fetch(url);
        if (!response.ok) break;

        const text = await response.text();
        if (text.includes('<!DOCTYPE') || text.includes('<html')) break;

        const points = parseLandmarks(text);
        landmarks.set(i, points);
      } catch (e) {
        break;
      }
    }

    frameCount = landmarks.size;
    if (frameCount === 0) {
      throw new Error('No landmarks loaded');
    }
  }

  // Parse landmark text file
  function parseLandmarks(text) {
    const points = [];
    const lines = text.trim().split('\\n');
    for (const line of lines) {
      const [xs, ys] = line.trim().split(/\\s+/);
      points.push({ x: Math.round(parseFloat(xs)), y: Math.round(parseFloat(ys)) });
    }
    return points;
  }

  // Load a batch of frames
  async function loadFrameBatch(startIndex) {
    const batchSize = 10;
    const endIndex = Math.min(startIndex + batchSize, frameCount);

    for (let i = startIndex; i < endIndex; i++) {
      if (frameCache.has(i)) continue;

      const frameTime = i / FPS;
      videoElement.currentTime = frameTime;

      await new Promise((resolve) => {
        const seekHandler = () => {
          videoElement.onseeked = null;
          try {
            frameCtx.drawImage(videoElement, 0, 0, frameCanvas.width, frameCanvas.height);
            const imageData = frameCtx.getImageData(0, 0, frameCanvas.width, frameCanvas.height);
            frameCache.set(i, imageData);
          } catch (e) {
            log('Error loading frame ' + i + ': ' + e.message);
          }
          resolve();
        };
        videoElement.onseeked = seekHandler;
      });
    }
  }

  // Get next frame index (ping-pong pattern)
  function getNextFrameIndex() {
    const imageIndex = currentFrameIndex;

    if (!isReversing) {
      currentFrameIndex++;
      if (currentFrameIndex >= frameCount - 1) {
        isReversing = true;
      }
    } else {
      currentFrameIndex--;
      if (currentFrameIndex <= 0) {
        isReversing = false;
      }
    }

    return imageIndex;
  }

  // Pre-compute ping-pong frame sequence for a given number of frames
  function computeFrameSequence(numFrames) {
    const sequence = [];
    let idx = 0;
    let reversing = false;

    for (let i = 0; i < numFrames; i++) {
      sequence.push(idx);

      if (!reversing) {
        idx++;
        if (idx >= frameCount - 1) {
          reversing = true;
        }
      } else {
        idx--;
        if (idx <= 0) {
          reversing = false;
        }
      }
    }

    return sequence;
  }

  // Reset frame index
  function resetFrameIndex() {
    currentFrameIndex = 0;
    isReversing = false;
  }

  // Convert audio to mel-spectrogram with timeout
  async function computeMelSpectrogram(audioSamples) {
    const sampleRate = 22050;
    var MIN_SAMPLES = 4096; // Minimum for ONNX STFT (n_fft=1024, need several frames)

    // Zero-pad short audio to prevent ONNX reshape error
    if (audioSamples.length < MIN_SAMPLES) {
      log('Audio too short (' + audioSamples.length + ' samples), zero-padding to ' + MIN_SAMPLES);
      var padded = new Float32Array(MIN_SAMPLES);
      padded.set(audioSamples);
      audioSamples = padded;
    }

    const durationSec = (audioSamples.length / sampleRate).toFixed(2);
    log('Mel input: ' + audioSamples.length + ' samples (' + durationSec + 's at ' + sampleRate + 'Hz)');

    const inputTensor = new ort.Tensor('float32', audioSamples, [1, audioSamples.length]);

    // Run with timeout to detect hangs
    const timeoutMs = 30000;
    let timeoutId;
    const timeoutPromise = new Promise((_, reject) => {
      timeoutId = setTimeout(() => {
        reject(new Error('Mel-spectrogram computation timed out after ' + (timeoutMs / 1000) + 's'));
      }, timeoutMs);
    });

    try {
      log('Running ONNX mel session...');
      const startMs = Date.now();
      const results = await Promise.race([
        melSession.run({ 'input': inputTensor }),
        timeoutPromise
      ]);
      clearTimeout(timeoutId);
      const elapsedMs = Date.now() - startMs;
      log('ONNX mel completed in ' + elapsedMs + 'ms');

      const melData = results['output'].data;
      const melShape = results['output'].dims;

      return {
        data: melData,
        channels: melShape[1],
        timeSteps: melShape[2]
      };
    } catch (e) {
      clearTimeout(timeoutId);
      throw e;
    }
  }

  // Extract mel chunk for a frame
  function getMelChunk(melSpec, frameIndex) {
    const startIdx = Math.floor(frameIndex * MEL_IDX_MULTIPLIER);
    const chunk = new Float32Array(MEL_CHANNELS * MEL_STEP_SIZE);

    for (let ch = 0; ch < MEL_CHANNELS; ch++) {
      for (let i = 0; i < MEL_STEP_SIZE; i++) {
        const melIdx = startIdx + i;
        if (melIdx < melSpec.timeSteps) {
          chunk[ch * MEL_STEP_SIZE + i] = melSpec.data[ch * melSpec.timeSteps + melIdx];
        }
      }
    }

    return chunk;
  }

  // Process a single frame through the full pipeline (legacy sequential version)
  async function processFrame(melChunk) {
    const imageIndex = getNextFrameIndex();
    return processFrameWithIndex(imageIndex, melChunk);
  }

  // Process a single frame with explicit index (for parallel processing)
  // This version is fully self-contained - no shared state
  async function processFrameWithIndex(imageIndex, melChunk) {
    // Ensure frame is loaded
    if (!frameCache.has(imageIndex)) {
      await loadFrameBatch(Math.floor(imageIndex / 10) * 10);
    }

    const frame = frameCache.get(imageIndex);
    const frameLandmarks = landmarks.get(imageIndex);

    if (!frame || !frameLandmarks) {
      log('Missing frame or landmarks for index ' + imageIndex);
      return null;
    }

    // Allocate all memory locally (no shared pointers)
    const outputPtr = processFrameModule._malloc(3 * 160 * 160 * 4);
    const localImgBatchPtr = processFrameModule._malloc(6 * 160 * 160 * 4);
    const localResultPtr = processFrameModule._malloc(frameWidth * frameHeight * 3);
    let localFramePtr = null;
    let localLandmarksPtr = null;

    try {
      // Allocate memory for frame data
      const frameSize = frame.width * frame.height * 4;
      localFramePtr = processFrameModule._malloc(frameSize);

      // Allocate memory for landmarks
      const landmarksSize = frameLandmarks.length * 2 * 4;
      localLandmarksPtr = processFrameModule._malloc(landmarksSize);

      // Copy frame data to WASM memory
      const frameHeap = new Uint8Array(processFrameModule.HEAPU8.buffer, localFramePtr, frameSize);
      frameHeap.set(new Uint8Array(frame.data.buffer));

      // Copy landmarks to WASM memory
      const landmarksHeap = new Int32Array(processFrameModule.HEAP32.buffer, localLandmarksPtr, frameLandmarks.length * 2);
      frameLandmarks.forEach((point, i) => {
        landmarksHeap[i * 2] = point.x;
        landmarksHeap[i * 2 + 1] = point.y;
      });

      // Set frame and landmarks in WASM
      const setDataResult = processFrameModule.ccall(
        'setCurrentFrameAndLandmarks',
        'number',
        ['number', 'number', 'number', 'number', 'number'],
        [localFramePtr, frame.width, frame.height, localLandmarksPtr, frameLandmarks.length]
      );

      if (setDataResult !== 0) {
        throw new Error('Failed to set frame and landmarks');
      }

      // Preprocess
      const preprocessResult = processFrameModule.ccall(
        'preprocessFrame',
        'number',
        ['number'],
        [localImgBatchPtr]
      );

      if (preprocessResult !== 0) {
        throw new Error('Preprocessing failed');
      }

      // Get preprocessed data (copy to avoid issues with concurrent access)
      const imgBatchData = new Float32Array(6 * 160 * 160);
      imgBatchData.set(new Float32Array(processFrameModule.HEAPF32.buffer, localImgBatchPtr, 6 * 160 * 160));

      // TFLite inference
      const imageTensor = tf.tensor(imgBatchData, [1, 6, 160, 160]);
      const melTensor = tf.tensor(melChunk, [1, MEL_CHANNELS, MEL_STEP_SIZE, 1]);

      const output = tfliteModel.predict({
        'serving_default_input:0': imageTensor,
        'serving_default_audio:0': melTensor
      });

      // Get output data
      const outputData = await output.data();

      // Cleanup tensors
      output.dispose();
      imageTensor.dispose();
      melTensor.dispose();

      // Copy output to WASM memory
      const outputHeap = new Float32Array(processFrameModule.HEAPF32.buffer, outputPtr, 3 * 160 * 160);
      outputHeap.set(outputData);

      // Postprocess
      const postprocessResult = processFrameModule.ccall(
        'postprocessFrame',
        'number',
        ['number', 'number'],
        [outputPtr, localResultPtr]
      );

      if (postprocessResult !== 0) {
        throw new Error('Postprocessing failed');
      }

      // Get result as RGB data (copy to avoid concurrent access issues)
      const resultData = new Uint8ClampedArray(frameWidth * frameHeight * 3);
      resultData.set(new Uint8ClampedArray(
        processFrameModule.HEAPU8.buffer,
        localResultPtr,
        frameWidth * frameHeight * 3
      ));

      // Convert BGR to RGBA for canvas (WASM outputs BGR format)
      // Use a temporary canvas to avoid conflicts
      const tempCanvas = document.createElement('canvas');
      tempCanvas.width = frameWidth;
      tempCanvas.height = frameHeight;
      const tempCtx = tempCanvas.getContext('2d');
      const imageData = tempCtx.createImageData(frameWidth, frameHeight);

      for (let i = 0; i < frameWidth * frameHeight; i++) {
        // BGR -> RGB swap
        imageData.data[i * 4] = resultData[i * 3 + 2];     // R from B position
        imageData.data[i * 4 + 1] = resultData[i * 3 + 1]; // G stays
        imageData.data[i * 4 + 2] = resultData[i * 3];     // B from R position
        imageData.data[i * 4 + 3] = 255;
      }

      tempCtx.putImageData(imageData, 0, 0);

      // Return as base64
      return tempCanvas.toDataURL('image/jpeg', 0.85);

    } catch (e) {
      log('Error processing frame ' + imageIndex + ': ' + e.message);
      return null;
    } finally {
      // Free all locally allocated memory
      if (outputPtr) processFrameModule._free(outputPtr);
      if (localImgBatchPtr) processFrameModule._free(localImgBatchPtr);
      if (localResultPtr) processFrameModule._free(localResultPtr);
      if (localFramePtr) processFrameModule._free(localFramePtr);
      if (localLandmarksPtr) processFrameModule._free(localLandmarksPtr);
    }
  }

  // ============================================================
  // Frame Worker Pool - parallel frame generation using Web Workers
  // ============================================================

  // Build the JavaScript code string for a frame worker
  function buildFrameWorkerCode(workerId) {
    const wasmBasePath = ASSET_SERVER + '/assets/common/wasm/processFrame/';
    const code = [
      '// Frame Worker ' + workerId + ' - parallel frame generation',
      'const WORKER_ID = ' + workerId + ';',
      'const WASM_BASE_PATH = "' + wasmBasePath + '";',
      'let processFrameModule = null;',
      'let tfliteModel = null;',
      'let fWidth = 0;',
      'let fHeight = 0;',
      '',
      'function wlog(msg) {',
      '  self.postMessage({ type: "log", message: "[Worker " + WORKER_ID + "] " + msg });',
      '}',
      '',
      '// Embedded processFrame WASM script (uses CustomModuleName factory)',
      '// The script checks if Module exists - we do NOT pre-define it here',
      '// because CustomModuleName() is a factory that creates its own Module.',
      '// We pass locateFile via the factory options instead.',
      wasmScriptText,
      '',
      'self.onmessage = async function(e) {',
      '  const msg = e.data;',
      '  if (msg.type === "init") {',
      '    await initWorker(msg);',
      '  } else if (msg.type === "processFrame") {',
      '    await handleProcessFrame(msg);',
      '  }',
      '};',
      '',
      'async function initWorker(msg) {',
      '  try {',
      '    wlog("Initializing...");',
      '    fWidth = msg.frameWidth;',
      '    fHeight = msg.frameHeight;',
      '',
      '    // Step 1: Load processFrame WASM module',
      '    wlog("Step 1: Loading processFrame WASM...");',
      '    try {',
      '      processFrameModule = await CustomModuleName({',
      '        locateFile: function(path) {',
      '          wlog("locateFile: " + path);',
      '          return WASM_BASE_PATH + path;',
      '        }',
      '      });',
      '      wlog("Step 1 OK: processFrame WASM loaded");',
      '    } catch (e1) {',
      '      wlog("Step 1 FAILED: " + e1.message + " | " + e1.stack);',
      '      throw e1;',
      '    }',
      '',
      '    // Step 2: Load TF.js',
      '    wlog("Step 2: Loading TF.js via importScripts...");',
      '    try {',
      '      importScripts("https://cdn.jsdelivr.net/npm/@tensorflow/tfjs@4.10.0/dist/tf.min.js");',
      '      wlog("Step 2 OK: TF.js loaded");',
      '    } catch (e2) {',
      '      wlog("Step 2 FAILED: " + e2.message + " | " + e2.stack);',
      '      throw e2;',
      '    }',
      '',
      '    // Step 3: Load TFLite',
      '    wlog("Step 3: Loading TFLite via importScripts...");',
      '    try {',
      '      importScripts("https://cdn.jsdelivr.net/npm/@tensorflow/tfjs-tflite@0.0.1-alpha.10/dist/tf-tflite.min.js");',
      '      wlog("Step 3 OK: TFLite loaded");',
      '    } catch (e3) {',
      '      wlog("Step 3 FAILED: " + e3.message + " | " + e3.stack);',
      '      throw e3;',
      '    }',
      '',
      '    // Step 4: Initialize TF',
      '    wlog("Step 4: tf.ready()...");',
      '    await tf.ready();',
      '    wlog("Step 4 OK: TF ready");',
      '',
      '    // Step 5: Set TFLite WASM path and load model',
      '    tflite.setWasmPath(msg.tfliteWasmPath);',
      '    wlog("Step 5: Loading TFLite model (" + msg.modelBuffer.byteLength + " bytes)...");',
      '    try {',
      '      tfliteModel = await tflite.loadTFLiteModel(msg.modelBuffer, {',
      '        enableProfiling: false',
      '      });',
      '      wlog("Step 5 OK: TFLite model loaded");',
      '    } catch (e5) {',
      '      wlog("Step 5 FAILED: " + e5.message + " | " + e5.stack);',
      '      throw e5;',
      '    }',
      '',
      '    self.postMessage({ type: "ready", workerId: WORKER_ID });',
      '  } catch (err) {',
      '    wlog("Init FAILED at: " + err.message);',
      '    self.postMessage({ type: "error", workerId: WORKER_ID, error: err.message });',
      '  }',
      '}',
      '',
      'async function handleProcessFrame(msg) {',
      '  const { taskId, frameData, frameWidth, frameHeight, landmarks, landmarkCount, melChunk } = msg;',
      '  const MEL_CHANNELS = 80;',
      '  const MEL_STEP_SIZE = 16;',
      '',
      '  const mod = processFrameModule;',
      '  const frameSize = frameWidth * frameHeight * 4;',
      '  const framePtr = mod._malloc(frameSize);',
      '  const landmarksPtr = mod._malloc(landmarkCount * 2 * 4);',
      '  const imgBatchPtr = mod._malloc(6 * 160 * 160 * 4);',
      '  const outputPtr = mod._malloc(3 * 160 * 160 * 4);',
      '  const resultPtr = mod._malloc(frameWidth * frameHeight * 3);',
      '',
      '  try {',
      '    // Copy frame data to WASM heap',
      '    new Uint8Array(mod.HEAPU8.buffer, framePtr, frameSize)',
      '      .set(new Uint8Array(frameData));',
      '',
      '    // Copy landmarks to WASM heap',
      '    new Int32Array(mod.HEAP32.buffer, landmarksPtr, landmarkCount * 2)',
      '      .set(new Int32Array(landmarks));',
      '',
      '    // WASM preprocess (safe: each worker has its own WASM instance)',
      '    var setRes = mod.ccall("setCurrentFrameAndLandmarks", "number",',
      '      ["number","number","number","number","number"],',
      '      [framePtr, frameWidth, frameHeight, landmarksPtr, landmarkCount]);',
      '    if (setRes !== 0) throw new Error("setCurrentFrameAndLandmarks failed");',
      '',
      '    var preRes = mod.ccall("preprocessFrame", "number", ["number"], [imgBatchPtr]);',
      '    if (preRes !== 0) throw new Error("preprocessFrame failed");',
      '',
      '    // Copy preprocessed data out of WASM heap',
      '    var imgBatchData = new Float32Array(6 * 160 * 160);',
      '    imgBatchData.set(new Float32Array(mod.HEAPF32.buffer, imgBatchPtr, 6 * 160 * 160));',
      '',
      '    // TFLite inference',
      '    var imageTensor = tf.tensor(imgBatchData, [1, 6, 160, 160]);',
      '    var melTensor = tf.tensor(new Float32Array(melChunk), [1, MEL_CHANNELS, MEL_STEP_SIZE, 1]);',
      '    var output = tfliteModel.predict({',
      '      "serving_default_input:0": imageTensor,',
      '      "serving_default_audio:0": melTensor',
      '    });',
      '    var outputData = await output.data();',
      '    output.dispose(); imageTensor.dispose(); melTensor.dispose();',
      '',
      '    // Copy TFLite output to WASM heap for postprocessing',
      '    new Float32Array(mod.HEAPF32.buffer, outputPtr, 3 * 160 * 160).set(outputData);',
      '',
      '    var postRes = mod.ccall("postprocessFrame", "number",',
      '      ["number", "number"], [outputPtr, resultPtr]);',
      '    if (postRes !== 0) throw new Error("postprocessFrame failed");',
      '',
      '    // Get BGR result and convert to RGBA',
      '    var bgrData = new Uint8ClampedArray(frameWidth * frameHeight * 3);',
      '    bgrData.set(new Uint8ClampedArray(mod.HEAPU8.buffer, resultPtr, frameWidth * frameHeight * 3));',
      '',
      '    var rgbaData = new Uint8ClampedArray(frameWidth * frameHeight * 4);',
      '    for (var i = 0; i < frameWidth * frameHeight; i++) {',
      '      rgbaData[i * 4]     = bgrData[i * 3 + 2]; // R from B',
      '      rgbaData[i * 4 + 1] = bgrData[i * 3 + 1]; // G',
      '      rgbaData[i * 4 + 2] = bgrData[i * 3];     // B from R',
      '      rgbaData[i * 4 + 3] = 255;                 // A',
      '    }',
      '',
      '    self.postMessage({',
      '      type: "frameResult", taskId: taskId,',
      '      rgbaBuffer: rgbaData.buffer, width: frameWidth, height: frameHeight',
      '    }, [rgbaData.buffer]);',
      '',
      '  } catch (err) {',
      '    wlog("Frame " + taskId + " error: " + err.message);',
      '    self.postMessage({ type: "frameError", taskId: taskId, error: err.message });',
      '  } finally {',
      '    mod._free(framePtr);',
      '    mod._free(landmarksPtr);',
      '    mod._free(imgBatchPtr);',
      '    mod._free(outputPtr);',
      '    mod._free(resultPtr);',
      '  }',
      '}',
    ].join('\\n');
    return code;
  }

  // Create and initialize frame worker pool
  async function createFrameWorkers() {
    if (!wasmScriptText || !tfliteModelBuffer) {
      log('Cannot create frame workers: missing WASM script or model buffer');
      return;
    }

    log('Creating ' + NUM_FRAME_WORKERS + ' frame workers...');

    const workerPromises = [];

    for (let w = 0; w < NUM_FRAME_WORKERS; w++) {
      try {
        const code = buildFrameWorkerCode(w);
        const blob = new Blob([code], { type: 'application/javascript' });
        const url = URL.createObjectURL(blob);
        const worker = new Worker(url);
        URL.revokeObjectURL(url);

        frameWorkers.push({ worker: worker, ready: false });

        const workerIndex = frameWorkers.length - 1;
        workerPromises.push(new Promise(function(resolve, reject) {
          const timeout = setTimeout(function() {
            reject(new Error('Worker ' + w + ' init timeout (120s)'));
          }, 120000);

          worker.onmessage = function(e) {
            if (e.data.type === 'ready') {
              clearTimeout(timeout);
              frameWorkers[workerIndex].ready = true;
              log('Frame worker ' + w + ' ready');
              resolve();
            } else if (e.data.type === 'log') {
              log(e.data.message);
            } else if (e.data.type === 'error') {
              clearTimeout(timeout);
              reject(new Error(e.data.error));
            }
          };

          worker.onerror = function(e) {
            clearTimeout(timeout);
            reject(new Error('Worker ' + w + ' error: ' + e.message));
          };
        }));

        // Send init message with cloned model buffer
        const modelCopy = tfliteModelBuffer.slice(0);
        worker.postMessage({
          type: 'init',
          tfliteWasmPath: ASSET_SERVER + '/assets/common/packages/tflite/tfjs-tflite-0.9/',
          modelBuffer: modelCopy,
          frameWidth: frameWidth,
          frameHeight: frameHeight
        }, [modelCopy]);

      } catch (e) {
        log('Failed to create worker ' + w + ': ' + e.message);
      }
    }

    // Wait for all workers, but don't fail if some don't initialize
    const results = await Promise.allSettled(workerPromises);
    const successCount = results.filter(function(r) { return r.status === 'fulfilled'; }).length;
    const failCount = results.filter(function(r) { return r.status === 'rejected'; }).length;

    if (failCount > 0) {
      log('Warning: ' + failCount + ' frame workers failed to initialize');
      results.forEach(function(r, idx) {
        if (r.status === 'rejected') {
          log('Worker ' + idx + ' failed: ' + r.reason?.message);
        }
      });
      // Remove failed workers
      frameWorkers = frameWorkers.filter(function(fw) { return fw.ready; });
    }

    log('Frame worker pool ready: ' + frameWorkers.length + ' workers');
  }

  // Terminate all frame workers
  function terminateFrameWorkers() {
    for (let i = 0; i < frameWorkers.length; i++) {
      try { frameWorkers[i].worker.terminate(); } catch(e) {}
    }
    frameWorkers = [];
    log('Frame workers terminated');
  }

  // Encode RGBA buffer to JPEG base64 using main thread canvas (kept for fallback/debug)
  function encodeOnCanvas(rgbaBuffer, w, h) {
    const canvas = document.createElement('canvas');
    canvas.width = w;
    canvas.height = h;
    const ctx = canvas.getContext('2d');
    const imageData = new ImageData(new Uint8ClampedArray(rgbaBuffer), w, h);
    ctx.putImageData(imageData, 0, 0);
    return canvas.toDataURL('image/jpeg', 0.85);
  }

  // ============ Option A: Direct Rendering & Web Audio ============

  // Draw RGBA ImageData directly on the visible display canvas
  function drawOnDisplayCanvas(imageData) {
    if (!displayCtx) return;
    displayCtx.putImageData(imageData, 0, 0);
  }

  // Draw BGR result buffer on display canvas (converts BGR→RGBA inline)
  function drawBGROnDisplayCanvas(bgrData, w, h) {
    if (!displayCtx) return;
    const imageData = displayCtx.createImageData(w, h);
    for (var i = 0; i < w * h; i++) {
      imageData.data[i * 4] = bgrData[i * 3 + 2];     // R from B
      imageData.data[i * 4 + 1] = bgrData[i * 3 + 1]; // G
      imageData.data[i * 4 + 2] = bgrData[i * 3];     // B from R
      imageData.data[i * 4 + 3] = 255;                 // A
    }
    displayCtx.putImageData(imageData, 0, 0);
  }

  // Draw RGBA buffer (from worker) on display canvas
  function drawRGBAOnDisplayCanvas(rgbaBuffer, w, h) {
    if (!displayCtx) return;
    const imageData = new ImageData(new Uint8ClampedArray(rgbaBuffer), w, h);
    displayCtx.putImageData(imageData, 0, 0);
  }

  // Show display canvas, hide idle video
  function showLipSyncCanvas() {
    if (displayCanvas) displayCanvas.style.display = 'block';
    if (idleVideoElement) idleVideoElement.style.display = 'none';
  }

  // Hide display canvas, show idle video
  function showIdleVideo() {
    if (displayCanvas) displayCanvas.style.display = 'none';
    if (idleVideoElement) {
      idleVideoElement.style.display = 'block';
      idleVideoElement.play().catch(function() {});
    }
  }

  // Play audio via Web Audio API (returns promise that resolves when playback ends)
  function playAudioWebAPI(audioBase64) {
    return new Promise(function(resolve, reject) {
      if (!audioContext) {
        log('No AudioContext available, skipping audio playback');
        resolve();
        return;
      }

      try {
        // Resume AudioContext if suspended (Android autoplay restriction)
        if (audioContext.state === 'suspended') {
          audioContext.resume();
        }

        // Decode base64 WAV to ArrayBuffer
        var binaryString = atob(audioBase64);
        var len = binaryString.length;
        var bytes = new Uint8Array(len);
        for (var i = 0; i < len; i++) {
          bytes[i] = binaryString.charCodeAt(i);
        }

        audioContext.decodeAudioData(bytes.buffer, function(audioBuffer) {
          // Stop any currently playing audio
          if (currentAudioSource) {
            try { currentAudioSource.stop(); } catch(e) {}
            currentAudioSource = null;
          }

          var source = audioContext.createBufferSource();
          source.buffer = audioBuffer;
          source.connect(audioContext.destination);

          source.onended = function() {
            currentAudioSource = null;
            resolve();
          };

          currentAudioSource = source;
          source.start(0);
          log('Web Audio playback started, duration: ' + audioBuffer.duration.toFixed(2) + 's');
        }, function(err) {
          log('Audio decode error: ' + err);
          reject(err);
        });
      } catch (e) {
        log('Web Audio error: ' + e.message);
        reject(e);
      }
    });
  }

  // Stop current Web Audio playback
  function stopWebAudio() {
    if (currentAudioSource) {
      try { currentAudioSource.stop(); } catch(e) {}
      currentAudioSource = null;
    }
  }

  // Process audio and generate lip-synced frames
  // Option A: renders frames directly on display canvas + plays audio via Web Audio
  async function processAudio(audioBase64) {
    log('processAudio called, modelsReady=' + modelsReady + ', isProcessing=' + isProcessing);

    if (!modelsReady) {
      log('Models not ready, aborting');
      sendError('Models not ready');
      return;
    }

    if (isProcessing) {
      log('Previous processing still active, stopping it first');
      isProcessing = false;
      stopWebAudio();
      showIdleVideo();
      await new Promise(r => setTimeout(r, 100));
    }

    isProcessing = true;
    resetFrameIndex();
    if (!window._pipelineStartTime) window._pipelineStartTime = Date.now();
    const T0 = window._pipelineStartTime;
    function tlog(msg) { log('[TIMER T+' + (Date.now() - T0) + 'ms] ' + msg); }

    tlog('processAudio started');
    window.ReactNativeWebView.postMessage(JSON.stringify({ type: 'speakStart' }));

    try {
      // Decode audio
      tlog('Decoding audio...');
      const audioData = base64ToFloat32Array(audioBase64);
      tlog('Audio decoded: ' + audioData.length + ' samples');

      // Compute mel-spectrogram
      tlog('Computing mel-spectrogram...');
      const melSpec = await computeMelSpectrogram(audioData);
      tlog('Mel computed: ' + melSpec.timeSteps + ' time steps');

      // Calculate total frames
      const totalFrames = Math.floor(melSpec.timeSteps / MEL_IDX_MULTIPLIER);
      tlog('Will generate ' + totalFrames + ' frames');

      // Check if we have video/landmark data for frame generation
      const canGenerateFrames = frameCount > 0 && landmarks.size > 0 && frameCache.size > 0;

      // Audio-only mode: play audio via Web Audio, no frames
      if (!canGenerateFrames) {
        tlog('No video frames or landmarks available - audio-only mode');
        playAudioWebAPI(audioBase64).then(function() {
          window.ReactNativeWebView.postMessage(JSON.stringify({ type: 'speakEnd' }));
        }).catch(function(e) {
          log('Audio-only playback error: ' + e.message);
          window.ReactNativeWebView.postMessage(JSON.stringify({ type: 'speakEnd' }));
        });
        return;
      }

      // Pre-compute frame sequence (ping-pong pattern)
      const frameSequence = computeFrameSequence(totalFrames);

      // Preload all required video frames
      const uniqueFrames = [...new Set(frameSequence)];
      tlog('Preloading ' + uniqueFrames.length + ' unique video frames...');
      for (const idx of uniqueFrames) {
        if (!frameCache.has(idx)) {
          await loadFrameBatch(Math.floor(idx / 10) * 10);
        }
      }
      tlog('Video frames preloaded');

      // Pre-compute all mel chunks
      const melChunks = [];
      for (let i = 0; i < totalFrames; i++) {
        melChunks.push(getMelChunk(melSpec, i));
      }
      tlog('Mel chunks pre-computed');

      // ============ Generate all frames (store as ImageData) ============
      let completedCount = 0;
      const startTime = Date.now();
      const generatedFrames = new Array(totalFrames); // Store ImageData objects

      if (frameWorkers.length > 0) {
        // ====== PARALLEL frame generation using Web Workers ======
        tlog('Starting PARALLEL frame generation: ' + totalFrames + ' frames across ' + frameWorkers.length + ' workers');

        await new Promise(function(resolve) {
          let nextFrame = 0;
          let inFlightCount = 0;
          let resolved = false;

          function checkDone() {
            if (resolved) return;
            if (completedCount >= totalFrames || (!isProcessing && inFlightCount === 0)) {
              resolved = true;
              resolve();
            }
          }

          function dispatchFrame(workerId) {
            if (nextFrame >= totalFrames || !isProcessing) {
              checkDone();
              return;
            }

            const i = nextFrame++;
            const imageIndex = frameSequence[i];
            const frame = frameCache.get(imageIndex);
            const frameLandmarks = landmarks.get(imageIndex);
            const melChunk = melChunks[i];

            if (!frame || !frameLandmarks) {
              log('SKIP frame ' + i);
              completedCount++;
              checkDone();
              if (!resolved) dispatchFrame(workerId);
              return;
            }

            const frameDataCopy = new Uint8Array(frame.data.buffer.slice(0));
            const landmarksFlat = new Int32Array(frameLandmarks.length * 2);
            frameLandmarks.forEach(function(p, idx) {
              landmarksFlat[idx * 2] = p.x;
              landmarksFlat[idx * 2 + 1] = p.y;
            });
            const melChunkCopy = new Float32Array(melChunk);

            inFlightCount++;
            frameWorkers[workerId].worker.postMessage({
              type: 'processFrame',
              taskId: i,
              frameData: frameDataCopy.buffer,
              frameWidth: frame.width,
              frameHeight: frame.height,
              landmarks: landmarksFlat.buffer,
              landmarkCount: frameLandmarks.length,
              melChunk: melChunkCopy.buffer
            }, [frameDataCopy.buffer, landmarksFlat.buffer, melChunkCopy.buffer]);
          }

          for (let w = 0; w < frameWorkers.length; w++) {
            (function(workerId) {
              frameWorkers[workerId].worker.onmessage = function(e) {
                const msg = e.data;
                if (msg.type === 'frameResult') {
                  inFlightCount--;
                  completedCount++;
                  if (isProcessing) {
                    // Store as ImageData instead of encoding to JPEG
                    generatedFrames[msg.taskId] = new ImageData(
                      new Uint8ClampedArray(msg.rgbaBuffer), msg.width, msg.height
                    );
                  }
                  checkDone();
                  if (!resolved) dispatchFrame(workerId);
                } else if (msg.type === 'frameError') {
                  inFlightCount--;
                  completedCount++;
                  log('Worker ' + workerId + ' frame ' + msg.taskId + ' error: ' + msg.error);
                  checkDone();
                  if (!resolved) dispatchFrame(workerId);
                } else if (msg.type === 'log') {
                  log(msg.message);
                }
              };
            })(w);
          }

          for (let w = 0; w < frameWorkers.length && w < totalFrames; w++) {
            dispatchFrame(w);
          }
          if (totalFrames === 0) { resolved = true; resolve(); }
        });

      } else {
        // ====== SEQUENTIAL fallback ======
        tlog('Starting SEQUENTIAL frame generation for ' + totalFrames + ' frames');
        for (let i = 0; i < totalFrames && isProcessing; i++) {
          const imageIndex = frameSequence[i];
          const melChunk = melChunks[i];
          const frameImageData = await processFrameAsImageData(imageIndex, melChunk);
          if (frameImageData) {
            generatedFrames[i] = frameImageData;
            completedCount++;
          }
          if (i % 5 === 4) {
            await new Promise(r => setTimeout(r, 0));
          }
        }
      }

      const elapsed = Date.now() - startTime;
      tlog('Frame generation complete: ' + completedCount + '/' + totalFrames + ' frames in ' + elapsed + 'ms (' + (completedCount > 0 ? (elapsed / completedCount).toFixed(1) : '0') + 'ms/frame)');

      if (!isProcessing) {
        tlog('Processing was stopped during frame generation');
        showIdleVideo();
        window.ReactNativeWebView.postMessage(JSON.stringify({ type: 'speakEnd' }));
        return;
      }

      // ============ Synchronized playback: Web Audio + Canvas frames ============
      tlog('Starting synchronized playback: ' + completedCount + ' frames + audio');
      showLipSyncCanvas();

      // Start audio playback
      var audioFinished = false;
      var playbackCleanedUp = false;
      var audioDurationMs = 0;

      var audioPlayPromise = playAudioWebAPI(audioBase64).then(function() {
        audioFinished = true;
      }).catch(function(e) {
        log('Audio playback error: ' + e.message);
        audioFinished = true;
      });

      // Estimate audio duration for frame sync
      // WAV header: sampleRate at bytes 24-27, dataSize from byte 40
      try {
        var rawBytes = atob(audioBase64);
        var sampleRate = rawBytes.charCodeAt(24) | (rawBytes.charCodeAt(25) << 8) | (rawBytes.charCodeAt(26) << 16) | (rawBytes.charCodeAt(27) << 24);
        var bitsPerSample = rawBytes.charCodeAt(34) | (rawBytes.charCodeAt(35) << 8);
        var numChannels = rawBytes.charCodeAt(22) | (rawBytes.charCodeAt(23) << 8);
        var dataSize = rawBytes.length - 44; // approximate
        audioDurationMs = (dataSize / (sampleRate * numChannels * (bitsPerSample / 8))) * 1000;
        log('Estimated audio duration: ' + audioDurationMs.toFixed(0) + 'ms (sr=' + sampleRate + ', ch=' + numChannels + ', bits=' + bitsPerSample + ')');
      } catch (e) {
        audioDurationMs = totalFrames * (1000 / FPS);
        log('Could not parse WAV header, estimating duration from frames: ' + audioDurationMs.toFixed(0) + 'ms');
      }

      var frameDuration = totalFrames > 0 ? audioDurationMs / totalFrames : 100;
      var frameStartTime = Date.now() - frameDuration; // 1-frame lead for latency compensation
      var lastFrameIndex = -1;

      var playbackInterval = setInterval(function() {
        if (!isProcessing || audioFinished) {
          clearInterval(playbackInterval);
          if (!playbackCleanedUp) {
            playbackCleanedUp = true;
            showIdleVideo();
            window.ReactNativeWebView.postMessage(JSON.stringify({ type: 'speakEnd' }));
            tlog('TOTAL pipeline time: ' + (Date.now() - T0) + 'ms (TTS done → playback complete)');
          }
          return;
        }

        var elapsed = Date.now() - frameStartTime;
        var targetFrame = Math.min(Math.max(0, Math.floor(elapsed / frameDuration)), totalFrames - 1);
        if (targetFrame !== lastFrameIndex) {
          lastFrameIndex = targetFrame;
          var imageData = generatedFrames[targetFrame];
          if (imageData && displayCtx) {
            displayCtx.putImageData(imageData, 0, 0);
          }
        }
      }, 16); // ~60Hz check rate

      // Safety timeout
      var safetyTimeoutMs = audioDurationMs > 0 ? audioDurationMs + 5000 : 30000;
      setTimeout(function() {
        if (!playbackCleanedUp) {
          log('Safety timeout reached — forcing cleanup');
          isProcessing = false;
          stopWebAudio();
          clearInterval(playbackInterval);
          playbackCleanedUp = true;
          showIdleVideo();
          window.ReactNativeWebView.postMessage(JSON.stringify({ type: 'speakEnd' }));
        }
      }, safetyTimeoutMs);

    } catch (e) {
      log('Error: ' + e.message);
      sendError(e.message);
      showIdleVideo();
    } finally {
      // Note: isProcessing is cleared when playback ends (in the interval callback)
      // or on error. Don't clear here — playback may still be running.
      window._pipelineStartTime = null;
    }
  }

  // Process a single frame and return ImageData (for sequential fallback)
  async function processFrameAsImageData(imageIndex, melChunk) {
    if (!frameCache.has(imageIndex)) {
      await loadFrameBatch(Math.floor(imageIndex / 10) * 10);
    }
    const frame = frameCache.get(imageIndex);
    const frameLandmarks = landmarks.get(imageIndex);
    if (!frame || !frameLandmarks) return null;

    const outputPtr = processFrameModule._malloc(3 * 160 * 160 * 4);
    const localImgBatchPtr = processFrameModule._malloc(6 * 160 * 160 * 4);
    const localResultPtr = processFrameModule._malloc(frameWidth * frameHeight * 3);
    let localFramePtr = null;
    let localLandmarksPtr = null;

    try {
      const frameSize = frame.width * frame.height * 4;
      localFramePtr = processFrameModule._malloc(frameSize);
      const landmarksSize = frameLandmarks.length * 2 * 4;
      localLandmarksPtr = processFrameModule._malloc(landmarksSize);

      const frameHeap = new Uint8Array(processFrameModule.HEAPU8.buffer, localFramePtr, frameSize);
      frameHeap.set(new Uint8Array(frame.data.buffer));

      const landmarksHeap = new Int32Array(processFrameModule.HEAP32.buffer, localLandmarksPtr, frameLandmarks.length * 2);
      frameLandmarks.forEach((point, i) => {
        landmarksHeap[i * 2] = point.x;
        landmarksHeap[i * 2 + 1] = point.y;
      });

      const setDataResult = processFrameModule.ccall('setCurrentFrameAndLandmarks', 'number',
        ['number', 'number', 'number', 'number', 'number'],
        [localFramePtr, frame.width, frame.height, localLandmarksPtr, frameLandmarks.length]);
      if (setDataResult !== 0) throw new Error('setCurrentFrameAndLandmarks failed');

      const preprocessResult = processFrameModule.ccall('preprocessFrame', 'number', ['number'], [localImgBatchPtr]);
      if (preprocessResult !== 0) throw new Error('preprocessFrame failed');

      const imgBatchData = new Float32Array(6 * 160 * 160);
      imgBatchData.set(new Float32Array(processFrameModule.HEAPF32.buffer, localImgBatchPtr, 6 * 160 * 160));

      const imageTensor = tf.tensor(imgBatchData, [1, 6, 160, 160]);
      const melTensor = tf.tensor(melChunk, [1, MEL_CHANNELS, MEL_STEP_SIZE, 1]);
      const output = tfliteModel.predict({
        'serving_default_input:0': imageTensor,
        'serving_default_audio:0': melTensor
      });
      const outputData = await output.data();
      output.dispose(); imageTensor.dispose(); melTensor.dispose();

      const outputHeap = new Float32Array(processFrameModule.HEAPF32.buffer, outputPtr, 3 * 160 * 160);
      outputHeap.set(outputData);

      const postprocessResult = processFrameModule.ccall('postprocessFrame', 'number', ['number', 'number'], [outputPtr, localResultPtr]);
      if (postprocessResult !== 0) throw new Error('postprocessFrame failed');

      const resultData = new Uint8ClampedArray(frameWidth * frameHeight * 3);
      resultData.set(new Uint8ClampedArray(processFrameModule.HEAPU8.buffer, localResultPtr, frameWidth * frameHeight * 3));

      // Convert BGR to RGBA ImageData
      const imageData = new ImageData(frameWidth, frameHeight);
      for (var i = 0; i < frameWidth * frameHeight; i++) {
        imageData.data[i * 4] = resultData[i * 3 + 2];     // R from B
        imageData.data[i * 4 + 1] = resultData[i * 3 + 1]; // G
        imageData.data[i * 4 + 2] = resultData[i * 3];     // B from R
        imageData.data[i * 4 + 3] = 255;                    // A
      }
      return imageData;

    } catch (e) {
      log('Error processing frame ' + imageIndex + ': ' + e.message);
      return null;
    } finally {
      if (outputPtr) processFrameModule._free(outputPtr);
      if (localImgBatchPtr) processFrameModule._free(localImgBatchPtr);
      if (localResultPtr) processFrameModule._free(localResultPtr);
      if (localFramePtr) processFrameModule._free(localFramePtr);
      if (localLandmarksPtr) processFrameModule._free(localLandmarksPtr);
    }
  }

  // Convert base64 WAV to Float32Array
  function base64ToFloat32Array(base64) {
    const binaryString = atob(base64);
    const bytes = new Uint8Array(binaryString.length);
    for (let i = 0; i < binaryString.length; i++) {
      bytes[i] = binaryString.charCodeAt(i);
    }

    const dataView = new DataView(bytes.buffer);
    const numChannels = dataView.getUint16(22, true);
    const sampleRate = dataView.getUint32(24, true);
    const bitsPerSample = dataView.getUint16(34, true);

    log('WAV: ' + sampleRate + 'Hz, ' + bitsPerSample + 'bit, ' + numChannels + 'ch');

    const audioDataStart = 44;
    const numSamples = (bytes.length - audioDataStart) / (bitsPerSample / 8) / numChannels;
    const samples = new Float32Array(numSamples);

    if (bitsPerSample === 16) {
      for (let i = 0; i < numSamples; i++) {
        const offset = audioDataStart + i * 2 * numChannels;
        const sample = dataView.getInt16(offset, true);
        samples[i] = sample / 32768.0;
      }
    } else if (bitsPerSample === 32) {
      for (let i = 0; i < numSamples; i++) {
        const offset = audioDataStart + i * 4 * numChannels;
        samples[i] = dataView.getFloat32(offset, true);
      }
    }

    return samples;
  }

  // Synthesize text using TTS Worker
  function synthesizeSpeech(text) {
    if (!ttsReady || !ttsWorker) {
      log('TTS not ready, cannot synthesize');
      sendError('TTS not ready');
      return;
    }

    // Clear any stuck processing state from previous message
    if (isProcessing) {
      log('Clearing stuck processing state');
      isProcessing = false;
    }

    // Clear any pending timeout
    if (synthesisTimeoutId) {
      clearTimeout(synthesisTimeoutId);
      synthesisTimeoutId = null;
    }

    log('Synthesizing: ' + text.substring(0, 30) + '...');
    lastSynthesisText = text;

    // Set timeout to detect unresponsive Worker (30 seconds for long text)
    synthesisTimeoutId = setTimeout(() => {
      log('TTS synthesis timeout! Worker may be unresponsive');
      window.ReactNativeWebView.postMessage(JSON.stringify({
        type: 'ttsError',
        message: 'TTS timeout - Worker unresponsive'
      }));
      // Try to recreate Worker
      ttsWorker = null;
      ttsReady = false;
    }, 30000);

    // Note: speakStart is sent from processAudio, not here (to avoid duplicate)
    // Send to Worker for synthesis (non-blocking)
    try {
      var ttsPostTs = Date.now();
      log('[TIMING] Posting to TTS Worker +' + (ttsPostTs - (window._ttsSentenceTs || ttsPostTs)) + 'ms');
      ttsWorker.postMessage({
        type: 'synthesize',
        data: { text: text, tempo: 1.0 }
      });
      log('Message posted to TTS Worker');
    } catch (e) {
      log('Error posting to TTS Worker: ' + e.message);
      clearTimeout(synthesisTimeoutId);
      synthesisTimeoutId = null;
      sendError('TTS Worker error: ' + e.message);
    }
  }

  // Call this when synthesis completes or errors
  function clearSynthesisTimeout() {
    if (synthesisTimeoutId) {
      clearTimeout(synthesisTimeoutId);
      synthesisTimeoutId = null;
    }
  }

  // Load avatar-specific assets (facegen model, video, landmarks)
  // Called on initial load and when switching avatars without reloading WebView
  async function loadAvatarAssets(newAvatarPath) {
    try {
      log('Loading avatar assets from: ' + newAvatarPath);
      AVATAR_BASE_PATH = newAvatarPath;

      // Stop any in-progress playback
      isProcessing = false;
      stopWebAudio();
      showIdleVideo();

      // Update idle video URL for new avatar
      if (idleVideoElement) {
        const newIdleVideoUrl = ASSET_SERVER + newAvatarPath + '/face/full_body_video_10fps.mp4';
        idleVideoElement.src = newIdleVideoUrl;
        idleVideoElement.play().catch(function() {});
        log('Idle video updated: ' + newIdleVideoUrl);
      }

      // Terminate existing frame workers (they hold old model)
      if (frameWorkers.length > 0) {
        terminateFrameWorkers();
      }

      // Clear old frame cache and landmarks
      frameCache.clear();
      landmarks.clear();
      frameCount = 0;
      currentFrameIndex = 0;
      isReversing = false;

      // Free old WASM memory if allocated
      if (resultPtr) { processFrameModule._free(resultPtr); resultPtr = null; }
      if (imgBatchPtr) { processFrameModule._free(imgBatchPtr); imgBatchPtr = null; }

      // Load facegen TFLite model for new avatar
      const facegenPath = AVATAR_BASE_PATH + '/face/facegen_v2_ultra_mini.tflite';
      log('Loading TFLite facegen model: ' + facegenPath);

      const modelResponse = await fetch(ASSET_SERVER + facegenPath);
      const modelBuffer = await modelResponse.arrayBuffer();
      tfliteModelBuffer = modelBuffer.slice(0); // Retain copy for frame workers

      // Dispose old model
      if (tfliteModel) {
        try { tfliteModel.dispose(); } catch(e) {}
      }

      tfliteModel = await tflite.loadTFLiteModel(modelBuffer, {
        enableProfiling: false
      });
      log('TFLite facegen model loaded for new avatar');

      // Initialize video and canvas if not done
      if (!videoElement) {
        videoElement = document.getElementById('sourceVideo');
        frameCanvas = document.getElementById('frameCanvas');
        frameCtx = frameCanvas.getContext('2d', { willReadFrequently: true });
      }

      // Load video
      const videoPath = AVATAR_BASE_PATH + '/face/full_body_video_10fps.mp4';
      log('Loading video: ' + videoPath);
      try {
        await loadVideo(ASSET_SERVER + videoPath);
        log('Video loaded: ' + frameWidth + 'x' + frameHeight);
        await loadLandmarks();
        log('Landmarks loaded: ' + landmarks.size + ' frames');
      } catch (videoError) {
        log('Video/landmarks not available: ' + videoError.message);
      }

      // Reallocate WASM memory for new frame dimensions
      const resultSize = frameWidth * frameHeight * 3;
      resultPtr = processFrameModule._malloc(resultSize);
      imgBatchPtr = processFrameModule._malloc(6 * 160 * 160 * 4);

      // Preload ALL video frames upfront
      log('Preloading all ' + frameCount + ' video frames...');
      for (let batch = 0; batch < frameCount; batch += 10) {
        await loadFrameBatch(batch);
      }
      log('All ' + frameCache.size + ' video frames preloaded');

      log('Avatar assets loaded successfully');
      window.ReactNativeWebView.postMessage(JSON.stringify({ type: 'avatarLoaded', avatarPath: newAvatarPath }));

      // Re-create frame workers with new model
      if (wasmScriptText && tfliteModelBuffer && frameWidth > 0) {
        try {
          await createFrameWorkers();
        } catch (e) {
          log('Frame workers re-creation failed, using sequential fallback: ' + e.message);
        }
      }

    } catch (e) {
      log('Error loading avatar assets: ' + e.message);
      sendError('Failed to load avatar: ' + e.message);
    }
  }

  // Handle messages from React Native
  async function handleMessage(event) {
    try {
      if (event.data === undefined || event.data === null) return;
      const data = JSON.parse(event.data);
      log('Received message: ' + data.type + ', ttsReady=' + ttsReady + ', isProcessing=' + isProcessing);

      if (data.type === 'speak') {
        // Use TTS Worker to generate audio, then process for lip sync
        window._ttsSentenceTs = data.tsSentence || Date.now();
        log('[TIMING] WebView received speak +' + (Date.now() - window._ttsSentenceTs) + 'ms');
        synthesizeSpeech(data.text);
      } else if (data.type === 'processAudio') {
        await processAudio(data.audioBase64);
      } else if (data.type === 'stop') {
        isProcessing = false;
        stopWebAudio();
        showIdleVideo();
      } else if (data.type === 'resumeAudio') {
        // Resume AudioContext after user gesture (Android autoplay restriction)
        if (audioContext && audioContext.state === 'suspended') {
          audioContext.resume().then(function() {
            log('AudioContext resumed after user gesture');
          });
        }
      } else if (data.type === 'ping') {
        // Health check - respond with pong
        window.ReactNativeWebView.postMessage(JSON.stringify({ type: 'pong', ttsReady: ttsReady, modelsReady: modelsReady }));
      } else if (data.type === 'setLocalTTSData') {
        // Receive locally cached TTS files from React Native
        log('Received local TTS data from cache');
        localTTSData = data.ttsData;
        // If TTS not initialized yet, initialize with local data
        // TTS disabled — native ONNX TTS handles synthesis now
      } else if (data.type === 'loadAvatar') {
        // Switch avatar without reloading WebView (preserves TTS and common models)
        log('Switching avatar to: ' + data.avatarBasePath);
        await loadAvatarAssets(data.avatarBasePath);
      }
    } catch (e) {
      // Ignore non-JSON messages (e.g. undefined from WebView internals)
      log('Message parse skipped: ' + (typeof event.data === 'string' ? event.data.substring(0, 50) : typeof event.data));
    }
  }

  window.addEventListener('message', handleMessage);
  document.addEventListener('message', handleMessage);

  // Initialize on load
  initialize();
</script>
</body>
</html>
`;

  // Handle messages from WebView
  const handleMessage = useCallback((event: any) => {
    try {
      const rawData = event.nativeEvent?.data;
      if (rawData === undefined || rawData === null) return;
      const data = JSON.parse(rawData);

      if (data.type === 'log') {
        console.log('[WebViewLipSync]', data.message);
      } else if (data.type === 'ready') {
        console.log('[WebViewLipSync] Lip sync pipeline ready');
        setIsModelReady(true);
        onReady?.();
        // If the desired avatar differs from the default, load it now
        if (avatarBasePathRef.current !== defaultAvatarBasePath) {
          console.log(`[WebViewLipSync] Loading non-default avatar: ${avatarBasePathRef.current}`);
          webViewRef.current?.postMessage(JSON.stringify({
            type: 'loadAvatar',
            avatarBasePath: avatarBasePathRef.current,
          }));
        }
      } else if (data.type === 'ttsReady') {
        console.log('[WebViewLipSync] TTS Worker ready');
        setIsTTSReady(true);
        onTTSReady?.();
      } else if (data.type === 'ttsError') {
        console.error('[WebViewLipSync] TTS error:', data.message);
      } else if (data.type === 'speakStart') {
        // WebView is now rendering frames on canvas + playing audio via Web Audio
        console.log('[WebViewLipSync] Speaking started (WebView rendering)');
        onSpeakStart?.();
      } else if (data.type === 'speakEnd') {
        // WebView finished playback, switched back to idle video
        console.log('[WebViewLipSync] Speaking ended');
        onSpeakEnd?.();
      } else if (data.type === 'ttsAudioWithMel') {
        const elapsed = data.tsSentence ? Date.now() - data.tsSentence : 0;
        console.log(`[TIMING] RN received audio+mel +${elapsed}ms (${data.sampleCount} samples, ${data.melTimeSteps} timeSteps)`);
        onAudioWithMelSynthesized?.(data.wavBase64, data.melBase64, data.melTimeSteps, data.melChannels);
      } else if (data.type === 'ttsAudio') {
        const elapsed = data.tsSentence ? Date.now() - data.tsSentence : 0;
        console.log(`[TIMING] RN received audio (no mel) +${elapsed}ms (${data.sampleCount} samples)`);
        onAudioSynthesized?.(data.wavBase64);
      } else if (data.type === 'avatarLoaded') {
        console.log('[WebViewLipSync] Avatar loaded:', data.avatarPath);
      } else if (data.type === 'error') {
        console.error('[WebViewLipSync] Error:', data.message);
        onError?.(data.message);
      }
    } catch (e) {
      // Ignore non-JSON messages from WebView internals
      console.log('[WebViewLipSync] Message parse skipped:', e);
    }
  }, [onReady, onTTSReady, onError, onSpeakStart, onSpeakEnd, onAudioSynthesized, onAudioWithMelSynthesized, defaultAvatarBasePath]);

  // Expose methods via ref
  useImperativeHandle(ref, () => ({
    speak: async (text: string) => {
      if (!isTTSReady) {
        console.warn('[WebViewLipSync] TTS not ready yet');
        return;
      }
      console.log('[WebViewLipSync] speak() called with TTS Worker (facegenAvailable:', isModelReady, ')');
      webViewRef.current?.postMessage(JSON.stringify({
        type: 'speak',
        text,
        tsSentence: Date.now(),
      }));
    },
    speakWithAudio: async (audioBase64: string) => {
      if (!isModelReady) {
        console.warn('[WebViewLipSync] Pipeline not ready');
        return;
      }
      console.log('[WebViewLipSync] speakWithAudio() called');
      webViewRef.current?.postMessage(JSON.stringify({
        type: 'processAudio',
        audioBase64
      }));
    },
    stop: () => {
      console.log('[WebViewLipSync] stop() called');
      // Tell WebView to stop audio + show idle video
      webViewRef.current?.postMessage(JSON.stringify({ type: 'stop' }));
    },
    resumeAudio: () => {
      // Resume AudioContext after user gesture (call on first user interaction)
      webViewRef.current?.postMessage(JSON.stringify({ type: 'resumeAudio' }));
    },
    isReady: () => isModelReady,
    isTTSReady: () => isTTSReady,
  }));

  // Show loading state while downloading assets
  if (isDownloadingAssets) {
    return (
      <View style={styles.container}>
        <View style={styles.loadingContainer}>
          <ActivityIndicator size="large" color="#8E44AD" />
          <Text style={styles.loadingText}>音声モデルをダウンロード中...</Text>
        </View>
      </View>
    );
  }

  // Show error if download failed
  if (downloadError) {
    return (
      <View style={styles.container}>
        <View style={styles.errorContainer}>
          <Text style={styles.errorText}>{downloadError}</Text>
        </View>
      </View>
    );
  }

  return (
    <View style={[styles.container, style]} pointerEvents={pointerEvents}>
      <WebView
        ref={webViewRef}
        source={{ html: htmlContent, baseUrl: `${getAssetServer()}/` }}
        onMessage={handleMessage}
        onLoad={() => console.log('[WebViewLipSync] WebView loaded')}
        onError={(e) => console.error('[WebViewLipSync] WebView error:', e.nativeEvent)}
        javaScriptEnabled={true}
        domStorageEnabled={true}
        allowUniversalAccessFromFileURLs={true}
        mixedContentMode="always"
        originWhitelist={['*']}
        mediaPlaybackRequiresUserAction={false}
        allowsInlineMediaPlayback={true}
        // Enable caching - TTS model (190MB) will be cached after first download
        cacheEnabled={true}
        cacheMode="LOAD_CACHE_ELSE_NETWORK"
        // Transparent background so idle video / canvas shows through
        style={styles.webview}
        allowsBackForwardNavigationGestures={false}
      />
    </View>
  );
});

const styles = StyleSheet.create({
  container: {
    width: '100%',
    height: '100%',
    overflow: 'hidden',
    backgroundColor: 'transparent',
  },
  webview: {
    flex: 1,
    backgroundColor: 'transparent',
  },
  loadingContainer: {
    flex: 1,
    justifyContent: 'center',
    alignItems: 'center',
  },
  loadingText: {
    marginTop: 10,
    color: '#666',
    fontSize: 12,
  },
  errorContainer: {
    flex: 1,
    justifyContent: 'center',
    alignItems: 'center',
    padding: 10,
  },
  errorText: {
    color: '#ff4444',
    fontSize: 12,
    textAlign: 'center',
  },
});

export default WebViewLipSync;
