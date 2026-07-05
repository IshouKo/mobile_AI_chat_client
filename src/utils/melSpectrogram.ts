/**
 * Pure JS Mel Spectrogram Computation
 *
 * Replaces the ONNX stft_mel.onnx model with a native TypeScript implementation.
 * Uses standard VITS parameters: n_fft=1024, hop=256, win=1024, n_mels=80, sr=22050.
 *
 * Input:  Float32Array of audio samples at 22050 Hz
 * Output: { data: Float32Array[80 * timeSteps], channels: 80, timeSteps }
 *         stored in row-major order [channel][time] matching the ONNX output format.
 */

// ─── Constants ─────────────────────────────────────────────────────────────────
const SAMPLE_RATE = 22050;
const N_FFT = 1024;
const HOP_LENGTH = 256;
const WIN_LENGTH = 1024;
const N_MELS = 80;
const FMIN = 0;
const FMAX = SAMPLE_RATE / 2; // 11025
const N_FREQS = Math.floor(N_FFT / 2) + 1; // 513

// ─── Precomputed Tables ────────────────────────────────────────────────────────

// Hann window (periodic, matching PyTorch/librosa)
const hannWindow = new Float32Array(WIN_LENGTH);
for (let i = 0; i < WIN_LENGTH; i++) {
  hannWindow[i] = 0.5 * (1 - Math.cos((2 * Math.PI * i) / WIN_LENGTH));
}

// Mel filterbank (computed once, reused across calls)
let _melFilterbank: Float64Array[] | null = null;

function hzToMel(freq: number): number {
  return 2595.0 * Math.log10(1.0 + freq / 700.0);
}

function melToHz(mel: number): number {
  return 700.0 * (Math.pow(10.0, mel / 2595.0) - 1.0);
}

function getMelFilterbank(): Float64Array[] {
  if (_melFilterbank) return _melFilterbank;

  const melMin = hzToMel(FMIN);
  const melMax = hzToMel(FMAX);

  // N_MELS + 2 equally spaced points in mel scale
  const melPoints = new Float64Array(N_MELS + 2);
  for (let i = 0; i < N_MELS + 2; i++) {
    melPoints[i] = melMin + ((melMax - melMin) * i) / (N_MELS + 1);
  }

  // Convert to Hz then to FFT bin indices (continuous, not rounded)
  const freqs = new Float64Array(N_MELS + 2);
  for (let i = 0; i < N_MELS + 2; i++) {
    freqs[i] = melToHz(melPoints[i]);
  }

  // Continuous bin positions (librosa-compatible)
  const bins = new Float64Array(N_MELS + 2);
  for (let i = 0; i < N_MELS + 2; i++) {
    bins[i] = (freqs[i] * N_FFT) / SAMPLE_RATE;
  }

  // Triangular filters with Slaney-style normalization
  const filters: Float64Array[] = [];
  for (let m = 0; m < N_MELS; m++) {
    const filter = new Float64Array(N_FREQS);
    const lower = bins[m];
    const center = bins[m + 1];
    const upper = bins[m + 2];

    for (let k = 0; k < N_FREQS; k++) {
      if (k >= lower && k <= center && center > lower) {
        filter[k] = (k - lower) / (center - lower);
      } else if (k > center && k <= upper && upper > center) {
        filter[k] = (upper - k) / (upper - center);
      }
    }

    // Slaney normalization: normalize each filter by its bandwidth (2 / (upper - lower))
    const bandwidth = upper - lower;
    if (bandwidth > 0) {
      const norm = 2.0 / bandwidth;
      for (let k = 0; k < N_FREQS; k++) {
        filter[k] *= norm;
      }
    }

    filters.push(filter);
  }

  _melFilterbank = filters;
  return filters;
}

// ─── FFT (Radix-2 Cooley-Tukey, in-place) ─────────────────────────────────────

function fft(re: Float64Array, im: Float64Array): void {
  const n = re.length;

  // Bit-reversal permutation
  let j = 0;
  for (let i = 1; i < n - 1; i++) {
    let bit = n >> 1;
    while (j & bit) {
      j ^= bit;
      bit >>= 1;
    }
    j ^= bit;

    if (i < j) {
      let tmp = re[i]; re[i] = re[j]; re[j] = tmp;
      tmp = im[i]; im[i] = im[j]; im[j] = tmp;
    }
  }

  // Butterfly stages
  for (let len = 2; len <= n; len *= 2) {
    const halfLen = len >> 1;
    const angle = (-2.0 * Math.PI) / len;
    const wRe = Math.cos(angle);
    const wIm = Math.sin(angle);

    for (let i = 0; i < n; i += len) {
      let curRe = 1.0;
      let curIm = 0.0;

      for (let k = 0; k < halfLen; k++) {
        const idx = i + k + halfLen;
        const tRe = curRe * re[idx] - curIm * im[idx];
        const tIm = curRe * im[idx] + curIm * re[idx];

        re[idx] = re[i + k] - tRe;
        im[idx] = im[i + k] - tIm;
        re[i + k] += tRe;
        im[i + k] += tIm;

        const newRe = curRe * wRe - curIm * wIm;
        curIm = curRe * wIm + curIm * wRe;
        curRe = newRe;
      }
    }
  }
}

