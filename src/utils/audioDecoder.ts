/**
 * Audio Decoder Utility
 *
 * Converts base64 WAV audio to Float32Array for ML processing.
 * Port of WebViewLipSync lines 1778-1811.
 */

/**
 * Decode base64 WAV data to Float32Array of audio samples normalized [-1, 1].
 * Supports 16-bit and 32-bit WAV formats.
 */
export function base64ToFloat32Array(base64: string): Float32Array {
  // Decode base64 to byte array
  const binaryString = atob(base64);
  const bytes = new Uint8Array(binaryString.length);
  for (let i = 0; i < binaryString.length; i++) {
    bytes[i] = binaryString.charCodeAt(i);
  }
  return wavBytesToFloat32Array(bytes);
}

/**
 * Parse WAV header and extract audio samples as Float32Array.
 */
export function wavBytesToFloat32Array(bytes: Uint8Array): Float32Array {
  const dataView = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);

  // Parse WAV header
  const numChannels = dataView.getUint16(22, true);
  const sampleRate = dataView.getUint32(24, true);
  const bitsPerSample = dataView.getUint16(34, true);

  console.log(`[AudioDecoder] WAV: ${sampleRate}Hz, ${bitsPerSample}bit, ${numChannels}ch`);

  const audioDataStart = 44;
  const bytesPerSample = bitsPerSample / 8;
  const numSamples = Math.floor((bytes.length - audioDataStart) / bytesPerSample / numChannels);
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

/**
 * Parse WAV header to extract metadata.
 */
export function parseWavHeader(bytes: Uint8Array): {
  sampleRate: number;
  bitsPerSample: number;
  numChannels: number;
  numSamples: number;
  durationMs: number;
} {
  const dataView = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);
  const numChannels = dataView.getUint16(22, true);
  const sampleRate = dataView.getUint32(24, true);
  const bitsPerSample = dataView.getUint16(34, true);
  const bytesPerSample = bitsPerSample / 8;
  const numSamples = Math.floor((bytes.length - 44) / bytesPerSample / numChannels);
  const durationMs = (numSamples / sampleRate) * 1000;

  return { sampleRate, bitsPerSample, numChannels, numSamples, durationMs };
}
