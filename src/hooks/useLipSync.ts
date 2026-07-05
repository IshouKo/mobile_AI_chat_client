/**
 * Lip Sync Orchestration Hook
 *
 * Frames-first architecture (matches webapp):
 * 1. Receive audio + mel from WebView (or compute mel in JS as fallback)
 * 2. Generate ALL lip-sync frames before starting audio
 * 3. Start audio + frame display simultaneously
 * 4. JS thread is free during playback (just timer + state update)
 */

import { useState, useCallback, useRef, useEffect } from 'react';
import { Audio } from 'expo-av';
import {
  cacheDirectory,
  documentDirectory,
  writeAsStringAsync,
  readAsStringAsync,
  deleteAsync,
  EncodingType,
} from 'expo-file-system/legacy';
import { base64ToFloat32Array } from '../utils/audioDecoder';
import { computeMelSpectrogram } from '../utils/melSpectrogram';
import { getMelChunk, computeTotalFrames, computeFrameSequence } from '../utils/melChunker';
import { preprocessFrame, type ROI } from '../utils/framePreprocessor';
import { postprocessFrame } from '../utils/framePostprocessor';
import type { ModelLoaderResult } from './useModelLoader';

// Display resolution for generated frames.
// MUST be square to match the source frames (1024x1024 square video).
// The NativeAvatar Skia Canvas uses fit="cover" to crop to the container's 180x240,
// matching exactly how the expo-av Video component crops the idle video.
const DISPLAY_WIDTH = 240;
const DISPLAY_HEIGHT = 240;

interface UseLipSyncOptions {
  gender?: 'male' | 'female';
  models: ModelLoaderResult;
  onSpeakStart?: () => void;
  onPlaybackStart?: () => void; // Fires when audio starts (after all frames generated)
  onSpeakEnd?: () => void;
  onError?: (error: Error) => void;
}

export interface UseLipSyncReturn {
  speak: (text: string) => Promise<void>;
  speakWithAudio: (wavBase64: string) => Promise<void>;
  speakWithAudioAndMel: (wavBase64: string, melBase64: string, melTimeSteps: number, melChannels: number) => Promise<void>;
  stop: () => void;
  isReady: boolean;
  isGenerating: boolean;  // True while generating frames (before audio starts)
  isSpeaking: boolean;    // True while audio is playing
  currentFrame: Uint8Array | null;
  frameWidth: number;
  frameHeight: number;
}

/**
 * Resize RGBA frame to display dimensions using bilinear interpolation.
 */
function resizeFrame(
  src: Uint8Array,
  srcW: number,
  srcH: number,
  dstW: number,
  dstH: number,
): Uint8Array {
  const dst = new Uint8Array(dstW * dstH * 4);
  const xRatio = srcW / dstW;
  const yRatio = srcH / dstH;

  for (let y = 0; y < dstH; y++) {
    const srcY = y * yRatio;
    const y0 = Math.floor(srcY);
    const y1 = Math.min(y0 + 1, srcH - 1);
    const fy = srcY - y0;

    for (let x = 0; x < dstW; x++) {
      const srcX = x * xRatio;
      const x0 = Math.floor(srcX);
      const x1 = Math.min(x0 + 1, srcW - 1);
      const fx = srcX - x0;

      for (let c = 0; c < 4; c++) {
        const v00 = src[(y0 * srcW + x0) * 4 + c];
        const v10 = src[(y0 * srcW + x1) * 4 + c];
        const v01 = src[(y1 * srcW + x0) * 4 + c];
        const v11 = src[(y1 * srcW + x1) * 4 + c];

        dst[(y * dstW + x) * 4 + c] = Math.round(
          v00 * (1 - fx) * (1 - fy) +
          v10 * fx * (1 - fy) +
          v01 * (1 - fx) * fy +
          v11 * fx * fy,
        );
      }
    }
  }

  return dst;
}