// ─── Main Function ─────────────────────────────────────────────────────────────

export interface MelSpectrogramResult {
  data: Float32Array; // [N_MELS, timeSteps] row-major (channel-first)
  channels: number;   // 80
  timeSteps: number;
}

/**
 * Compute mel spectrogram from audio samples.
 * Matches the output format of stft_mel.onnx: [1, 80, timeSteps] stored as
 * row-major Float32Array with shape [80, timeSteps].
 */
export function computeMelSpectrogram(audioSamples: Float32Array): MelSpectrogramResult {
  const startMs = performance.now();

  // Zero-pad short audio to ensure enough mel timeSteps for lip-sync frames.
  // 4096 samples (~0.19s at 22050Hz) produces ~16 mel timeSteps → 2 lip-sync frames.
  // Matches the WebView ONNX path minimum (WebViewLipSync.tsx:918).
  const MIN_SAMPLES = 4096;
  if (audioSamples.length < MIN_SAMPLES) {
    console.log(`[MelSpectrogram] Audio too short (${audioSamples.length} samples), zero-padding to ${MIN_SAMPLES}`);
    const padded = new Float32Array(MIN_SAMPLES);
    padded.set(audioSamples);
    audioSamples = padded;
  }

  // Reflect-pad audio (center=True in librosa/PyTorch)
  const padLength = Math.floor(N_FFT / 2); // 512
  const paddedLength = audioSamples.length + 2 * padLength;
  const padded = new Float32Array(paddedLength);

  // Left reflect padding
  for (let i = 0; i < padLength; i++) {
    const srcIdx = padLength - i; // reflect: padded[pad-1-i] = audio[i+1]
    padded[i] = srcIdx < audioSamples.length ? audioSamples[srcIdx] : 0;
  }
  // Center: copy audio
  padded.set(audioSamples, padLength);
  // Right reflect padding
  for (let i = 0; i < padLength; i++) {
    const srcIdx = audioSamples.length - 2 - i;
    padded[padLength + audioSamples.length + i] = srcIdx >= 0 ? audioSamples[srcIdx] : 0;
  }

  // Number of STFT frames
  const numFrames = 1 + Math.floor((paddedLength - N_FFT) / HOP_LENGTH);

  // Get mel filterbank
  const melFilters = getMelFilterbank();

  // Output: [N_MELS, numFrames] row-major
  const melSpec = new Float32Array(N_MELS * numFrames);

  // Reusable FFT buffers
  const re = new Float64Array(N_FFT);
  const im = new Float64Array(N_FFT);
  // Reusable magnitude buffer
  const mag = new Float64Array(N_FREQS);

  for (let frame = 0; frame < numFrames; frame++) {
    const offset = frame * HOP_LENGTH;

    // Windowed frame → FFT input
    im.fill(0);
    for (let i = 0; i < N_FFT; i++) {
      re[i] = (offset + i < paddedLength)
        ? padded[offset + i] * hannWindow[i]
        : 0;
    }

    // FFT
    fft(re, im);

    // Magnitude spectrum (first N_FREQS bins)
    for (let k = 0; k < N_FREQS; k++) {
      mag[k] = Math.sqrt(re[k] * re[k] + im[k] * im[k]);
    }

    // Apply mel filterbank + log
    for (let m = 0; m < N_MELS; m++) {
      const filter = melFilters[m];
      let sum = 0;
      for (let k = 0; k < N_FREQS; k++) {
        sum += filter[k] * mag[k];
      }
      // Log with clamp (standard: log(max(x, 1e-5)))
      melSpec[m * numFrames + frame] = Math.log(Math.max(sum, 1e-5));
    }
  }

  const elapsedMs = (performance.now() - startMs).toFixed(1);
  console.log(
    `[MelSpectrogram] Computed: ${audioSamples.length} samples → ${numFrames} frames in ${elapsedMs}ms`,
  );

  return {
    data: melSpec,
    channels: N_MELS,
    timeSteps: numFrames,
  };
}
