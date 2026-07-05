/**
 * Asset Cache Manager
 *
 * Downloads and caches all assets needed for lip sync and TTS locally.
 * After initial download, the app works completely offline.
 */

import {
  documentDirectory,
  makeDirectoryAsync,
  getInfoAsync,
  deleteAsync,
  readAsStringAsync,
  createDownloadResumable,
  downloadAsync,
} from 'expo-file-system/legacy';
import AsyncStorage from '@react-native-async-storage/async-storage';

import { ENV } from '../config/env';

const getAssetServer = () => ENV.API_BASE_URL;
const CACHE_DIR = `${documentDirectory}asset-cache/`;
const CACHE_VERSION = '1.0';

// Common assets that are shared across all avatars
const COMMON_ASSETS = [
  // ONNX Runtime
  { path: '/assets/common/packages/onnxruntime/ort.min.js', name: 'onnx/ort.min.js' },
  { path: '/assets/common/packages/onnxruntime/ort-wasm.wasm', name: 'onnx/ort-wasm.wasm' },
  { path: '/assets/common/packages/onnxruntime/ort-wasm-simd.wasm', name: 'onnx/ort-wasm-simd.wasm' },
  { path: '/assets/common/packages/onnxruntime/ort-wasm-threaded.wasm', name: 'onnx/ort-wasm-threaded.wasm' },
  // Mel spectrogram model
  { path: '/assets/common/packages/udh/stft_mel.onnx', name: 'models/stft_mel.onnx' },
  // TFLite WASM
  { path: '/assets/common/packages/tflite/tfjs-tflite-0.9/tflite_web_api_cc_simd.wasm', name: 'tflite/tflite_web_api_cc_simd.wasm' },
  { path: '/assets/common/packages/tflite/tfjs-tflite-0.9/tflite_web_api_cc.wasm', name: 'tflite/tflite_web_api_cc.wasm' },
  // processFrame WASM
  { path: '/assets/common/wasm/processFrame/processFrameDynamicCustom.js', name: 'wasm/processFrameDynamicCustom.js' },
  { path: '/assets/common/wasm/processFrame/processFrameDynamicCustom.wasm', name: 'wasm/processFrameDynamicCustom.wasm' },
];

// TTS assets per gender
const TTS_ASSETS = {
  female: [
    { path: '/assets/common/avatars/female-default/voice/mb_istft_vits_example.js', name: 'tts/female/mb_istft_vits_example.js' },
    { path: '/assets/common/avatars/female-default/voice/mb_istft_vits_example.wasm', name: 'tts/female/mb_istft_vits_example.wasm' },
    { path: '/assets/common/avatars/female-default/voice/mb_istft_vits_example.data', name: 'tts/female/mb_istft_vits_example.data' },
  ],
  male: [
    { path: '/assets/common/avatars/male-default/voice/mb_istft_vits_example.js', name: 'tts/male/mb_istft_vits_example.js' },
    { path: '/assets/common/avatars/male-default/voice/mb_istft_vits_example.wasm', name: 'tts/male/mb_istft_vits_example.wasm' },
    { path: '/assets/common/avatars/male-default/voice/mb_istft_vits_example.data', name: 'tts/male/mb_istft_vits_example.data' },
  ],
};

// Avatar-specific assets (template - replace {avatarPath} with actual path)
function getAvatarAssets(avatarBasePath: string) {
  return [
    { path: `${avatarBasePath}/face/facegen_v2_ultra_mini.tflite`, name: 'avatar/facegen.tflite' },
    { path: `${avatarBasePath}/face/full_body_video_10fps.mp4`, name: 'avatar/video.mp4' },
    // Landmarks will be handled separately (0.lms to 99.lms)
  ];
}

interface DownloadProgress {
  phase: 'common' | 'tts' | 'avatar';
  file: string;
  fileIndex: number;
  totalFiles: number;
  progress: number;
}

type ProgressCallback = (progress: DownloadProgress) => void;

/**
 * Get local path for a cached asset
 */
export function getLocalAssetPath(name: string): string {
  return CACHE_DIR + name;
}

/**
 * Check if an asset is cached
 */
export async function isAssetCached(name: string): Promise<boolean> {
  const localPath = getLocalAssetPath(name);
  const info = await getInfoAsync(localPath);
  return info.exists;
}

/**
 * Check if common assets are all cached
 */
export async function areCommonAssetsCached(): Promise<boolean> {
  for (const asset of COMMON_ASSETS) {
    if (!(await isAssetCached(asset.name))) {
      return false;
    }
  }
  return true;
}

/**
 * Check if TTS assets for a gender are cached
 */
export async function areTTSAssetsCached(gender: 'male' | 'female'): Promise<boolean> {
  const assets = TTS_ASSETS[gender];
  for (const asset of assets) {
    if (!(await isAssetCached(asset.name))) {
      return false;
    }
  }
  return true;
}

/**
 * Download a single asset
 */
async function downloadAsset(
  remotePath: string,
  localName: string,
  onProgress?: (progress: number) => void
): Promise<boolean> {
  try {
    const localPath = getLocalAssetPath(localName);
    const localDir = localPath.substring(0, localPath.lastIndexOf('/'));

    // Create directory if needed
    await makeDirectoryAsync(localDir, { intermediates: true });

    const remoteUrl = getAssetServer() + remotePath;
    console.log(`[AssetCache] Downloading: ${remoteUrl} -> ${localPath}`);

    const downloadResumable = createDownloadResumable(
      remoteUrl,
      localPath,
      {},
      (downloadProgress) => {
        const progress = downloadProgress.totalBytesWritten / downloadProgress.totalBytesExpectedToWrite;
        onProgress?.(progress);
      }
    );

    const result = await downloadResumable.downloadAsync();

    if (!result || result.status !== 200) {
      console.error(`[AssetCache] Failed to download ${remotePath}: HTTP ${result?.status}`);
      return false;
    }

    console.log(`[AssetCache] Downloaded: ${localName}`);
    return true;
  } catch (error) {
    console.error(`[AssetCache] Error downloading ${remotePath}:`, error);
    return false;
  }
}

