/**
 * Server-side TTS Hook
 *
 * Generates speech via /api/audio/generate and plays it with expo-av.
 * Replaces the broken WebView WASM TTS approach.
 */

import { useCallback, useRef, useState } from 'react';
import { Audio } from 'expo-av';
import { cacheDirectory, writeAsStringAsync, deleteAsync, EncodingType } from 'expo-file-system/legacy';
import { generateSpeech, getVoiceForGender } from '../services/ttsService';

interface UseServerTTSOptions {
  gender?: 'male' | 'female';
  onSpeakStart?: () => void;
  onSpeakEnd?: () => void;
  onError?: (error: Error) => void;
}

export const useServerTTS = (options: UseServerTTSOptions = {}) => {
  const [isSpeaking, setIsSpeaking] = useState(false);
  const [isLoading, setIsLoading] = useState(false);
  const soundRef = useRef<Audio.Sound | null>(null);
  const isMountedRef = useRef(true);

  // Keep refs for callbacks
  const optionsRef = useRef(options);
  optionsRef.current = options;

  const stop = useCallback(async () => {
    try {
      if (soundRef.current) {
        await soundRef.current.stopAsync();
        await soundRef.current.unloadAsync();
        soundRef.current = null;
      }
    } catch (e) {
      // Ignore cleanup errors
    }
    if (isMountedRef.current) {
      setIsSpeaking(false);
      setIsLoading(false);
    }
  }, []);

  const speak = useCallback(async (text: string) => {
    if (!text.trim()) return;

    // Stop any current playback
    await stop();

    setIsLoading(true);
    const gender = optionsRef.current.gender || 'female';
    const voice = getVoiceForGender(gender);

    try {
      console.log('[ServerTTS] Generating speech:', text.substring(0, 50));

      // Request audio from server
      const result = await generateSpeech(text, { voice, format: 'mp3' });

      if (!isMountedRef.current) return;

      // Write base64 audio to temp file
      const tempPath = `${cacheDirectory}tts_${Date.now()}.mp3`;
      await writeAsStringAsync(tempPath, result.base64Audio, {
        encoding: EncodingType.Base64,
      });

      // Configure audio mode for playback
      await Audio.setAudioModeAsync({
        playsInSilentModeIOS: true,
        staysActiveInBackground: false,
        shouldDuckAndroid: true,
      });

      // Create and play the sound
      const { sound } = await Audio.Sound.createAsync(
        { uri: tempPath },
        { shouldPlay: true, volume: 1.0 },
        (status) => {
          if (status.isLoaded && status.didJustFinish) {
            // Audio finished playing
            console.log('[ServerTTS] Playback finished');
            if (isMountedRef.current) {
              setIsSpeaking(false);
            }
            optionsRef.current.onSpeakEnd?.();

            // Clean up sound and temp file
            sound.unloadAsync().catch(() => {});
            deleteAsync(tempPath, { idempotent: true }).catch(() => {});
            if (soundRef.current === sound) {
              soundRef.current = null;
            }
          }
        }
      );

      soundRef.current = sound;

      if (isMountedRef.current) {
        setIsLoading(false);
        setIsSpeaking(true);
      }
      optionsRef.current.onSpeakStart?.();

      console.log('[ServerTTS] Playing audio, duration:', result.duration_ms, 'ms');
    } catch (error: any) {
      console.error('[ServerTTS] Error:', error.message);
      if (isMountedRef.current) {
        setIsLoading(false);
        setIsSpeaking(false);
      }
      optionsRef.current.onError?.(error);
      throw error; // Re-throw so callers can fall back
    }
  }, [stop]);

  // Cleanup on unmount
  const cleanup = useCallback(() => {
    isMountedRef.current = false;
    stop();
  }, [stop]);

  /**
   * Speak with lip sync — returns raw audio data + Sound for synchronized playback.
   * Does NOT play the audio (caller is responsible for playback timing).
   */
  const speakWithLipSync = useCallback(async (text: string): Promise<{
    base64Audio: string;
    audioSamples: Float32Array;
    duration_ms: number;
    sound: Audio.Sound;
    tempPath: string;
  } | null> => {
    if (!text.trim()) return null;

    const gender = optionsRef.current.gender || 'female';
    const voice = getVoiceForGender(gender);

    try {
      console.log('[ServerTTS] Generating speech for lip sync:', text.substring(0, 50));

      // Request WAV at 22050Hz (required for ONNX mel model)
      const result = await generateSpeech(text, { voice, format: 'wav' });

      if (!isMountedRef.current) return null;

      // Decode audio samples
      const { base64ToFloat32Array } = require('../utils/audioDecoder');
      const audioSamples: Float32Array = base64ToFloat32Array(result.base64Audio);

      // Write to temp file for expo-av playback
      const tempPath = `${cacheDirectory}tts_lipsync_${Date.now()}.wav`;
      await writeAsStringAsync(tempPath, result.base64Audio, {
        encoding: EncodingType.Base64,
      });

      // Configure audio mode
      await Audio.setAudioModeAsync({
        playsInSilentModeIOS: true,
        staysActiveInBackground: false,
        shouldDuckAndroid: true,
      });

      // Create the sound but don't play yet
      const { sound } = await Audio.Sound.createAsync(
        { uri: tempPath },
        { shouldPlay: false, volume: 1.0 },
      );

      return {
        base64Audio: result.base64Audio,
        audioSamples,
        duration_ms: result.duration_ms,
        sound,
        tempPath,
      };
    } catch (error: any) {
      console.error('[ServerTTS] speakWithLipSync error:', error.message);
      console.error('[ServerTTS] Error details:', {
        code: error.code,
        status: error.response?.status,
        isTimeout: error.code === 'ECONNABORTED',
        isNetwork: !error.response && !error.code,
      });
      optionsRef.current.onError?.(error);
      return null;
    }
  }, []);

  return {
    speak,
    speakWithLipSync,
    stop,
    cleanup,
    isSpeaking,
    isLoading,
  };
};

export default useServerTTS;