export const useLipSync = (options: UseLipSyncOptions): UseLipSyncReturn => {
  const { models, onSpeakStart, onSpeakEnd, onError } = options;

  const [isSpeaking, setIsSpeaking] = useState(false);
  const [isGenerating, setIsGenerating] = useState(false);
  const [currentFrame, setCurrentFrame] = useState<Uint8Array | null>(null);

  const isMountedRef = useRef(true);
  const isProcessingRef = useRef(false);
  const soundRef = useRef<Audio.Sound | null>(null);
  const playbackIntervalRef = useRef<ReturnType<typeof setInterval> | null>(null);
  const generationIdRef = useRef(0);
  const optionsRef = useRef(options);
  optionsRef.current = options;

  // Cleanup on unmount
  useEffect(() => {
    isMountedRef.current = true;
    return () => {
      isMountedRef.current = false;
      isProcessingRef.current = false;
      if (playbackIntervalRef.current) {
        clearInterval(playbackIntervalRef.current);
        playbackIntervalRef.current = null;
      }
      if (soundRef.current) {
        soundRef.current.stopAsync().catch(() => {});
        soundRef.current.unloadAsync().catch(() => {});
        soundRef.current = null;
      }
    };
  }, []);

  const stop = useCallback(() => {
    isProcessingRef.current = false;
    generationIdRef.current++;

    if (playbackIntervalRef.current) {
      clearInterval(playbackIntervalRef.current);
      playbackIntervalRef.current = null;
    }

    if (soundRef.current) {
      soundRef.current.stopAsync().catch(() => {});
      soundRef.current.unloadAsync().catch(() => {});
      soundRef.current = null;
    }

    if (isMountedRef.current) {
      setIsSpeaking(false);
      setIsGenerating(false);
      setCurrentFrame(null);
    }
  }, []);

  /**
   * Frames-first pipeline:
   * 1. Generate ALL frames (audio file written in parallel)
   * 2. Start audio + frame display simultaneously
   */
  const runPipeline = useCallback(async (
    wavBase64: string,
    melData: Float32Array,
    melTimeSteps: number,
  ) => {
    const pipelineStart = Date.now();
    const genId = generationIdRef.current;

    if (isMountedRef.current) {
      setIsGenerating(true);
      setIsSpeaking(true);
    }
    optionsRef.current.onSpeakStart?.();

    // Calculate frame sequence + mel chunks
    const totalFrames = computeTotalFrames(melTimeSteps);
    const frameSequence = computeFrameSequence(totalFrames, models.frameCount);
    console.log(`[LipSync] Will generate ${totalFrames} frames (mel timeSteps=${melTimeSteps})`);

    const melChunks: Float32Array[] = [];
    for (let i = 0; i < totalFrames; i++) {
      melChunks.push(getMelChunk(melData, melTimeSteps, i));
    }

    // Decode only the frame pixels needed for this sentence (on-demand via Skia)
    // This avoids pre-decoding all frames upfront (~156MB memory spike)
    const uniqueFrameIndices = [...new Set(frameSequence)];
    const framePixelCache = new Map<number, { rgba: Uint8Array; width: number; height: number }>();
    try {
      const { Skia } = require('@shopify/react-native-skia');
      for (const idx of uniqueFrameIndices) {
        const frameInfo = models.frameImages.get(idx);
        if (!frameInfo) continue;
        // Use pre-decoded if available, otherwise decode on-demand
        if (frameInfo.rgba) {
          framePixelCache.set(idx, { rgba: frameInfo.rgba, width: frameInfo.width, height: frameInfo.height });
          continue;
        }
        try {
          const base64 = await readAsStringAsync(frameInfo.uri, { encoding: EncodingType.Base64 });
          const data = Skia.Data.fromBase64(base64);
          const image = Skia.Image.MakeImageFromEncoded(data);
          if (image) {
            const w = image.width();
            const h = image.height();
            const pixels = image.readPixels(0, 0, { width: w, height: h, colorType: 4, alphaType: 1 });
            if (pixels) {
              framePixelCache.set(idx, { rgba: new Uint8Array(pixels), width: w, height: h });
            }
          }
        } catch (e: any) {
          console.warn(`[LipSync] Frame ${idx} decode failed:`, e.message);
        }
      }
    } catch (skiaErr: any) {
      console.warn('[LipSync] Skia not available:', skiaErr.message);
    }
    console.log(`[LipSync] Decoded ${framePixelCache.size}/${uniqueFrameIndices.length} frame pixels on-demand`);

    // Pre-resize source frames to display resolution
    const displayFrameCache = new Map<number, Uint8Array>();
    for (const [idx, pixels] of framePixelCache) {
      if (pixels.width !== DISPLAY_WIDTH || pixels.height !== DISPLAY_HEIGHT) {
        displayFrameCache.set(idx, resizeFrame(pixels.rgba, pixels.width, pixels.height, DISPLAY_WIDTH, DISPLAY_HEIGHT));
      } else {
        displayFrameCache.set(idx, pixels.rgba);
      }
    }

    // Write audio file in parallel with frame generation
    const tempAudioPath = `${cacheDirectory}lipsync_${Date.now()}.wav`;
    const audioFileReady = writeAsStringAsync(tempAudioPath, wavBase64, {
      encoding: EncodingType.Base64,
    });

    // Find a valid fallback frame index (first one with both pixels and landmarks)
    let fallbackIndex = -1;
    for (const idx of uniqueFrameIndices) {
      if (framePixelCache.has(idx) && models.landmarks.has(idx)) {
        fallbackIndex = idx;
        break;
      }
    }
    console.log(`[LipSync] Fallback source frame: ${fallbackIndex}, available pixels: ${framePixelCache.size}, landmarks: ${models.landmarks.size}`);

    // Generate ALL frames
    const generatedFrames: (Uint8Array | null)[] = new Array(totalFrames).fill(null);
    let generatedCount = 0;
    let skippedCount = 0;
    const preprocessCache = new Map<number, { imgBatch: Float32Array; roi: ROI }>();

    let preprocessTime = 0, tfliteTime = 0, postprocessTime = 0;
    const genStart = Date.now();

    for (let i = 0; i < totalFrames && genId === generationIdRef.current; i++) {
      let imageIndex = frameSequence[i];

      // If this source frame is missing data, fall back to nearest available
      let framePixels = framePixelCache.get(imageIndex);
      let frameLandmarks = models.landmarks.get(imageIndex);

      if (!framePixels || !frameLandmarks) {
        if (fallbackIndex >= 0) {
          imageIndex = fallbackIndex;
          framePixels = framePixelCache.get(imageIndex);
          frameLandmarks = models.landmarks.get(imageIndex);
        }
        if (!framePixels || !frameLandmarks) {
          skippedCount++;
          continue;
        }
      }

      try {
        // Preprocess (cached per source frame)
        let t0 = Date.now();
        let cached = preprocessCache.get(imageIndex);
        if (!cached) {
          cached = preprocessFrame(
            framePixels.rgba,
            framePixels.width,
            framePixels.height,
            frameLandmarks,
          );
          preprocessCache.set(imageIndex, cached);
        }
        preprocessTime += Date.now() - t0;

        // TFLite inference (async — runs on native thread, JS thread is free for GC)
        t0 = Date.now();
        let facegenOutput: Float32Array;
        try {
          const outputs = await models.facegenModel.run([cached.imgBatch, melChunks[i]]);
          facegenOutput = new Float32Array(outputs[0]);
        } catch (inferenceError: any) {
          console.warn(`[LipSync] TFLite inference failed for frame ${i} (src=${imageIndex}):`, inferenceError.message);
          skippedCount++;
          continue;
        }
        tfliteTime += Date.now() - t0;

        // Postprocess at display resolution
        t0 = Date.now();
        const displayPixels = displayFrameCache.get(imageIndex);
        if (displayPixels) {
          const scaleX = DISPLAY_WIDTH / framePixels.width;
          const scaleY = DISPLAY_HEIGHT / framePixels.height;
          const displayRoi: ROI = {
            x: Math.round(cached.roi.x * scaleX),
            y: Math.round(cached.roi.y * scaleY),
            width: Math.round(cached.roi.width * scaleX),
            height: Math.round(cached.roi.height * scaleY),
          };

          generatedFrames[i] = postprocessFrame(
            facegenOutput,
            displayPixels,
            DISPLAY_WIDTH,
            DISPLAY_HEIGHT,
            displayRoi,
          );
        }
        postprocessTime += Date.now() - t0;
        generatedCount++;
      } catch (frameError: any) {
        console.warn(`[LipSync] Frame ${i} failed:`, frameError.message);
        skippedCount++;
      }

      // await run() already yields to the event loop on every frame
    }

    const genElapsed = Date.now() - genStart;
    const perFrame = generatedCount > 0 ? (genElapsed / generatedCount).toFixed(1) : '?';
    const delegate = models.facegenModel?.delegate || 'unknown';
    console.log(`[LipSync] Generated ${generatedCount}/${totalFrames} frames in ${genElapsed}ms (${perFrame}ms/frame, delegate=${delegate}, skipped=${skippedCount}, cancelled=${genId !== generationIdRef.current})`);
    console.log(`[LipSync] Timing: preprocess=${preprocessTime}ms, tflite=${tfliteTime}ms, postprocess=${postprocessTime}ms`);

    if (genId !== generationIdRef.current) return;
    if (isMountedRef.current) {
      setIsGenerating(false);
    }

    // === Synchronized playback ===
    console.log('[LipSync] Starting synchronized playback...');

    // Wait for audio file (should already be done since generation took longer)
    await audioFileReady;

    await Audio.setAudioModeAsync({
      playsInSilentModeIOS: true,
      staysActiveInBackground: false,
      shouldDuckAndroid: true,
    });

    const { sound } = await Audio.Sound.createAsync(
      { uri: tempAudioPath },
      { shouldPlay: true, volume: 1.0 },
    );
    soundRef.current = sound;

    const audioDurationMs = (wavBase64.length * 3 / 4 - 44) / (22050 * 2) * 1000;
    console.log(`[LipSync] Audio playing: ~${audioDurationMs.toFixed(0)}ms`);
    console.log(`[LipSync] Total pipeline: ${Date.now() - pipelineStart}ms (gen: ${genElapsed}ms)`);

    // Notify that audio playback has started (all frames done, safe to prefetch next)
    optionsRef.current.onPlaybackStart?.();

    // Frame display timer — all frames are pre-generated, JS thread is free
    const frameDuration = totalFrames > 0 ? audioDurationMs / totalFrames : 100;
    const playbackStartTime = Date.now();
    let lastFrameIdx = -1;
    let lastValidFrame: Uint8Array | null = null;

    if (generatedCount > 0) {
      playbackIntervalRef.current = setInterval(() => {
        if (!isProcessingRef.current) {
          if (playbackIntervalRef.current) {
            clearInterval(playbackIntervalRef.current);
            playbackIntervalRef.current = null;
          }
          return;
        }

        const elapsed = Date.now() - playbackStartTime;

        // Clear overlay as soon as frames are exhausted (don't wait for didJustFinish)
        if (elapsed >= audioDurationMs) {
          if (playbackIntervalRef.current) {
            clearInterval(playbackIntervalRef.current);
            playbackIntervalRef.current = null;
          }
          if (isMountedRef.current) {
            setCurrentFrame(null);
          }
          return;
        }

        const targetFrame = Math.min(
          Math.max(0, Math.floor(elapsed / frameDuration)),
          totalFrames - 1,
        );

        if (targetFrame !== lastFrameIdx) {
          lastFrameIdx = targetFrame;
          // Use target frame if available, otherwise hold the last valid frame
          const frame = generatedFrames[targetFrame];
          if (frame) {
            lastValidFrame = frame;
          }
          if (lastValidFrame && isMountedRef.current) {
            setCurrentFrame(lastValidFrame);
          }
        }
      }, 16); // ~60fps check rate
    }

    // Monitor audio playback completion
    sound.setOnPlaybackStatusUpdate((status) => {
      if (status.isLoaded && status.didJustFinish) {
        console.log('[LipSync] Audio playback finished');
        isProcessingRef.current = false;

        if (playbackIntervalRef.current) {
          clearInterval(playbackIntervalRef.current);
          playbackIntervalRef.current = null;
        }

        sound.unloadAsync().catch(() => {});
        deleteAsync(tempAudioPath, { idempotent: true }).catch(() => {});
        if (soundRef.current === sound) {
          soundRef.current = null;
        }

        if (isMountedRef.current) {
          setIsSpeaking(false);
          setIsGenerating(false);
          setCurrentFrame(null);
        }
        optionsRef.current.onSpeakEnd?.();
      }
    });

    // Safety timeout
    setTimeout(() => {
      if (isProcessingRef.current && soundRef.current === sound) {
        console.log('[LipSync] Safety timeout reached, forcing cleanup');
        stop();
        optionsRef.current.onSpeakEnd?.();
      }
    }, audioDurationMs + 10000);
  }, [models, stop]);

  /**
   * Speak with pre-computed mel (from WebView ONNX).
   * Fastest path — no mel computation in RN.
   */
  const speakWithAudioAndMel = useCallback(async (
    wavBase64: string,
    melBase64: string,
    melTimeSteps: number,
    _melChannels: number,
  ) => {
    if (!models.isReady) {
      console.warn('[LipSync] Models not ready for speakWithAudioAndMel');
      return;
    }

    stop();
    isProcessingRef.current = true;

    try {
      console.log(`[LipSync] Starting frames-first pipeline with pre-computed mel (${melTimeSteps} timeSteps)`);

      // Decode mel from base64
      const binaryStr = atob(melBase64);
      const melBytes = new Uint8Array(binaryStr.length);
      for (let i = 0; i < binaryStr.length; i++) {
        melBytes[i] = binaryStr.charCodeAt(i);
      }
      const melData = new Float32Array(melBytes.buffer);
      console.log(`[LipSync] Mel decoded: ${melData.length} floats`);

      await runPipeline(wavBase64, melData, melTimeSteps);
    } catch (err: any) {
      console.error('[LipSync] Pipeline error:', err.message);
      isProcessingRef.current = false;
      if (isMountedRef.current) {
        setIsSpeaking(false);
        setIsGenerating(false);
        setCurrentFrame(null);
      }
      optionsRef.current.onError?.(err);
    }
  }, [models, stop, runPipeline]);

  /**
   * Speak with pre-synthesized audio only (no mel).
   * Falls back to JS mel computation (slower).
   */
  const speakWithAudio = useCallback(async (wavBase64: string) => {
    if (!models.isReady) {
      console.warn('[LipSync] Models not ready for speakWithAudio');
      return;
    }

    stop();
    isProcessingRef.current = true;

    try {
      console.log('[LipSync] Starting frames-first pipeline (JS mel fallback)');

      const audioSamples = base64ToFloat32Array(wavBase64);
      console.log(`[LipSync] Audio decoded: ${audioSamples.length} samples`);

      // Compute mel in JS (slower but works as fallback)
      console.log('[LipSync] Computing mel spectrogram in JS...');
      const melResult = computeMelSpectrogram(audioSamples);
      console.log(`[LipSync] JS mel computed: ${melResult.timeSteps} timeSteps`);

      await runPipeline(wavBase64, melResult.data, melResult.timeSteps);
    } catch (err: any) {
      console.error('[LipSync] Pipeline error:', err.message);
      isProcessingRef.current = false;
      if (isMountedRef.current) {
        setIsSpeaking(false);
        setIsGenerating(false);
        setCurrentFrame(null);
      }
      optionsRef.current.onError?.(err);
    }
  }, [models, stop, runPipeline]);

  // speak() is unused in hybrid mode but kept for API compatibility
  const speak = useCallback(async (_text: string) => {
    console.warn('[LipSync] speak() called — use speakWithAudio or speakWithAudioAndMel instead');
  }, []);

  return {
    speak,
    speakWithAudio,
    speakWithAudioAndMel,
    stop,
    isReady: models.isReady,
    isGenerating,
    isSpeaking,
    currentFrame,
    frameWidth: DISPLAY_WIDTH,
    frameHeight: DISPLAY_HEIGHT,
  };
};

export default useLipSync;
