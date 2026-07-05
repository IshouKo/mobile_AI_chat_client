/**
 * TTS Model Cache Manager
 *
 * Downloads and caches TTS WASM model files locally to avoid
 * re-downloading the ~190MB model on each app launch.
 */

import {
  documentDirectory,
  makeDirectoryAsync,
  getInfoAsync,
  deleteAsync,
  readAsStringAsync,
  createDownloadResumable,
} from 'expo-file-system/legacy';
import AsyncStorage from '@react-native-async-storage/async-storage';

import { ENV } from '../config/env';

// getAssetServer() is dynamic — use ENV.API_BASE_URL directly where needed
const getAssetServer = () => ENV.API_BASE_URL;
const TTS_CACHE_DIR = `${documentDirectory}tts-cache/`;

// Files needed for TTS (relative to voice directory)
const TTS_FILES = [
  'mb_istft_vits_example.js',
  'mb_istft_vits_example.wasm',
  'mb_istft_vits_example.data',
];

interface CacheStatus {
  isDownloaded: boolean;
  localPath: string | null;
  version: string;
}

interface DownloadProgress {
  file: string;
  progress: number;
  totalFiles: number;
  currentFile: number;
}

type ProgressCallback = (progress: DownloadProgress) => void;

/**
 * Get the cache directory for a specific gender voice
 */
function getVoiceCacheDir(gender: 'male' | 'female'): string {
  return `${TTS_CACHE_DIR}${gender}/`;
}

/**
 * Get the remote voice path for a gender
 */
function getRemoteVoicePath(gender: 'male' | 'female'): string {
  return gender === 'male'
    ? '/assets/common/avatars/male-default/voice/'
    : '/assets/common/avatars/female-default/voice/';
}

/**
 * Get the cache status key for AsyncStorage
 */
function getCacheKey(gender: 'male' | 'female'): string {
  return `tts_cache_${gender}`;
}

/**
 * Check if TTS model is cached for a gender
 */
export async function isTTSCached(gender: 'male' | 'female'): Promise<boolean> {
  try {
    const cacheKey = getCacheKey(gender);
    const statusJson = await AsyncStorage.getItem(cacheKey);

    if (!statusJson) return false;

    const status: CacheStatus = JSON.parse(statusJson);
    if (!status.isDownloaded || !status.localPath) return false;

    // Verify files actually exist
    const cacheDir = getVoiceCacheDir(gender);
    for (const file of TTS_FILES) {
      const fileInfo = await getInfoAsync(cacheDir + file);
      if (!fileInfo.exists) {
        console.log(`[TTSCache] Missing file: ${file}`);
        return false;
      }
    }

    return true;
  } catch (error) {
    console.error('[TTSCache] Error checking cache:', error);
    return false;
  }
}

/**
 * Get local paths for cached TTS files
 */
export async function getCachedTTSPaths(gender: 'male' | 'female'): Promise<{
  jsPath: string;
  wasmDir: string;
} | null> {
  const isCached = await isTTSCached(gender);
  if (!isCached) return null;

  const cacheDir = getVoiceCacheDir(gender);
  return {
    jsPath: cacheDir + 'mb_istft_vits_example.js',
    wasmDir: cacheDir,
  };
}

/**
 * Read the cached JS file content
 */
export async function getCachedJSContent(gender: 'male' | 'female'): Promise<string | null> {
  try {
    const paths = await getCachedTTSPaths(gender);
    if (!paths) return null;

    const content = await readAsStringAsync(paths.jsPath);
    return content;
  } catch (error) {
    console.error('[TTSCache] Error reading JS file:', error);
    return null;
  }
}

/**
 * Download TTS model files for a gender
 */
