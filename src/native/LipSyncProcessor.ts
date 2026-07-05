import { NativeModules } from 'react-native';
import type { ROI } from '../utils/framePreprocessor';

interface LipSyncProcessorInterface {
  postprocessFrame(
    facegenBase64: string,
    frameBase64: string,
    frameWidth: number,
    frameHeight: number,
    roiX: number,
    roiY: number,
    roiW: number,
    roiH: number,
  ): string;
}

const NativeLipSyncProcessor: LipSyncProcessorInterface | undefined =
  NativeModules.LipSyncProcessor;

const CHUNK = 0x8000; // 32KB chunks for String.fromCharCode

/**
 * Fast Uint8Array to binary string using chunked String.fromCharCode.
 */
function bytesToBinary(bytes: Uint8Array): string {
  const parts: string[] = [];
  for (let i = 0; i < bytes.length; i += CHUNK) {
    const end = Math.min(i + CHUNK, bytes.length);
    parts.push(String.fromCharCode.apply(null, bytes.subarray(i, end) as any));
  }
  return parts.join('');
}

/**
 * Encode a Float32Array to base64 (little-endian, matching native decoder).
 */
function float32ToBase64(arr: Float32Array): string {
  const bytes = new Uint8Array(arr.buffer, arr.byteOffset, arr.byteLength);
  return btoa(bytesToBinary(bytes));
}

/**
 * Encode a Uint8Array to base64.
 */
function uint8ToBase64(arr: Uint8Array): string {
  return btoa(bytesToBinary(arr));
}

/**
 * Decode base64 to Uint8Array.
 */
function base64ToUint8(b64: string): Uint8Array {
  const binary = atob(b64);
  const len = binary.length;
  const bytes = new Uint8Array(len);
  for (let i = 0; i < len; i++) {
    bytes[i] = binary.charCodeAt(i);
  }
  return bytes;
}

/**
 * Run postprocessing natively. Returns null if native module is unavailable.
 */
export function nativePostprocessFrame(
  facegenOutput: Float32Array,
  originalFrame: Uint8Array,
  frameWidth: number,
  frameHeight: number,
  roi: ROI,
): Uint8Array | null {
  if (!NativeLipSyncProcessor) return null;

  try {
    const facegenB64 = float32ToBase64(facegenOutput);
    const frameB64 = uint8ToBase64(originalFrame);

    const resultB64 = NativeLipSyncProcessor.postprocessFrame(
      facegenB64,
      frameB64,
      frameWidth,
      frameHeight,
      roi.x,
      roi.y,
      roi.width,
      roi.height,
    );

    return base64ToUint8(resultB64);
  } catch (e) {
    console.warn('[LipSyncProcessor] Native postprocess failed:', e);
    return null;
  }
}
