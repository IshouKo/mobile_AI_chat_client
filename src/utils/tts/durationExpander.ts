/**
 * Duration Expander
 *
 * Expands encoder latent representations to decoder frame length using
 * predicted durations. Ported from test_sentence.py:360-394.
 *
 * Pure TypedArray math — no external dependencies.
 */

const MAX_FRAMES = 1024;
const HOP_LENGTH = 256;
const SAMPLE_RATE = 22050;

export interface DurationExpandResult {
  z_p: Float32Array;     // [1, 128, MAX_FRAMES]
  y_mask: Float32Array;  // [1, 1, MAX_FRAMES]
  yLength: number;       // Actual number of frames (before padding)
}

/**
 * Expand encoder outputs to decoder-length using predicted log-durations.
 *
 * @param m_p      Mean posterior [1, 128, encSeqLen]
 * @param logs_p   Log std [1, 128, encSeqLen]
 * @param logw     Log duration per encoder frame [1, 1, encSeqLen]
 * @param x_mask   Encoder padding mask [1, 1, encSeqLen]
 * @param encSeqLen Number of valid encoder frames
 * @param noiseScale Noise scaling factor (default 0.667)
 * @param lengthScale Duration scaling factor (default 1.0)
 */
export function expandDuration(
  m_p: Float32Array,
  logs_p: Float32Array,
  logw: Float32Array,
  x_mask: Float32Array,
  encSeqLen: number,
  noiseScale = 0.667,
  lengthScale = 1.0,
): DurationExpandResult {
  const channels = 128;

  // w = exp(logw) * x_mask * lengthScale
  // w_ceil = ceil(w)
  const wCeil = new Float32Array(encSeqLen);
  for (let i = 0; i < encSeqLen; i++) {
    const w = Math.exp(logw[i]) * x_mask[i] * lengthScale;
    wCeil[i] = Math.ceil(w);
  }

  // Total decoder frames
  let yLength = 0;
  for (let i = 0; i < encSeqLen; i++) yLength += wCeil[i];
  yLength = Math.max(yLength, 1);

  // Build attention alignment matrix and expand m_p, logs_p via it
  // attn[frame, encoder_pos] = 1.0 where frame belongs to encoder_pos
  // m_p_expanded = attn @ m_p^T  (matmul over encoder dim)
  // Instead of materializing the full attn matrix, do it in-place

  const actualFrames = Math.min(yLength, MAX_FRAMES);

  // Allocate expanded arrays (padded to MAX_FRAMES)
  const mExpanded = new Float32Array(channels * MAX_FRAMES);
  const logsExpanded = new Float32Array(channels * MAX_FRAMES);

  let pos = 0;
  for (let i = 0; i < encSeqLen && pos < actualFrames; i++) {
    const dur = wCeil[i];
    const end = Math.min(pos + dur, actualFrames);
    // For each frame in [pos, end), copy m_p[:,i] and logs_p[:,i]
    for (let f = pos; f < end; f++) {
      for (let c = 0; c < channels; c++) {
        mExpanded[c * MAX_FRAMES + f] = m_p[c * encSeqLen + i];
        logsExpanded[c * MAX_FRAMES + f] = logs_p[c * encSeqLen + i];
      }
    }
    pos = end;
  }

  // z_p = m_p_expanded + randn() * exp(logs_p_expanded) * noiseScale
  const z_p = new Float32Array(channels * MAX_FRAMES);
  for (let c = 0; c < channels; c++) {
    for (let f = 0; f < MAX_FRAMES; f++) {
      const idx = c * MAX_FRAMES + f;
      // Box-Muller for standard normal
      const u1 = Math.random() || 1e-10;
      const u2 = Math.random();
      const randn = Math.sqrt(-2 * Math.log(u1)) * Math.cos(2 * Math.PI * u2);
      z_p[idx] = mExpanded[idx] + randn * Math.exp(logsExpanded[idx]) * noiseScale;
    }
  }

  // y_mask: 1 for valid frames, 0 for padding
  const y_mask = new Float32Array(MAX_FRAMES);
  for (let f = 0; f < actualFrames; f++) {
    y_mask[f] = 1.0;
  }

  return {
    z_p,
    y_mask,
    yLength: actualFrames,
  };
}
