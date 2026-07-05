/**
 * ONNX TTS Hook
 *
 * Replaces useNativeTTS by delegating all text processing and synthesis
 * to a native C++ engine via ONNX Runtime. Single native call instead of
 * 4 TFLite model runs + tensor manipulation in JS.
 *
 * Returns the same interface as useNativeTTS for drop-in replacement.
 */

import { useState, useEffect, useCallback, useRef } from 'react';
import OnnxTTS from '../native/OnnxTTSModule';

interface UseOnnxTTSOptions {
  gender?: 'male' | 'female';
}

export interface UseOnnxTTSReturn {
  synthesize: (text: string) => Promise<Float32Array | null>;
  synthesizeToWavBase64: (text: string) => Promise<string | null>;
  isReady: boolean;
}

function genderToVoice(gender?: 'male' | 'female'): string {
  return gender === 'male' ? 'itaman' : 'kiriyama';
}

// Module-level lock to prevent concurrent initialization across re-mounts
let initPromise: Promise<void> | null = null;

export function useOnnxTTS({ gender }: UseOnnxTTSOptions = {}): UseOnnxTTSReturn {
  const [isReady, setIsReady] = useState(false);
  const currentVoiceRef = useRef<string | null>(null);

  // Initialize or switch voice when gender changes
  useEffect(() => {
    if (!OnnxTTS) {
      // Native ONNX TTS not available (iOS or unsupported arch)
      console.log('[OnnxTTS] Native module not available on this platform');
      return;
    }

    let cancelled = false;
    const voice = genderToVoice(gender);

    const init = async () => {
      // Wait for any in-flight initialization to finish
      if (initPromise) {
        await initPromise;
      }

      // After waiting, check if this effect was cancelled (unmount/re-render)
      if (cancelled) return;

      // Already on the right voice
      if (currentVoiceRef.current === voice) {
        setIsReady(true);
        return;
      }

      setIsReady(false);

      const doInit = async () => {
        if (currentVoiceRef.current === null) {
          console.log(`[OnnxTTS] Initializing with voice: ${voice}`);
          await OnnxTTS.initialize(voice);
        } else {
          console.log(`[OnnxTTS] Switching voice: ${currentVoiceRef.current} → ${voice}`);
          await OnnxTTS.switchVoice(voice);
        }
        currentVoiceRef.current = voice;
      };

      initPromise = doInit();
      try {
        await initPromise;
        if (!cancelled) {
          setIsReady(true);
          console.log(`[OnnxTTS] Ready with voice: ${voice}`);
        }
      } catch (e: any) {
        console.error(`[OnnxTTS] Init/switch failed:`, e.message);
        if (!cancelled) setIsReady(false);
      } finally {
        initPromise = null;
      }
    };

    init();

    return () => {
      cancelled = true;
    };
  }, [gender]);

  // Cleanup on unmount — only destroy if no init is in flight
  useEffect(() => {
    return () => {
      // Don't destroy during strict-mode remount; only on real unmount
      // The next mount's init will handle re-creation
    };
  }, []);

  const synthesizeToWavBase64 = useCallback(async (text: string): Promise<string | null> => {
    if (!isReady || !OnnxTTS) {
      console.warn('[OnnxTTS] Not ready, skipping synthesis');
      return null;
    }
    try {
      const wavBase64 = await OnnxTTS.synthesizeWavBase64(text);
      return wavBase64;
    } catch (e: any) {
      console.error('[OnnxTTS] Synthesis error:', e.message);
      return null;
    }
  }, [isReady]);

  // synthesize (Float32Array) is not used by ChatScreen but kept for interface compat
  const synthesize = useCallback(async (_text: string): Promise<Float32Array | null> => {
    console.warn('[OnnxTTS] synthesize() not supported, use synthesizeToWavBase64()');
    return null;
  }, []);

  return {
    synthesize,
    synthesizeToWavBase64,
    isReady,
  };
}
