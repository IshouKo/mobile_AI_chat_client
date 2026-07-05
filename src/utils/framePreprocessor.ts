/**
 * Frame Preprocessor
 *
 * Pure JS port of the WASM setCurrentFrameAndLandmarks + preprocessFrame pipeline.
 * Converts a video frame (RGBA) + 68 landmarks → [6, 160, 160] Float32 tensor.
 *
 * Pipeline:
 * 1. Compute mouth ROI from landmarks
 * 2. Crop ROI from frame
 * 3. Resize crop to 168x168
 * 4. Center-crop to 160x160
 * 5. Convert RGBA→BGR Float32 [0,1]
 * 6. Create masked version (black rect at [5,5,150,145])
 * 7. Concatenate original + masked → [6, 160, 160]
 */

export interface Landmark {
  x: number;
  y: number;
}

export interface ROI {
  x: number;
  y: number;
  width: number;
  height: number;
}

/**
 * Compute the mouth ROI from 68-point facial landmarks.
 * Uses the same indices as the WASM implementation.
 */
export function computeMouthROI(landmarks: Landmark[]): ROI {
  // Mouth region bounds from specific landmark indices
  const xmin = landmarks[1].x;
  const ymin = landmarks[52].y;
  const xmax = landmarks[31].x;
  const w = xmax - xmin;
  const ymax = ymin + w;

  return { x: xmin, y: ymin, width: w, height: w };
}

/**
 * Bilinear interpolation resize of a single-channel or multi-channel image.
 * srcData is in row-major order with `channels` interleaved channels.
 */
function bilinearResize(
  srcData: Uint8Array,
  srcW: number,
  srcH: number,
  dstW: number,
  dstH: number,
  channels: number,
): Uint8Array {
  const dst = new Uint8Array(dstW * dstH * channels);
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

      for (let c = 0; c < channels; c++) {
        const v00 = srcData[(y0 * srcW + x0) * channels + c];
        const v10 = srcData[(y0 * srcW + x1) * channels + c];
        const v01 = srcData[(y1 * srcW + x0) * channels + c];
        const v11 = srcData[(y1 * srcW + x1) * channels + c];

        const val =
          v00 * (1 - fx) * (1 - fy) +
          v10 * fx * (1 - fy) +
          v01 * (1 - fx) * fy +
          v11 * fx * fy;

        dst[(y * dstW + x) * channels + c] = Math.round(val);
      }
    }
  }

  return dst;
}

/**
 * Crop a region from an RGBA image.
 */
function cropRGBA(
  srcData: Uint8Array,
  srcW: number,
  roi: ROI,
): Uint8Array {
  const { x, y, width, height } = roi;
  const cropped = new Uint8Array(width * height * 4);

  for (let row = 0; row < height; row++) {
    const srcRow = y + row;
    const srcOffset = (srcRow * srcW + x) * 4;
    const dstOffset = row * width * 4;
    cropped.set(srcData.subarray(srcOffset, srcOffset + width * 4), dstOffset);
  }

  return cropped;
}

/**
 * Preprocess a frame for the facegen model.
 *
 * @param frameRGBA - Frame pixel data in RGBA format
 * @param frameWidth - Frame width in pixels
 * @param frameHeight - Frame height in pixels
 * @param landmarks - Array of 68 facial landmarks
 * @returns Object with imgBatch (Float32Array [6,160,160]) and roi info for postprocessing
 */
export function preprocessFrame(
  frameRGBA: Uint8Array,
  frameWidth: number,
  frameHeight: number,
  landmarks: Landmark[],
): { imgBatch: Float32Array; roi: ROI } {
  // 1. Compute mouth ROI
  const roi = computeMouthROI(landmarks);

  // Clamp ROI to frame bounds
  const clampedROI: ROI = {
    x: Math.max(0, roi.x),
    y: Math.max(0, roi.y),
    width: Math.min(roi.width, frameWidth - Math.max(0, roi.x)),
    height: Math.min(roi.height, frameHeight - Math.max(0, roi.y)),
  };

  // 2. Crop ROI from frame
  const cropped = cropRGBA(frameRGBA, frameWidth, clampedROI);

  // 3. Resize to 168x168
  const resized168 = bilinearResize(cropped, clampedROI.width, clampedROI.height, 168, 168, 4);

  // 4. Center-crop to 160x160 (remove 4px border on each side)
  const crop160 = new Uint8Array(160 * 160 * 4);
  for (let row = 0; row < 160; row++) {
    const srcOffset = ((row + 4) * 168 + 4) * 4;
    const dstOffset = row * 160 * 4;
    crop160.set(resized168.subarray(srcOffset, srcOffset + 160 * 4), dstOffset);
  }

  // 5. Convert RGBA→BGR Float32 [0,1] in CHW format
  // Channel order: B, G, R (channels 0-2 = original BGR, channels 3-5 = masked BGR)
  const imgBatch = new Float32Array(6 * 160 * 160);

  // Fill original BGR channels (channels 0, 1, 2)
  for (let y = 0; y < 160; y++) {
    for (let x = 0; x < 160; x++) {
      const pixIdx = (y * 160 + x) * 4;
      const r = crop160[pixIdx] / 255.0;
      const g = crop160[pixIdx + 1] / 255.0;
      const b = crop160[pixIdx + 2] / 255.0;

      // CHW layout: channel * H * W + y * W + x
      imgBatch[0 * 160 * 160 + y * 160 + x] = b; // B channel
      imgBatch[1 * 160 * 160 + y * 160 + x] = g; // G channel
      imgBatch[2 * 160 * 160 + y * 160 + x] = r; // R channel
    }
  }

  // 6. Create masked version (black rect at [5, 5] to [155, 150])
  // Channels 3, 4, 5 = masked BGR
  for (let y = 0; y < 160; y++) {
    for (let x = 0; x < 160; x++) {
      const isBlackRect = y >= 5 && y < 150 && x >= 5 && x < 155;

      if (isBlackRect) {
        // Black (0.0 for all channels)
        imgBatch[3 * 160 * 160 + y * 160 + x] = 0.0;
        imgBatch[4 * 160 * 160 + y * 160 + x] = 0.0;
        imgBatch[5 * 160 * 160 + y * 160 + x] = 0.0;
      } else {
        // Copy from original
        imgBatch[3 * 160 * 160 + y * 160 + x] = imgBatch[0 * 160 * 160 + y * 160 + x];
        imgBatch[4 * 160 * 160 + y * 160 + x] = imgBatch[1 * 160 * 160 + y * 160 + x];
        imgBatch[5 * 160 * 160 + y * 160 + x] = imgBatch[2 * 160 * 160 + y * 160 + x];
      }
    }
  }

  return { imgBatch, roi: clampedROI };
}