export async function downloadTTSModel(
  gender: 'male' | 'female',
  onProgress?: ProgressCallback
): Promise<boolean> {
  try {
    const cacheDir = getVoiceCacheDir(gender);
    const remotePath = getRemoteVoicePath(gender);

    console.log(`[TTSCache] Starting download for ${gender} voice`);
    console.log(`[TTSCache] Cache dir: ${cacheDir}`);
    console.log(`[TTSCache] Remote path: ${getAssetServer()}${remotePath}`);

    // Create cache directory
    await makeDirectoryAsync(cacheDir, { intermediates: true });

    // Download each file
    for (let i = 0; i < TTS_FILES.length; i++) {
      const file = TTS_FILES[i];
      const remoteUrl = `${getAssetServer()}${remotePath}${file}`;
      const localPath = `${cacheDir}${file}`;

      console.log(`[TTSCache] Downloading ${file} (${i + 1}/${TTS_FILES.length})`);

      onProgress?.({
        file,
        progress: 0,
        totalFiles: TTS_FILES.length,
        currentFile: i + 1,
      });

      // Use downloadAsync for large files with progress
      const downloadResumable = createDownloadResumable(
        remoteUrl,
        localPath,
        {},
        (downloadProgress) => {
          const progress = downloadProgress.totalBytesWritten / downloadProgress.totalBytesExpectedToWrite;
          onProgress?.({
            file,
            progress,
            totalFiles: TTS_FILES.length,
            currentFile: i + 1,
          });
        }
      );

      const result = await downloadResumable.downloadAsync();

      if (!result || result.status !== 200) {
        throw new Error(`Failed to download ${file}: HTTP ${result?.status}`);
      }

      console.log(`[TTSCache] Downloaded ${file}: ${result.uri}`);
    }

    // Save cache status
    const status: CacheStatus = {
      isDownloaded: true,
      localPath: cacheDir,
      version: '1.0',
    };

    await AsyncStorage.setItem(getCacheKey(gender), JSON.stringify(status));

    console.log(`[TTSCache] ${gender} voice model cached successfully`);
    return true;

  } catch (error) {
    console.error(`[TTSCache] Download failed for ${gender}:`, error);

    // Clean up partial downloads
    try {
      const cacheDir = getVoiceCacheDir(gender);
      await deleteAsync(cacheDir, { idempotent: true });
    } catch (cleanupError) {
      console.error('[TTSCache] Cleanup failed:', cleanupError);
    }

    return false;
  }
}

/**
 * Clear cached TTS model for a gender
 */
export async function clearTTSCache(gender: 'male' | 'female'): Promise<void> {
  try {
    const cacheDir = getVoiceCacheDir(gender);
    await deleteAsync(cacheDir, { idempotent: true });
    await AsyncStorage.removeItem(getCacheKey(gender));
    console.log(`[TTSCache] Cleared cache for ${gender}`);
  } catch (error) {
    console.error('[TTSCache] Error clearing cache:', error);
  }
}

/**
 * Clear all TTS caches
 */
export async function clearAllTTSCache(): Promise<void> {
  await clearTTSCache('male');
  await clearTTSCache('female');
}

/**
 * Get cache size for a gender
 */
export async function getTTSCacheSize(gender: 'male' | 'female'): Promise<number> {
  try {
    const cacheDir = getVoiceCacheDir(gender);
    let totalSize = 0;

    for (const file of TTS_FILES) {
      const fileInfo = await getInfoAsync(cacheDir + file);
      if (fileInfo.exists && 'size' in fileInfo) {
        totalSize += fileInfo.size;
      }
    }

    return totalSize;
  } catch (error) {
    return 0;
  }
}

/**
 * Ensure TTS model is cached (download if not)
 */
export async function ensureTTSCached(
  gender: 'male' | 'female',
  onProgress?: ProgressCallback
): Promise<boolean> {
  const cached = await isTTSCached(gender);
  if (cached) {
    console.log(`[TTSCache] ${gender} voice already cached`);
    return true;
  }

  console.log(`[TTSCache] ${gender} voice not cached, downloading...`);
  return await downloadTTSModel(gender, onProgress);
}

/**
 * Read all cached TTS files for use in WebView
 * Returns base64 encoded data for wasm and data files
 */
export async function readCachedTTSFiles(gender: 'male' | 'female'): Promise<{
  jsContent: string;
  wasmBase64: string;
  dataBase64: string;
} | null> {
  try {
    const cached = await isTTSCached(gender);
    if (!cached) {
      console.log('[TTSCache] Files not cached, cannot read');
      return null;
    }

    const cacheDir = getVoiceCacheDir(gender);
    console.log(`[TTSCache] Reading cached files from ${cacheDir}`);

    // Read JS file as text
    const jsContent = await readAsStringAsync(cacheDir + 'mb_istft_vits_example.js');
    console.log(`[TTSCache] JS file read: ${jsContent.length} chars`);

    // Read WASM file as base64
    const wasmBase64 = await readAsStringAsync(cacheDir + 'mb_istft_vits_example.wasm', {
      encoding: 'base64',
    });
    console.log(`[TTSCache] WASM file read: ${wasmBase64.length} chars (base64)`);

    // Read DATA file as base64 (this is the big one ~190MB -> ~250MB base64)
    console.log('[TTSCache] Reading DATA file (this may take a moment)...');
    const dataBase64 = await readAsStringAsync(cacheDir + 'mb_istft_vits_example.data', {
      encoding: 'base64',
    });
    console.log(`[TTSCache] DATA file read: ${dataBase64.length} chars (base64)`);

    return { jsContent, wasmBase64, dataBase64 };
  } catch (error) {
    console.error('[TTSCache] Error reading cached files:', error);
    return null;
  }
}
