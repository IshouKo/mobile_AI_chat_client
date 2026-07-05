#import "LipSyncProcessorModule.h"
#import <React/RCTLog.h>

// Pre-allocated buffers (reused across calls)
static uint8_t rgba160[160 * 160 * 4];
static uint8_t rgba168[168 * 168 * 4];
static uint8_t *resizedROIBuf = NULL;
static size_t resizedROIBufSize = 0;
static uint8_t *resultBuf = NULL;
static size_t resultBufSize = 0;

static inline int clampByte(int v) {
  return v < 0 ? 0 : (v > 255 ? 255 : v);
}

static inline float fminf3(float a, float b, float c) {
  float m = a < b ? a : b;
  return m < c ? m : c;
}

// Base64 decode
static NSData *base64Decode(NSString *str) {
  return [[NSData alloc] initWithBase64EncodedString:str options:0];
}

// Base64 encode
static NSString *base64Encode(const uint8_t *bytes, size_t length) {
  NSData *data = [NSData dataWithBytesNoCopy:(void *)bytes length:length freeWhenDone:NO];
  return [data base64EncodedStringWithOptions:0];
}

static void bilinearResize(const uint8_t *src, int srcW, int srcH,
                           uint8_t *dst, int dstW, int dstH) {
  float xRatio = (float)srcW / dstW;
  float yRatio = (float)srcH / dstH;

  for (int y = 0; y < dstH; y++) {
    float srcY = y * yRatio;
    int y0 = (int)srcY;
    int y1 = y0 + 1 < srcH ? y0 + 1 : srcH - 1;
    float fy = srcY - y0;

    for (int x = 0; x < dstW; x++) {
      float srcX = x * xRatio;
      int x0 = (int)srcX;
      int x1 = x0 + 1 < srcW ? x0 + 1 : srcW - 1;
      float fx = srcX - x0;

      for (int c = 0; c < 4; c++) {
        int v00 = src[(y0 * srcW + x0) * 4 + c];
        int v10 = src[(y0 * srcW + x1) * 4 + c];
        int v01 = src[(y1 * srcW + x0) * 4 + c];
        int v11 = src[(y1 * srcW + x1) * 4 + c];

        float value = v00 * (1 - fx) * (1 - fy) +
                      v10 * fx * (1 - fy) +
                      v01 * (1 - fx) * fy +
                      v11 * fx * fy;

        dst[(y * dstW + x) * 4 + c] = (uint8_t)roundf(value);
      }
    }
  }
}

@implementation LipSyncProcessorModule

RCT_EXPORT_MODULE(LipSyncProcessor);

+ (BOOL)requiresMainQueueSetup {
  return NO;
}

