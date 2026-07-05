/**
 * Frame Postprocessor
 *
 * Pure JS port of WASM postprocessFrame.
 * Converts TFLite output [3, 160, 160] Float32 BGR → composites back into full frame.
 *
 * Pipeline:
 * 1. Convert Float32 BGR [0,1] → Uint8 RGBA
 * 2. Place 160x160 result into 168x168 buffer (reverse of center-crop)
 * 3. Resize 168x168 back to original ROI size
 * 4. Composite into original frame at ROI position
 */

import { ROI } from './framePreprocessor';

/**
 * Pre-allocated reusable buffers to avoid per-frame GC pressure.
 */
export class PostprocessBuffers {
  readonly rgba160 = new Uint8Array(160 * 160 * 4);
  readonly rgba168 = new Uint8Array(168 * 168 * 4);
  private _resizedROI: Uint8Array | null = null;
  private _resizedROISize = 0;
  private _result: Uint8Array | null = null;
  private _resultSize = 0;

  getResizedROI(size: number): Uint8Array {
    if (!this._resizedROI || this._resizedROISize < size) {
      this._resizedROI = new Uint8Array(size);
      this._resizedROISize = size;
    }
    return this._resizedROI;
  }

  getResult(size: number): Uint8Array {
    if (!this._result || this._resultSize < size) {
      this._result = new Uint8Array(size);
      this._resultSize = size;
    }
    return this._result;
  }
}

/**
 * Bilinear resize for RGBA Uint8 data.
 */
function bilinearResize(
  srcData: Uint8Array,
  srcW: number,
  srcH: number,
  dstW: number,
  dstH: number,
  dst?: Uint8Array,
): Uint8Array {
  if (!dst) {
    dst = new Uint8Array(dstW * dstH * 4);
  }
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
        const v00 = srcData[(y0 * srcW + x0) * 4 + c];
        const v10 = srcData[(y0 * srcW + x1) * 4 + c];
        const v01 = srcData[(y1 * srcW + x0) * 4 + c];
        const v11 = srcData[(y1 * srcW + x1) * 4 + c];

        const val =
          v00 * (1 - fx) * (1 - fy) +
          v10 * fx * (1 - fy) +
          v01 * (1 - fx) * fy +
          v11 * fx * fy;

        dst[(y * dstW + x) * 4 + c] = Math.round(val);
      }
    }
  }

  return dst;
}

/**
 * Postprocess TFLite facegen output and composite into the original frame.
 *
 * @param facegenOutput - TFLite output Float32Array, shape [1, 3, 160, 160] (BGR, values 0-1)
 * @param originalFrame - Original frame RGBA Uint8Array
 * @param frameWidth - Width of the original frame
 * @param frameHeight - Height of the original frame
 * @param roi - The ROI used during preprocessing
 * @returns New frame RGBA Uint8Array with lip-synced mouth composited in
 */
