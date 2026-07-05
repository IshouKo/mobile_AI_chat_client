/**
 * Model Loader Hook
 *
 * Downloads and caches TFLite model + assets (TFLite failure is non-fatal).
 * Handles:
 * - facegen_v2_ultra_mini.tflite (per-avatar face generation)
 * - Landmark files (.lms)
 * - Source frame images (.jpg)
 *
 * Mel spectrogram is now computed in pure JS (see melSpectrogram.ts),
 * so ONNX is no longer needed.
 */

import { useState, useEffect, useRef, useCallback } from 'react';
import { Platform } from 'react-native';
import {
  documentDirectory,
  makeDirectoryAsync,
  getInfoAsync,
  downloadAsync,
  readAsStringAsync,
} from 'expo-file-system/legacy';
import { ENV } from '../config/env';
import type { Landmark } from '../utils/framePreprocessor';

const ASSET_SERVER = ENV.API_BASE_URL;
const MODEL_CACHE_DIR = `${documentDirectory}ml-models/`;

interface ModelLoaderOptions {
  gender?: 'male' | 'female';
  avatarAssetPath?: string | null;
}

interface FrameImageData {
  uri: string;
  width: number;
  height: number;
  rgba?: Uint8Array;  // Pre-decoded RGBA pixel data
}

export interface ModelLoaderResult {
  facegenModel: any | null;         // TFLite model
  landmarks: Map<number, Landmark[]>;
  frameImages: Map<number, FrameImageData>;
  frameCount: number;
  isReady: boolean;
  isLoading: boolean;
  error: string | null;
  reload: () => void;
}

/**
 * Parse landmark text file to array of {x, y} points.
 */
function parseLandmarks(text: string): Landmark[] {
  const points: Landmark[] = [];
  const lines = text.trim().split('\n');
  for (const line of lines) {
    const parts = line.trim().split(/\s+/);
    if (parts.length >= 2) {
      points.push({
        x: Math.round(parseFloat(parts[0])),
        y: Math.round(parseFloat(parts[1])),
      });
    }
  }
  return points;
}

/**
 * Ensure a local directory exists.
 */
async function ensureDir(dir: string): Promise<void> {
  const info = await getInfoAsync(dir);
  if (!info.exists) {
    await makeDirectoryAsync(dir, { intermediates: true });
  }
}

/**
 * Download a file if not already cached. Returns local file path.
 */
async function downloadIfNeeded(remotePath: string, localName: string): Promise<string> {
  const localPath = MODEL_CACHE_DIR + localName;
  const localDir = localPath.substring(0, localPath.lastIndexOf('/'));
  await ensureDir(localDir);

  const info = await getInfoAsync(localPath);
  if (info.exists) {
    return localPath;
  }

  const remoteUrl = ASSET_SERVER + remotePath;
  console.log(`[ModelLoader] Downloading: ${remoteUrl}`);
  const result = await downloadAsync(remoteUrl, localPath);

  if (result.status !== 200) {
    throw new Error(`Failed to download ${remotePath}: HTTP ${result.status}`);
  }

  return localPath;
}