/**
 * Download common assets (ONNX, TFLite, WASM)
 */
export async function downloadCommonAssets(onProgress?: ProgressCallback): Promise<boolean> {
  console.log('[AssetCache] Downloading common assets...');

  for (let i = 0; i < COMMON_ASSETS.length; i++) {
    const asset = COMMON_ASSETS[i];

    // Skip if already cached
    if (await isAssetCached(asset.name)) {
      console.log(`[AssetCache] Already cached: ${asset.name}`);
      continue;
    }

    const success = await downloadAsset(asset.path, asset.name, (progress) => {
      onProgress?.({
        phase: 'common',
        file: asset.name,
        fileIndex: i + 1,
        totalFiles: COMMON_ASSETS.length,
        progress,
      });
    });

    if (!success) {
      return false;
    }
  }

  return true;
}

/**
 * Download TTS assets for a gender
 */
export async function downloadTTSAssets(
  gender: 'male' | 'female',
  onProgress?: ProgressCallback
): Promise<boolean> {
  console.log(`[AssetCache] Downloading TTS assets for ${gender}...`);

  const assets = TTS_ASSETS[gender];

  for (let i = 0; i < assets.length; i++) {
    const asset = assets[i];

    // Skip if already cached
    if (await isAssetCached(asset.name)) {
      console.log(`[AssetCache] Already cached: ${asset.name}`);
      continue;
    }

    const success = await downloadAsset(asset.path, asset.name, (progress) => {
      onProgress?.({
        phase: 'tts',
        file: asset.name,
        fileIndex: i + 1,
        totalFiles: assets.length,
        progress,
      });
    });

    if (!success) {
      return false;
    }
  }

  return true;
}

/**
 * Read a cached asset as text
 */
export async function readCachedAssetText(name: string): Promise<string | null> {
  try {
    const localPath = getLocalAssetPath(name);
    const content = await readAsStringAsync(localPath);
    return content;
  } catch (error) {
    console.error(`[AssetCache] Error reading ${name}:`, error);
    return null;
  }
}

/**
 * Read a cached asset as base64
 */
export async function readCachedAssetBase64(name: string): Promise<string | null> {
  try {
    const localPath = getLocalAssetPath(name);
    const content = await readAsStringAsync(localPath, { encoding: 'base64' });
    return content;
  } catch (error) {
    console.error(`[AssetCache] Error reading ${name}:`, error);
    return null;
  }
}

/**
 * Get cached TTS file contents for a gender
 * Note: Only returns JS and WASM (small files). The large .data file uses HTTP cache.
 */
export async function getCachedTTSData(gender: 'male' | 'female'): Promise<{
  jsContent: string;
  wasmBase64: string;
  dataBase64: string | null; // null = use HTTP cache for .data file
} | null> {
  try {
    const prefix = `tts/${gender}/`;

    const jsContent = await readCachedAssetText(prefix + 'mb_istft_vits_example.js');
    if (!jsContent) return null;

    console.log('[AssetCache] Reading WASM file...');
    const wasmBase64 = await readCachedAssetBase64(prefix + 'mb_istft_vits_example.wasm');
    if (!wasmBase64) return null;

    // Skip reading the large .data file into memory (causes OOM on Android)
    // The WebView will fetch it from server and use HTTP cache
    console.log('[AssetCache] Note: Large .data file will use HTTP cache');

    return { jsContent, wasmBase64, dataBase64: null };
  } catch (error) {
    console.error('[AssetCache] Error reading TTS data:', error);
    return null;
  }
}

/**
 * Clear all cached assets
 */
export async function clearAllCache(): Promise<void> {
  try {
    await deleteAsync(CACHE_DIR, { idempotent: true });
    await AsyncStorage.removeItem('asset_cache_status');
    console.log('[AssetCache] All cache cleared');
  } catch (error) {
    console.error('[AssetCache] Error clearing cache:', error);
  }
}

/**
 * Get total cache size in bytes
 */
export async function getCacheSize(): Promise<number> {
  try {
    const info = await getInfoAsync(CACHE_DIR);
    if (info.exists && 'size' in info) {
      return info.size;
    }
    return 0;
  } catch (error) {
    return 0;
  }
}

/**
 * Initialize cache - download all required assets
 */
export async function initializeCache(
  gender: 'male' | 'female',
  onProgress?: ProgressCallback
): Promise<boolean> {
  try {
    // Download common assets first
    const commonSuccess = await downloadCommonAssets(onProgress);
    if (!commonSuccess) {
      console.error('[AssetCache] Failed to download common assets');
      return false;
    }

    // Download TTS assets
    const ttsSuccess = await downloadTTSAssets(gender, onProgress);
    if (!ttsSuccess) {
      console.error('[AssetCache] Failed to download TTS assets');
      return false;
    }

    console.log('[AssetCache] Cache initialization complete');
    return true;
  } catch (error) {
    console.error('[AssetCache] Cache initialization failed:', error);
    return false;
  }
}
