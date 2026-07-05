/**
 * WASM-based Lip Sync Component using WebView
 * Generates synchronized audio and video frames from text
 * Uses the same WASM module as the webapp
 */

import React, { useRef, useCallback, useImperativeHandle, forwardRef, useState } from 'react';
import { View, StyleSheet, Image } from 'react-native';
import { WebView } from 'react-native-webview';
import { Audio } from 'expo-av';
import { cacheDirectory, writeAsStringAsync, EncodingType } from 'expo-file-system/legacy';

import { ENV } from '../config/env';

// Server base URL for WASM assets
const getWasmServer = () => ENV.API_BASE_URL;

interface WasmLipSyncProps {
  gender?: string;
  avatarAssetPath?: string; // Custom avatar path like '/assets/backend-development/avatars/custom-avatar'
  width?: number;
  height?: number;
  onReady?: () => void;
  onError?: (error: string) => void;
  onFrameUpdate?: (frameBase64: string) => void;
  onSpeakStart?: () => void;
  onSpeakEnd?: () => void;
}

export interface WasmLipSyncRef {
  speak: (text: string) => Promise<void>;
  generateAudioOnly: (text: string) => Promise<string>; // Returns base64 WAV audio
  stop: () => void;
  isReady: () => boolean;
}

const WasmLipSync = forwardRef<WasmLipSyncRef, WasmLipSyncProps>(({
  gender = 'female',
  avatarAssetPath,
  width = 512,
  height = 512,
  onReady,
  onError,
  onFrameUpdate,
  onSpeakStart,
  onSpeakEnd,
}, ref) => {
  const webViewRef = useRef<WebView>(null);
  const soundRef = useRef<Audio.Sound | null>(null);
  const [isWasmReady, setIsWasmReady] = useState(false);
  const [currentFrame, setCurrentFrame] = useState<string | null>(null);

  // Promise tracking for audio-only generation
  const audioPromiseRef = useRef<{
    resolve: (audio: string) => void;
    reject: (error: Error) => void;
    requestId: number;
  } | null>(null);
  const requestIdRef = useRef(0);

  // HTML page that loads WASM and handles audio+video generation
  const htmlContent = `
<!DOCTYPE html>
<html>
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
</head>
<body>
<canvas id="frameCanvas" width="${width}" height="${height}" style="display:none;"></canvas>
<script>
  // Debug logging
  function log(msg) {
    window.ReactNativeWebView.postMessage(JSON.stringify({ type: 'log', message: msg }));
  }

  let wasmReady = false;
  let isProcessing = false;

  // Determine WASM path - always use gender-based default voice (custom avatars typically don't have voice models)
  const gender = '${gender}';
  const wasmPath = gender === 'male'
    ? '/assets/common/avatars/male-default/voice/mb_istft_vits_example.js'
    : '/assets/common/avatars/female-default/voice/mb_istft_vits_example.js';

  log('Loading WASM from: ${getWasmServer()}' + wasmPath);

  // Configure Module before loading the script (Emscripten pattern)
  // The WASM module will merge with this when it loads
  window.Module = {
    locateFile: function(path) {
      const basePath = '${getWasmServer()}' + wasmPath.substring(0, wasmPath.lastIndexOf('/') + 1);
      log('locateFile: ' + path + ' -> ' + basePath + path);
      return basePath + path;
    },
    onRuntimeInitialized: function() {
      log('WASM runtime initialized!');
      wasmReady = true;
      window.ReactNativeWebView.postMessage(JSON.stringify({ type: 'ready' }));
    },
    print: function(text) { log('WASM: ' + text); },
    printErr: function(text) { log('WASM err: ' + text); }
  };

  // Load WASM script
  const script = document.createElement('script');
  script.src = '${getWasmServer()}' + wasmPath;
  script.onload = () => {
    log('WASM script loaded');
    // Check if Module still has our callback (Emscripten should preserve it)
    if (typeof Module !== 'undefined' && Module.onRuntimeInitialized) {
      log('Module.onRuntimeInitialized is set, waiting...');
    } else {
      log('Warning: Module.onRuntimeInitialized not found after script load');
      // Try to set it up again
      if (typeof Module !== 'undefined') {
        Module.onRuntimeInitialized = function() {
          log('WASM runtime initialized (late binding)!');
          wasmReady = true;
          window.ReactNativeWebView.postMessage(JSON.stringify({ type: 'ready' }));
        };
      }
    }

    // Also check if runtime is already initialized
    if (typeof Module !== 'undefined' && Module.calledRun) {
      log('WASM already initialized, calling ready');
      wasmReady = true;
      window.ReactNativeWebView.postMessage(JSON.stringify({ type: 'ready' }));
    }
  };
  script.onerror = (e) => {
    log('Failed to load WASM script: ' + e);
    window.ReactNativeWebView.postMessage(JSON.stringify({
      type: 'error',
      message: 'Failed to load WASM script'
    }));
  };
  document.body.appendChild(script);

  // Handle messages from React Native
  // Note: On Android, messages come via 'document', on iOS via 'window'
  async function handleMessage(event) {
    try {
      const data = JSON.parse(event.data);
      log('Received message: ' + data.type);

      if (data.type === 'speak' && wasmReady) {
        // If already processing, stop the previous one first
        if (isProcessing) {
          log('Stopping previous speech to start new one');
          isProcessing = false;
          window.ReactNativeWebView.postMessage(JSON.stringify({ type: 'speakEnd' }));
          await new Promise(r => setTimeout(r, 100)); // Small delay to let cleanup happen
        }

        isProcessing = true;
        const text = data.text;
        const tempo = data.tempo || 1.0;

        log('Starting speech synthesis for: ' + text.substring(0, 30) + '...');
        window.ReactNativeWebView.postMessage(JSON.stringify({ type: 'speakStart' }));

        try {
          // Wrap WASM functions
          const generateAudio = Module.cwrap('generateAudio', null, ['string', 'number', 'number']);
          const getAudioData = Module.cwrap('getAudioData', 'number', ['number']);
          const setAudioData = Module.cwrap('setAudioData', 'number', ['number', 'number', 'number']);
          const getVideoFrameStream = Module.cwrap('getVideoFrameStream', 'number', ['number', 'number']);

          // Allocate memory for audio size
          const audioSizePtr = Module._malloc(4);

          // Generate audio
          log('Generating audio...');
          generateAudio(text, audioSizePtr, tempo);

          // Get audio data
          const audioPtr = getAudioData(audioSizePtr);
          const audioSize = Module.getValue(audioSizePtr, 'i32');

          if (audioSize <= 0) {
            throw new Error('Failed to generate audio');
          }

          log('Audio generated, size: ' + audioSize + ' samples');

          // Copy audio data
          const audioData = new Float32Array(Module.HEAPF32.buffer, audioPtr, audioSize);
          const audioCopy = new Float32Array(audioData);

          // Set audio data for lip sync
          const totalFrames = setAudioData(audioPtr, audioSize, 22050);
          log('Total frames for lip sync: ' + totalFrames);

          if (totalFrames <= 0) {
            throw new Error('Failed to initialize lip sync');
          }

          // Convert audio to WAV and send to RN
          const wavBuffer = float32ToWav(audioCopy, 22050);
          const audioBase64 = arrayBufferToBase64(wavBuffer);

          window.ReactNativeWebView.postMessage(JSON.stringify({
            type: 'audio',
            data: audioBase64,
            totalFrames: totalFrames
          }));

          // Generate video frames
          const frameSizePtr = Module._malloc(4);
          const canvas = document.getElementById('frameCanvas');
          const ctx = canvas.getContext('2d');

          for (let frameIndex = 0; frameIndex < totalFrames; frameIndex++) {
            // Get frame from WASM
            const framePtr = getVideoFrameStream(frameIndex, frameSizePtr);
            const frameSize = Module.getValue(frameSizePtr, 'i32');

            if (framePtr && frameSize > 0) {
              // Get RGB data
              const rgbData = new Uint8ClampedArray(Module.HEAPU8.buffer, framePtr, frameSize);

              // Convert RGB to RGBA for canvas
              const imageData = ctx.createImageData(${width}, ${height});
              for (let i = 0, j = 0; i < rgbData.length; i += 3, j += 4) {
                imageData.data[j] = rgbData[i];     // R
                imageData.data[j + 1] = rgbData[i + 1]; // G
                imageData.data[j + 2] = rgbData[i + 2]; // B
                imageData.data[j + 3] = 255;        // A
              }

              ctx.putImageData(imageData, 0, 0);

              // Convert to base64 and send
              const frameBase64 = canvas.toDataURL('image/jpeg', 0.7);
              window.ReactNativeWebView.postMessage(JSON.stringify({
                type: 'frame',
                index: frameIndex,
                total: totalFrames,
                data: frameBase64
              }));
            }

            // Small delay to prevent blocking
            if (frameIndex % 5 === 0) {
              await new Promise(r => setTimeout(r, 0));
            }
          }

          // Cleanup
          Module._free(audioSizePtr);
          Module._free(frameSizePtr);

          window.ReactNativeWebView.postMessage(JSON.stringify({ type: 'speakEnd' }));

        } catch (e) {
          log('Error during synthesis: ' + e.message);
          window.ReactNativeWebView.postMessage(JSON.stringify({
            type: 'error',
            message: e.message
          }));
        } finally {
          isProcessing = false;
        }
      }

      if (data.type === 'stop') {
        isProcessing = false;
      }

      // Audio-only generation (no lip sync frames)
      if (data.type === 'generateAudioOnly' && wasmReady) {
        const text = data.text;
        const tempo = data.tempo || 1.0;

        log('Generating audio only for: ' + text.substring(0, 30) + '...');

        try {
          // Wrap WASM functions
          const generateAudio = Module.cwrap('generateAudio', null, ['string', 'number', 'number']);
          const getAudioData = Module.cwrap('getAudioData', 'number', ['number']);

          // Allocate memory for audio size
          const audioSizePtr = Module._malloc(4);

          // Generate audio
          generateAudio(text, audioSizePtr, tempo);

          // Get audio data
          const audioPtr = getAudioData(audioSizePtr);
          const audioSize = Module.getValue(audioSizePtr, 'i32');

          if (audioSize <= 0) {
            throw new Error('Failed to generate audio');
          }

          log('Audio generated (only), size: ' + audioSize + ' samples');

          // Copy audio data
          const audioData = new Float32Array(Module.HEAPF32.buffer, audioPtr, audioSize);
          const audioCopy = new Float32Array(audioData);

          // Convert audio to WAV and send to RN
          const wavBuffer = float32ToWav(audioCopy, 22050);
          const audioBase64 = arrayBufferToBase64(wavBuffer);

          // Cleanup
          Module._free(audioSizePtr);

          window.ReactNativeWebView.postMessage(JSON.stringify({
            type: 'audioOnly',
            data: audioBase64,
            requestId: data.requestId
          }));

        } catch (e) {
          log('Error during audio generation: ' + e.message);
          window.ReactNativeWebView.postMessage(JSON.stringify({
            type: 'audioOnlyError',
            message: e.message,
            requestId: data.requestId
          }));
        }
      }

    } catch (e) {
      window.ReactNativeWebView.postMessage(JSON.stringify({
        type: 'error',
        message: 'Message parse error: ' + e.message
      }));
    }
  }
  // Listen on both window (iOS) and document (Android)
  window.addEventListener('message', handleMessage);
  document.addEventListener('message', handleMessage);

  // Helper: Convert Float32Array to WAV
  function float32ToWav(samples, sampleRate) {
    const buffer = new ArrayBuffer(44 + samples.length * 2);
    const view = new DataView(buffer);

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

    let offset = 44;
    for (let i = 0; i < samples.length; i++) {
      const s = Math.max(-1, Math.min(1, samples[i]));
      view.setInt16(offset, s < 0 ? s * 0x8000 : s * 0x7FFF, true);
      offset += 2;
    }
    return buffer;
  }

  function writeString(view, offset, string) {
    for (let i = 0; i < string.length; i++) {
      view.setUint8(offset + i, string.charCodeAt(i));
    }
  }

  function arrayBufferToBase64(buffer) {
    let binary = '';
    const bytes = new Uint8Array(buffer);
    for (let i = 0; i < bytes.byteLength; i++) {
      binary += String.fromCharCode(bytes[i]);
    }
    return btoa(binary);
  }
</script>
</body>
</html>
`;

  // Store frames for playback
  const framesRef = useRef<string[]>([]);
  const frameIndexRef = useRef(0);
  const playbackIntervalRef = useRef<NodeJS.Timeout | null>(null);

  // Handle messages from WebView
  const handleMessage = useCallback(async (event: any) => {
    try {
      const data = JSON.parse(event.nativeEvent.data);

      if (data.type === 'log') {
        console.log('[WasmLipSync]', data.message);
      } else if (data.type === 'ready') {
        console.log('[WasmLipSync] WASM ready');
        setIsWasmReady(true);
        onReady?.();
      } else if (data.type === 'speakStart') {
        console.log('[WasmLipSync] Speech starting');
        framesRef.current = [];
        frameIndexRef.current = 0;
        onSpeakStart?.();
      } else if (data.type === 'audio') {
        console.log('[WasmLipSync] Audio received, total frames:', data.totalFrames);

        // Stop and cleanup any existing playback
        if (playbackIntervalRef.current) {
          clearInterval(playbackIntervalRef.current);
          playbackIntervalRef.current = null;
        }

        if (soundRef.current) {
          try {
            await soundRef.current.stopAsync();
            await soundRef.current.unloadAsync();
          } catch (e) {
            console.log('[WasmLipSync] Error cleaning up previous sound:', e);
          }
          soundRef.current = null;
        }

        // Save and play audio
        const fileUri = `${cacheDirectory}wasm_audio_${Date.now()}.wav`;
        await writeAsStringAsync(fileUri, data.data, {
          encoding: EncodingType.Base64,
        });

        const { sound } = await Audio.Sound.createAsync({ uri: fileUri });
        soundRef.current = sound;

        // Start playing audio
        await sound.playAsync();

        // Calculate frame timing based on audio duration and frame count
        const status = await sound.getStatusAsync();
        if (status.isLoaded && status.durationMillis) {
          const frameDuration = status.durationMillis / data.totalFrames;

          // Start frame playback synced with audio
          playbackIntervalRef.current = setInterval(() => {
            if (frameIndexRef.current < framesRef.current.length) {
              const frame = framesRef.current[frameIndexRef.current];
              setCurrentFrame(frame);
              onFrameUpdate?.(frame);
              frameIndexRef.current++;
            }
          }, frameDuration);
        }

        sound.setOnPlaybackStatusUpdate((status) => {
          if (status.isLoaded && status.didJustFinish) {
            if (playbackIntervalRef.current) {
              clearInterval(playbackIntervalRef.current);
            }
          }
        });

      } else if (data.type === 'frame') {
        // Store frame for playback
        framesRef.current[data.index] = data.data;

        // If this is the first frame, show it immediately
        if (data.index === 0) {
          setCurrentFrame(data.data);
          onFrameUpdate?.(data.data);
        }
      } else if (data.type === 'speakEnd') {
        console.log('[WasmLipSync] Speech complete');
        onSpeakEnd?.();
      } else if (data.type === 'audioOnly') {
        console.log('[WasmLipSync] Audio-only generation complete');
        if (audioPromiseRef.current && audioPromiseRef.current.requestId === data.requestId) {
          audioPromiseRef.current.resolve(data.data);
          audioPromiseRef.current = null;
        }
      } else if (data.type === 'audioOnlyError') {
        console.error('[WasmLipSync] Audio-only error:', data.message);
        if (audioPromiseRef.current && audioPromiseRef.current.requestId === data.requestId) {
          audioPromiseRef.current.reject(new Error(data.message));
          audioPromiseRef.current = null;
        }
      } else if (data.type === 'error') {
        console.error('[WasmLipSync] Error:', data.message);
        onError?.(data.message);
      }
    } catch (e) {
      console.error('[WasmLipSync] Message parse error:', e);
    }
  }, [onReady, onError, onFrameUpdate, onSpeakStart, onSpeakEnd]);

  // Expose methods via ref
  useImperativeHandle(ref, () => ({
    speak: async (text: string) => {
      if (!isWasmReady) {
        console.warn('[WasmLipSync] WASM not ready');
        return;
      }
      console.log('[WasmLipSync] speak() called with text:', text.substring(0, 30));
      webViewRef.current?.postMessage(JSON.stringify({ type: 'speak', text }));
    },
    generateAudioOnly: async (text: string): Promise<string> => {
      if (!isWasmReady) {
        throw new Error('WASM not ready');
      }
      console.log('[WasmLipSync] generateAudioOnly() called with text:', text.substring(0, 30));

      const requestId = ++requestIdRef.current;

      return new Promise((resolve, reject) => {
        // Set up promise tracking
        audioPromiseRef.current = { resolve, reject, requestId };

        // Send message to WebView
        webViewRef.current?.postMessage(JSON.stringify({
          type: 'generateAudioOnly',
          text,
          requestId
        }));

        // Timeout after 30 seconds
        setTimeout(() => {
          if (audioPromiseRef.current && audioPromiseRef.current.requestId === requestId) {
            audioPromiseRef.current.reject(new Error('Audio generation timeout'));
            audioPromiseRef.current = null;
          }
        }, 30000);
      });
    },
    stop: async () => {
      webViewRef.current?.postMessage(JSON.stringify({ type: 'stop' }));
      if (playbackIntervalRef.current) {
        clearInterval(playbackIntervalRef.current);
        playbackIntervalRef.current = null;
      }
      if (soundRef.current) {
        try {
          await soundRef.current.stopAsync();
          await soundRef.current.unloadAsync();
        } catch (e) {
          console.log('[WasmLipSync] Error stopping sound:', e);
        }
        soundRef.current = null;
      }
      framesRef.current = [];
      frameIndexRef.current = 0;
    },
    isReady: () => isWasmReady,
  }));

  return (
    <View style={styles.container}>
      <WebView
        ref={webViewRef}
        source={{ html: htmlContent }}
        onMessage={handleMessage}
        onLoad={() => console.log('[WasmLipSync] WebView loaded')}
        onError={(e) => console.error('[WasmLipSync] WebView error:', e.nativeEvent)}
        javaScriptEnabled={true}
        domStorageEnabled={true}
        allowUniversalAccessFromFileURLs={true}
        mixedContentMode="always"
        originWhitelist={['*']}
        style={styles.webview}
      />
      {currentFrame && (
        <Image
          source={{ uri: currentFrame }}
          style={styles.framePreview}
        />
      )}
    </View>
  );
});

const styles = StyleSheet.create({
  container: {
    position: 'absolute',
    top: -1000,
    left: -1000,
    width: 200,
    height: 200,
  },
  webview: {
    width: 100,
    height: 100,
  },
  framePreview: {
    width: 1,
    height: 1,
    opacity: 0,
  },
});

export default WasmLipSync;
