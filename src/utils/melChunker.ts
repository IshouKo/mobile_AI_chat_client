/**
 * Mel-Spectrogram Chunker
 *
 * Extracts [80, 16] mel chunks per frame from the full mel-spectrogram.
 * Port of WebViewLipSync getMelChunk (lines 854-868) and
 * computeFrameSequence (lines 781-803).
 */

const MEL_CHANNELS = 80;
const MEL_STEP_SIZE = 16;
const MEL_IDX_MULTIPLIER = MEL_CHANNELS / 10; // 8.0 (MEL_CHANNELS / FPS)

/**
 * Extract a mel chunk for a specific frame index.
 *
 * @param melData - The full mel spectrogram data (flat Float32Array, shape [1, 80, timeSteps])
 * @param timeSteps - Number of time steps in the mel spectrogram
 * @param frameIndex - The frame index to extract the chunk for
 * @returns Float32Array of shape [80 * 16] = 1280 elements
 */
export function getMelChunk(
  melData: Float32Array,
  timeSteps: number,
  frameIndex: number,
): Float32Array {
  const startIdx = Math.floor(frameIndex * MEL_IDX_MULTIPLIER);
  const chunk = new Float32Array(MEL_CHANNELS * MEL_STEP_SIZE);

  for (let ch = 0; ch < MEL_CHANNELS; ch++) {
    for (let i = 0; i < MEL_STEP_SIZE; i++) {
      const melIdx = startIdx + i;
      if (melIdx < timeSteps) {
        chunk[ch * MEL_STEP_SIZE + i] = melData[ch * timeSteps + melIdx];
      }
      // else: remains 0 (zero-padded)
    }
  }

  return chunk;
}

/**
 * Compute the total number of lip-sync frames from mel timeSteps.
 */
export function computeTotalFrames(timeSteps: number): number {
  return Math.floor(timeSteps / MEL_IDX_MULTIPLIER);
}

/**
 * Compute a ping-pong frame sequence that maps lip-sync frames to source video frame indices.
 *
 * @param numFrames - Total number of lip-sync frames to generate
 * @param sourceFrameCount - Number of available source video frames
 * @returns Array of source frame indices in ping-pong order
 */
export function computeFrameSequence(
  numFrames: number,
  sourceFrameCount: number,
): number[] {
  const sequence: number[] = [];
  let idx = 0;
  let reversing = false;

  for (let i = 0; i < numFrames; i++) {
    sequence.push(idx);

    if (!reversing) {
      idx++;
      if (idx >= sourceFrameCount - 1) {
        reversing = true;
      }
    } else {
      idx--;
      if (idx <= 0) {
        reversing = false;
      }
    }
  }

  return sequence;
}