export const useModelLoader = (options: ModelLoaderOptions = {}): ModelLoaderResult => {
  const { gender = 'female', avatarAssetPath } = options;

  const [facegenModel, setFacegenModel] = useState<any>(null);
  const [landmarks, setLandmarks] = useState<Map<number, Landmark[]>>(new Map());
  const [frameImages, setFrameImages] = useState<Map<number, FrameImageData>>(new Map());
  const [frameCount, setFrameCount] = useState(0);
  const [isReady, setIsReady] = useState(false);
  const [isLoading, setIsLoading] = useState(false);
  const [error, setError] = useState<string | null>(null);
  const [reloadTrigger, setReloadTrigger] = useState(0);

  const isMountedRef = useRef(true);
  const modelRef = useRef<any>(null);

  const avatarBasePath = avatarAssetPath || (gender === 'male'
    ? '/assets/common/avatars/male-default'
    : '/assets/common/avatars/female-default');

  // Derive a unique cache key from the avatar path (e.g., "cf7", "male-default")
  // Replace non-ASCII characters with hex to avoid native TFLite file path issues
  const rawCacheId = avatarBasePath.split('/').filter(Boolean).pop() || gender;
  const avatarCacheId = rawCacheId.replace(/[^\x20-\x7E]/g, (c) => {
    let hex = '';
    for (let i = 0; i < c.length; i++) hex += c.charCodeAt(i).toString(16);
    return hex;
  });

  const reload = useCallback(() => {
    setReloadTrigger(prev => prev + 1);
  }, []);

  useEffect(() => {
    isMountedRef.current = true;
    let cancelled = false;

    const loadModels = async () => {
      setIsLoading(true);
      setIsReady(false);
      setError(null);

      try {
        console.log('[ModelLoader] Starting model loading...');
        console.log('[ModelLoader] Avatar path:', avatarBasePath);

        // Step 1: Download TFLite facegen model
        console.log('[ModelLoader] Step 1: Downloading facegen TFLite...');
        const facegenPath = await downloadIfNeeded(
          `${avatarBasePath}/face/facegen_v2_ultra_mini.tflite`,
          `avatar/${avatarCacheId}/facegen.tflite`,
        );
        if (cancelled) return;
        console.log('[ModelLoader] TFLite model cached at:', facegenPath);

        // Step 2: Load TFLite model (try NNAPI delegate for hardware acceleration)
        // Non-fatal: if TFLite fails, lip sync won't work but chat still functions
        console.log('[ModelLoader] Step 2: Loading TFLite model...');
        let tfliteModel: any = null;
        try {
          const { loadTensorflowModel } = require('react-native-fast-tflite');
          // NNAPI is not compatible with facegen_v2_ultra_mini.tflite:
          // - On emulators: hangs indefinitely, blocks JS thread
          // - On real devices: loads but inference returns undefined outputs
          // Use CPU delegate only, which works reliably everywhere.
          const delegates = ['default'] as const;
          const DELEGATE_TIMEOUT = 15000; // 15s timeout
          for (const delegate of delegates) {
            try {
              console.log(`[ModelLoader] Trying TFLite delegate: ${delegate}`);
              tfliteModel = await Promise.race([
                loadTensorflowModel({ url: facegenPath }, delegate),
                new Promise((_, reject) =>
                  setTimeout(() => reject(new Error(`Timeout after ${DELEGATE_TIMEOUT}ms`)), DELEGATE_TIMEOUT),
                ),
              ]);
              console.log(`[ModelLoader] TFLite model loaded with delegate: ${delegate}`);
              break;
            } catch (delegateErr: any) {
              console.warn(`[ModelLoader] Delegate '${delegate}' failed:`, delegateErr.message);
            }
          }
          if (!tfliteModel) {
            console.warn('[ModelLoader] All TFLite delegates failed — lip sync disabled');
          } else {
            // Log input/output info
            if (tfliteModel.inputs) {
              tfliteModel.inputs.forEach((input: any, i: number) => {
                console.log(`[ModelLoader] TFLite input[${i}]: ${input.name} shape=${JSON.stringify(input.shape)}`);
              });
            }
          }
        } catch (tfliteError: any) {
          console.warn('[ModelLoader] TFLite load failed (non-fatal):', tfliteError.message);
        }
        if (cancelled) return;

        // Step 3: Load landmarks
        console.log('[ModelLoader] Step 3: Loading landmarks...');
        const loadedLandmarks = new Map<number, Landmark[]>();
        const landmarksDir = `${avatarBasePath}/face/landmarks`;

        for (let i = 0; i < 100; i++) {
          try {
            const lmsLocalName = `avatar/${avatarCacheId}/landmarks/${i}.lms`;
            const lmsPath = await downloadIfNeeded(`${landmarksDir}/${i}.lms`, lmsLocalName);
            const text = await readAsStringAsync(lmsPath);

            // Check if we got an HTML error page instead of landmark data
            if (text.includes('<!DOCTYPE') || text.includes('<html')) break;

            const points = parseLandmarks(text);
            if (points.length > 0) {
              loadedLandmarks.set(i, points);
            }
          } catch {
            break; // Stop when we run out of landmark files
          }
        }

        if (cancelled) return;
        const loadedFrameCount = loadedLandmarks.size;
        console.log(`[ModelLoader] Loaded ${loadedFrameCount} landmarks`);

        if (loadedFrameCount === 0) {
          throw new Error('No landmarks loaded — cannot generate lip-sync frames');
        }

        // Step 4: Download frame images
        console.log('[ModelLoader] Step 4: Downloading frame images...');
        const loadedFrameImages = new Map<number, FrameImageData>();
        const framesDir = `${avatarBasePath}/face/full_body_img_10fps`;

        for (let i = 0; i < loadedFrameCount; i++) {
          try {
            const framePath = await downloadIfNeeded(
              `${framesDir}/${i}.jpg`,
              `avatar/${avatarCacheId}/frames/${i}.jpg`,
            );
            loadedFrameImages.set(i, {
              uri: framePath,
              width: 0,  // Will be determined when loading pixel data
              height: 0,
            });
          } catch (e: any) {
            console.warn(`[ModelLoader] Frame ${i} download failed:`, e.message);
            break;
          }
        }
        if (cancelled) return;
        console.log(`[ModelLoader] Downloaded ${loadedFrameImages.size} frame images`);

        // Skia pre-decode skipped — frames are decoded on-demand in useLipSync
        // to avoid ~156MB memory spike (39 frames × 1024×1024 × 4 bytes)

        // All models loaded successfully
        if (isMountedRef.current && !cancelled) {
          modelRef.current = tfliteModel;
          setFacegenModel(tfliteModel);
          setLandmarks(loadedLandmarks);
          setFrameImages(loadedFrameImages);
          setFrameCount(loadedFrameCount);
          setIsReady(true);
          setIsLoading(false);
          console.log('[ModelLoader] All models loaded successfully');
        } else if (tfliteModel) {
          // Component unmounted during loading — release the model immediately
          console.log('[ModelLoader] Unmounted during load, releasing TFLite model');
          try { tfliteModel.close?.(); } catch (_) {}
        }
      } catch (err: any) {
        console.error('[ModelLoader] Error:', err.message);
        if (isMountedRef.current && !cancelled) {
          setError(err.message);
          setIsLoading(false);
        }
      }
    };

    loadModels();

    return () => {
      cancelled = true;
      isMountedRef.current = false;
      // Release TFLite model to prevent memory leaks across chat sessions
      if (modelRef.current) {
        console.log('[ModelLoader] Cleanup: releasing TFLite model');
        try { modelRef.current.close?.(); } catch (_) {}
        modelRef.current = null;
      }
      setFacegenModel(null);
      setLandmarks(new Map());
      setFrameImages(new Map());
      setFrameCount(0);
      setIsReady(false);
    };
  }, [gender, avatarBasePath, reloadTrigger]);

  return {
    facegenModel,
    landmarks,
    frameImages,
    frameCount,
    isReady,
    isLoading,
    error,
    reload,
  };
};

export default useModelLoader;