RCT_EXPORT_BLOCKING_SYNCHRONOUS_METHOD(postprocessFrame:(NSString *)facegenBase64
                                       frameBase64:(NSString *)frameBase64
                                       frameWidth:(nonnull NSNumber *)frameWidthNum
                                       frameHeight:(nonnull NSNumber *)frameHeightNum
                                       roiX:(nonnull NSNumber *)roiXNum
                                       roiY:(nonnull NSNumber *)roiYNum
                                       roiW:(nonnull NSNumber *)roiWNum
                                       roiH:(nonnull NSNumber *)roiHNum) {
  int frameWidth = [frameWidthNum intValue];
  int frameHeight = [frameHeightNum intValue];
  int roiX = [roiXNum intValue];
  int roiY = [roiYNum intValue];
  int roiW = [roiWNum intValue];
  int roiH = [roiHNum intValue];

  // Decode inputs
  NSData *facegenData = base64Decode(facegenBase64);
  NSData *frameData = base64Decode(frameBase64);
  const float *facegenFloats = (const float *)[facegenData bytes];
  const uint8_t *originalFrame = (const uint8_t *)[frameData bytes];
  size_t originalFrameSize = [frameData length];

  // 1. Convert Float32 BGR [0,1] CHW -> Uint8 RGBA 160x160
  for (int y = 0; y < 160; y++) {
    for (int x = 0; x < 160; x++) {
      int pixIdx = y * 160 + x;
      int b = clampByte((int)(facegenFloats[0 * 160 * 160 + pixIdx] * 255.0f));
      int g = clampByte((int)(facegenFloats[1 * 160 * 160 + pixIdx] * 255.0f));
      int r = clampByte((int)(facegenFloats[2 * 160 * 160 + pixIdx] * 255.0f));

      int outIdx = pixIdx * 4;
      rgba160[outIdx]     = (uint8_t)r;
      rgba160[outIdx + 1] = (uint8_t)g;
      rgba160[outIdx + 2] = (uint8_t)b;
      rgba160[outIdx + 3] = 0xFF;
    }
  }

  // 2. Place 160x160 into 168x168 with edge extension
  memset(rgba168, 0, sizeof(rgba168));

  // Place 160x160 at offset (4,4)
  for (int row = 0; row < 160; row++) {
    int srcOffset = row * 160 * 4;
    int dstOffset = ((row + 4) * 168 + 4) * 4;
    memcpy(&rgba168[dstOffset], &rgba160[srcOffset], 160 * 4);
  }

  // Top 4 rows
  for (int row = 0; row < 4; row++) {
    for (int col = 0; col < 168; col++) {
      int srcCol = col - 4;
      if (srcCol < 0) srcCol = 0;
      if (srcCol > 159) srcCol = 159;
      int srcIdx = srcCol * 4;
      int dstIdx = (row * 168 + col) * 4;
      rgba168[dstIdx]     = rgba160[srcIdx];
      rgba168[dstIdx + 1] = rgba160[srcIdx + 1];
      rgba168[dstIdx + 2] = rgba160[srcIdx + 2];
      rgba168[dstIdx + 3] = 0xFF;
    }
  }
  // Bottom 4 rows
  for (int row = 164; row < 168; row++) {
    for (int col = 0; col < 168; col++) {
      int srcCol = col - 4;
      if (srcCol < 0) srcCol = 0;
      if (srcCol > 159) srcCol = 159;
      int srcIdx = (159 * 160 + srcCol) * 4;
      int dstIdx = (row * 168 + col) * 4;
      rgba168[dstIdx]     = rgba160[srcIdx];
      rgba168[dstIdx + 1] = rgba160[srcIdx + 1];
      rgba168[dstIdx + 2] = rgba160[srcIdx + 2];
      rgba168[dstIdx + 3] = 0xFF;
    }
  }
  // Left 4 columns
  for (int row = 4; row < 164; row++) {
    int srcRow = row - 4;
    for (int col = 0; col < 4; col++) {
      int srcIdx = srcRow * 160 * 4;
      int dstIdx = (row * 168 + col) * 4;
      rgba168[dstIdx]     = rgba160[srcIdx];
      rgba168[dstIdx + 1] = rgba160[srcIdx + 1];
      rgba168[dstIdx + 2] = rgba160[srcIdx + 2];
      rgba168[dstIdx + 3] = 0xFF;
    }
  }
  // Right 4 columns
  for (int row = 4; row < 164; row++) {
    int srcRow = row - 4;
    for (int col = 164; col < 168; col++) {
      int srcIdx = (srcRow * 160 + 159) * 4;
      int dstIdx = (row * 168 + col) * 4;
      rgba168[dstIdx]     = rgba160[srcIdx];
      rgba168[dstIdx + 1] = rgba160[srcIdx + 1];
      rgba168[dstIdx + 2] = rgba160[srcIdx + 2];
      rgba168[dstIdx + 3] = 0xFF;
    }
  }

  // 3. Bilinear resize 168x168 -> ROI size
  size_t roiSize = roiW * roiH * 4;
  if (resizedROIBuf == NULL || resizedROIBufSize < roiSize) {
    free(resizedROIBuf);
    resizedROIBuf = (uint8_t *)malloc(roiSize);
    resizedROIBufSize = roiSize;
  }
  bilinearResize(rgba168, 168, 168, resizedROIBuf, roiW, roiH);

  // 4. Composite with feathered edges
  if (resultBuf == NULL || resultBufSize < originalFrameSize) {
    free(resultBuf);
    resultBuf = (uint8_t *)malloc(originalFrameSize);
    resultBufSize = originalFrameSize;
  }
  memcpy(resultBuf, originalFrame, originalFrameSize);

  int feather = 4;
  for (int row = 0; row < roiH; row++) {
    int dstY = roiY + row;
    if (dstY < 0 || dstY >= frameHeight) continue;

    float vBlend = fminf3(
      (float)row / feather,
      (float)(roiH - 1 - row) / feather,
      1.0f
    );

    for (int col = 0; col < roiW; col++) {
      int dstX = roiX + col;
      if (dstX < 0 || dstX >= frameWidth) continue;

      float hBlend = fminf3(
        (float)col / feather,
        (float)(roiW - 1 - col) / feather,
        1.0f
      );

      float alpha = vBlend < hBlend ? vBlend : hBlend;
      float oneMinusAlpha = 1.0f - alpha;

      int srcIdx = (row * roiW + col) * 4;
      int dstIdx = (dstY * frameWidth + dstX) * 4;

      resultBuf[dstIdx]     = (uint8_t)roundf(resizedROIBuf[srcIdx]     * alpha + resultBuf[dstIdx]     * oneMinusAlpha);
      resultBuf[dstIdx + 1] = (uint8_t)roundf(resizedROIBuf[srcIdx + 1] * alpha + resultBuf[dstIdx + 1] * oneMinusAlpha);
      resultBuf[dstIdx + 2] = (uint8_t)roundf(resizedROIBuf[srcIdx + 2] * alpha + resultBuf[dstIdx + 2] * oneMinusAlpha);
      resultBuf[dstIdx + 3] = 0xFF;
    }
  }

  return base64Encode(resultBuf, originalFrameSize);
}

@end