export function postprocessFrame(
  facegenOutput: Float32Array,
  originalFrame: Uint8Array,
  frameWidth: number,
  frameHeight: number,
  roi: ROI,
  buffers?: PostprocessBuffers,
): Uint8Array {
  // 1. Convert Float32 BGR [0,1] CHW → Uint8 RGBA 160x160
  const rgba160 = buffers ? buffers.rgba160 : new Uint8Array(160 * 160 * 4);

  for (let y = 0; y < 160; y++) {
    for (let x = 0; x < 160; x++) {
      const pixIdx = y * 160 + x;
      // CHW layout: channel * H * W + y * W + x
      const b = Math.max(0, Math.min(255, Math.round(facegenOutput[0 * 160 * 160 + pixIdx] * 255)));
      const g = Math.max(0, Math.min(255, Math.round(facegenOutput[1 * 160 * 160 + pixIdx] * 255)));
      const r = Math.max(0, Math.min(255, Math.round(facegenOutput[2 * 160 * 160 + pixIdx] * 255)));

      const outIdx = pixIdx * 4;
      rgba160[outIdx] = r;
      rgba160[outIdx + 1] = g;
      rgba160[outIdx + 2] = b;
      rgba160[outIdx + 3] = 255;
    }
  }

  // 2. Place 160x160 into 168x168 with edge extension (no black borders)
  const rgba168 = buffers ? buffers.rgba168 : new Uint8Array(168 * 168 * 4);
  if (buffers) rgba168.fill(0);

  // First, place the 160x160 result at offset (4,4)
  for (let row = 0; row < 160; row++) {
    const srcOffset = row * 160 * 4;
    const dstOffset = ((row + 4) * 168 + 4) * 4;
    rgba168.set(rgba160.subarray(srcOffset, srcOffset + 160 * 4), dstOffset);
  }

  // Edge extension: replicate border pixels to fill the 4px margin
  // Top 4 rows: copy from row 0 of the 160x160
  for (let row = 0; row < 4; row++) {
    for (let col = 0; col < 168; col++) {
      const srcCol = Math.max(0, Math.min(159, col - 4));
      const srcIdx = srcCol * 4; // row 0 of rgba160
      const dstIdx = (row * 168 + col) * 4;
      rgba168[dstIdx] = rgba160[srcIdx];
      rgba168[dstIdx + 1] = rgba160[srcIdx + 1];
      rgba168[dstIdx + 2] = rgba160[srcIdx + 2];
      rgba168[dstIdx + 3] = 255;
    }
  }
  // Bottom 4 rows: copy from row 159 of the 160x160
  for (let row = 164; row < 168; row++) {
    for (let col = 0; col < 168; col++) {
      const srcCol = Math.max(0, Math.min(159, col - 4));
      const srcIdx = (159 * 160 + srcCol) * 4; // row 159 of rgba160
      const dstIdx = (row * 168 + col) * 4;
      rgba168[dstIdx] = rgba160[srcIdx];
      rgba168[dstIdx + 1] = rgba160[srcIdx + 1];
      rgba168[dstIdx + 2] = rgba160[srcIdx + 2];
      rgba168[dstIdx + 3] = 255;
    }
  }
  // Left 4 columns: copy from column 0
  for (let row = 4; row < 164; row++) {
    const srcRow = row - 4;
    for (let col = 0; col < 4; col++) {
      const srcIdx = (srcRow * 160) * 4; // col 0 of rgba160
      const dstIdx = (row * 168 + col) * 4;
      rgba168[dstIdx] = rgba160[srcIdx];
      rgba168[dstIdx + 1] = rgba160[srcIdx + 1];
      rgba168[dstIdx + 2] = rgba160[srcIdx + 2];
      rgba168[dstIdx + 3] = 255;
    }
  }
  // Right 4 columns: copy from column 159
  for (let row = 4; row < 164; row++) {
    const srcRow = row - 4;
    for (let col = 164; col < 168; col++) {
      const srcIdx = (srcRow * 160 + 159) * 4; // col 159 of rgba160
      const dstIdx = (row * 168 + col) * 4;
      rgba168[dstIdx] = rgba160[srcIdx];
      rgba168[dstIdx + 1] = rgba160[srcIdx + 1];
      rgba168[dstIdx + 2] = rgba160[srcIdx + 2];
      rgba168[dstIdx + 3] = 255;
    }
  }

  // 3. Resize 168x168 back to ROI size
  const roiBuf = buffers ? buffers.getResizedROI(roi.width * roi.height * 4) : undefined;
  const resizedROI = bilinearResize(rgba168, 168, 168, roi.width, roi.height, roiBuf);

  // 4. Composite into original frame with feathered edges
  const FEATHER = 4; // Blend zone width in pixels
  const result = buffers ? buffers.getResult(originalFrame.length) : new Uint8Array(originalFrame.length);
  result.set(originalFrame);

  for (let row = 0; row < roi.height; row++) {
    const dstY = roi.y + row;
    if (dstY < 0 || dstY >= frameHeight) continue;

    // Vertical blend factor: 0→1 over FEATHER pixels at top/bottom edges
    const vBlend = Math.min(
      row / FEATHER,
      (roi.height - 1 - row) / FEATHER,
      1.0,
    );

    for (let col = 0; col < roi.width; col++) {
      const dstX = roi.x + col;
      if (dstX < 0 || dstX >= frameWidth) continue;

      // Horizontal blend factor
      const hBlend = Math.min(
        col / FEATHER,
        (roi.width - 1 - col) / FEATHER,
        1.0,
      );

      // Combined alpha: minimum of horizontal and vertical blend
      const alpha = Math.min(vBlend, hBlend);

      const srcIdx = (row * roi.width + col) * 4;
      const dstIdx = (dstY * frameWidth + dstX) * 4;

      // Blend: generated * alpha + original * (1 - alpha)
      result[dstIdx] = Math.round(resizedROI[srcIdx] * alpha + originalFrame[dstIdx] * (1 - alpha));
      result[dstIdx + 1] = Math.round(resizedROI[srcIdx + 1] * alpha + originalFrame[dstIdx + 1] * (1 - alpha));
      result[dstIdx + 2] = Math.round(resizedROI[srcIdx + 2] * alpha + originalFrame[dstIdx + 2] * (1 - alpha));
      result[dstIdx + 3] = 255;
    }
  }

  return result;
}
