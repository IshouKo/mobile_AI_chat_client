/**
 * WASM-based TTS Component using WebView
 * Loads the same WASM module as the webapp for high-quality avatar voices
 */

import React, { useRef, useCallback, useImperativeHandle, forwardRef } from 'react';
import { View, StyleSheet } from 'react-native';
import { WebView } from 'react-native-webview';
import { Audio } from 'expo-av';
import { cacheDirectory, writeAsStringAsync, EncodingType } from 'expo-file-system/legacy';

import { ENV } from '../config/env';

// Server base URL for WASM assets
const getWasmServer = () => ENV.API_BASE_URL;

interface WasmTTSProps {
  avatarId?: string;
  gender?: string;
  onReady?: () => void;
  onError?: (error: string) => void;
}

export interface WasmTTSRef {
  speak: (text: string) => Promise<void>;
  stop: () => void;
}

const WasmTTS = forwardRef<WasmTTSRef, WasmTTSProps>(({ avatarId, gender = 'female', onReady, onError }, ref) => {
  const webViewRef = useRef<WebView>(null);
  const soundRef = useRef<Audio.Sound | null>(null);

  // HTML page that loads and runs the WASM TTS
  const htmlContent = `
<!DOCTYPE html>
<html>
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
</head>
<body>
<script>
  // Debug logging
  function log(msg) {
    window.ReactNativeWebView.postMessage(JSON.stringify({ type: 'log', message: msg }));
  }

  // WASM TTS Handler
  let wasmReady = false;

  // Configure Module before loading the script
  window.Module = {
    onRuntimeInitialized: function() {
      log('WASM runtime initialized');
      wasmReady = true;
      window.ReactNativeWebView.postMessage(JSON.stringify({ type: 'ready' }));
    },
    print: function(text) { log('WASM print: ' + text); },
    printErr: function(text) { log('WASM error: ' + text); }
  };

  // Determine WASM path based on gender
  const gender = '${gender}';
  const wasmPath = gender === 'male'
    ? '/assets/common/avatars/male-default/voice/mb_istft_vits_example.js'
    : '/assets/common/avatars/female-default/voice/mb_istft_vits_example.js';

  log('Loading WASM from: ${getWasmServer()}' + wasmPath);

  // Load WASM script
  const script = document.createElement('script');
  script.src = '${getWasmServer()}' + wasmPath;
  script.onload = () => {
    log('WASM script loaded, waiting for runtime initialization...');
  };
  script.onerror = (e) => {
    log('Failed to load WASM script: ' + e);
    window.ReactNativeWebView.postMessage(JSON.stringify({ type: 'error', message: 'Failed to load WASM script' }));
  };
  document.body.appendChild(script);

  // Handle messages from React Native
  window.addEventListener('message', async (event) => {
    try {
      const data = JSON.parse(event.data);

      if (data.type === 'speak' && wasmReady) {
        const text = data.text;

        // Get audio data from WASM
        const getAudioData = Module.cwrap('getAudioData', 'number', ['number']);
        const audioSizePtr = Module._malloc(4);

        // Process text and get audio
        const textBytes = new TextEncoder().encode(text);
        const textPtr = Module._malloc(textBytes.length + 1);
        Module.HEAPU8.set(textBytes, textPtr);
        Module.HEAPU8[textPtr + textBytes.length] = 0;

        // Generate audio
        const audioPtr = getAudioData(audioSizePtr);
        const audioSize = Module.getValue(audioSizePtr, 'i32');

        if (audioSize > 0) {
          // Convert to base64
          const audioData = new Float32Array(Module.HEAPF32.buffer, audioPtr, audioSize);

          // Convert Float32 to WAV
          const wavBuffer = float32ToWav(audioData, 22050);
          const base64 = arrayBufferToBase64(wavBuffer);

          window.ReactNativeWebView.postMessage(JSON.stringify({
            type: 'audio',
            data: base64
          }));
        }

        Module._free(textPtr);
        Module._free(audioSizePtr);
      }
    } catch (e) {
      window.ReactNativeWebView.postMessage(JSON.stringify({
        type: 'error',
        message: e.message
      }));
    }
  });

  // Helper: Convert Float32Array to WAV
  function float32ToWav(samples, sampleRate) {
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

    // Convert samples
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

  // Handle messages from WebView
  const handleMessage = useCallback(async (event: any) => {
    try {
      const data = JSON.parse(event.nativeEvent.data);

      if (data.type === 'log') {
        console.log('[WasmTTS]', data.message);
      } else if (data.type === 'ready') {
        console.log('[WasmTTS] WASM ready');
        onReady?.();
      } else if (data.type === 'audio') {
        // Play audio
        const fileUri = `${cacheDirectory}wasm_tts_${Date.now()}.wav`;
        await writeAsStringAsync(fileUri, data.data, {
          encoding: EncodingType.Base64,
        });

        if (soundRef.current) {
          await soundRef.current.unloadAsync();
        }

        const { sound } = await Audio.Sound.createAsync({ uri: fileUri });
        soundRef.current = sound;
        await sound.playAsync();
        console.log('[WasmTTS] Playing audio');
      } else if (data.type === 'error') {
        console.error('[WasmTTS] Error:', data.message);
        onError?.(data.message);
      }
    } catch (e) {
      console.error('[WasmTTS] Message parse error:', e);
    }
  }, [onReady, onError]);

  // Expose methods via ref
  useImperativeHandle(ref, () => ({
    speak: async (text: string) => {
      webViewRef.current?.postMessage(JSON.stringify({ type: 'speak', text }));
    },
    stop: () => {
      soundRef.current?.stopAsync();
    },
  }));

  return (
    <View style={styles.container}>
      <WebView
        ref={webViewRef}
        source={{ html: htmlContent }}
        onMessage={handleMessage}
        onLoad={() => console.log('[WasmTTS] WebView loaded')}
        onError={(e) => console.error('[WasmTTS] WebView error:', e.nativeEvent)}
        onHttpError={(e) => console.error('[WasmTTS] HTTP error:', e.nativeEvent)}
        javaScriptEnabled={true}
        domStorageEnabled={true}
        allowUniversalAccessFromFileURLs={true}
        mixedContentMode="always"
        originWhitelist={['*']}
        style={styles.webview}
      />
    </View>
  );
});

const styles = StyleSheet.create({
  container: {
    width: 1,
    height: 1,
    position: 'absolute',
    top: -100, // Position off-screen
    left: -100,
    overflow: 'hidden',
  },
  webview: {
    width: 100,
    height: 100,
  },
});

export default WasmTTS;
