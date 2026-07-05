package com.example.ai_mobile.lipsync

import android.util.Base64
import android.util.Log
import com.facebook.react.bridge.ReactApplicationContext
import com.facebook.react.bridge.ReactContextBaseJavaModule
import com.facebook.react.bridge.ReactMethod
import java.nio.ByteBuffer
import java.nio.ByteOrder
import kotlin.math.max
import kotlin.math.min
import kotlin.math.round

class LipSyncProcessorModule(reactContext: ReactApplicationContext) :
    ReactContextBaseJavaModule(reactContext) {

    override fun getName(): String = "LipSyncProcessor"

    // Pre-allocated buffers (reused across calls)
    private val rgba160 = ByteArray(160 * 160 * 4)
    private val rgba168 = ByteArray(168 * 168 * 4)
    private var resizedROIBuf: ByteArray? = null
    private var resultBuf: ByteArray? = null

    /**
     * Synchronous postprocess: avoids Promise/async bridge overhead.
     * Identical pipeline to the JS framePostprocessor.ts.
     *
     * @param facegenBase64 Base64-encoded Float32Array (3*160*160 floats = 307200 bytes)
     * @param frameBase64   Base64-encoded RGBA Uint8Array of the display frame
     * @param frameWidth    Width of the display frame
     * @param frameHeight   Height of the display frame
     * @param roiX          ROI x offset
     * @param roiY          ROI y offset
     * @param roiW          ROI width
     * @param roiH          ROI height
     * @return Base64-encoded RGBA Uint8Array of the composited result
     */
    @ReactMethod(isBlockingSynchronousMethod = true)
    fun postprocessFrame(
        facegenBase64: String,
        frameBase64: String,
        frameWidth: Int,
        frameHeight: Int,
        roiX: Int,
        roiY: Int,
        roiW: Int,
        roiH: Int,
    ): String {
        // Decode inputs
        val facegenBytes = Base64.decode(facegenBase64, Base64.NO_WRAP)
        val facegenFloats = ByteBuffer.wrap(facegenBytes).order(ByteOrder.LITTLE_ENDIAN).asFloatBuffer()
        val originalFrame = Base64.decode(frameBase64, Base64.NO_WRAP)

        // 1. Convert Float32 BGR [0,1] CHW -> Uint8 RGBA 160x160
        for (y in 0 until 160) {
            for (x in 0 until 160) {
                val pixIdx = y * 160 + x
                val b = clamp((facegenFloats.get(0 * 160 * 160 + pixIdx) * 255f).toInt())
                val g = clamp((facegenFloats.get(1 * 160 * 160 + pixIdx) * 255f).toInt())
                val r = clamp((facegenFloats.get(2 * 160 * 160 + pixIdx) * 255f).toInt())

                val outIdx = pixIdx * 4
                rgba160[outIdx] = r.toByte()
                rgba160[outIdx + 1] = g.toByte()
                rgba160[outIdx + 2] = b.toByte()
                rgba160[outIdx + 3] = 0xFF.toByte()
            }
        }

        // 2. Place 160x160 into 168x168 with edge extension
        rgba168.fill(0)

        // Place 160x160 at offset (4,4)
        for (row in 0 until 160) {
            val srcOffset = row * 160 * 4
            val dstOffset = ((row + 4) * 168 + 4) * 4
            System.arraycopy(rgba160, srcOffset, rgba168, dstOffset, 160 * 4)
        }

        // Top 4 rows
        for (row in 0 until 4) {
            for (col in 0 until 168) {
                val srcCol = max(0, min(159, col - 4))
                val srcIdx = srcCol * 4
                val dstIdx = (row * 168 + col) * 4
                rgba168[dstIdx] = rgba160[srcIdx]
                rgba168[dstIdx + 1] = rgba160[srcIdx + 1]
                rgba168[dstIdx + 2] = rgba160[srcIdx + 2]
                rgba168[dstIdx + 3] = 0xFF.toByte()
            }
        }
        // Bottom 4 rows
        for (row in 164 until 168) {
            for (col in 0 until 168) {
                val srcCol = max(0, min(159, col - 4))
                val srcIdx = (159 * 160 + srcCol) * 4
                val dstIdx = (row * 168 + col) * 4
                rgba168[dstIdx] = rgba160[srcIdx]
                rgba168[dstIdx + 1] = rgba160[srcIdx + 1]
                rgba168[dstIdx + 2] = rgba160[srcIdx + 2]
                rgba168[dstIdx + 3] = 0xFF.toByte()
            }
        }
        // Left 4 columns
        for (row in 4 until 164) {
            val srcRow = row - 4
            for (col in 0 until 4) {
                val srcIdx = srcRow * 160 * 4
                val dstIdx = (row * 168 + col) * 4
                rgba168[dstIdx] = rgba160[srcIdx]
                rgba168[dstIdx + 1] = rgba160[srcIdx + 1]
                rgba168[dstIdx + 2] = rgba160[srcIdx + 2]
                rgba168[dstIdx + 3] = 0xFF.toByte()
            }
        }
        // Right 4 columns
        for (row in 4 until 164) {
            val srcRow = row - 4
            for (col in 164 until 168) {
                val srcIdx = (srcRow * 160 + 159) * 4
                val dstIdx = (row * 168 + col) * 4
                rgba168[dstIdx] = rgba160[srcIdx]
                rgba168[dstIdx + 1] = rgba160[srcIdx + 1]
                rgba168[dstIdx + 2] = rgba160[srcIdx + 2]
                rgba168[dstIdx + 3] = 0xFF.toByte()
            }
        }

        // 3. Bilinear resize 168x168 -> ROI size
        val roiSize = roiW * roiH * 4
        if (resizedROIBuf == null || resizedROIBuf!!.size < roiSize) {
            resizedROIBuf = ByteArray(roiSize)
        }
        val resizedROI = resizedROIBuf!!
        bilinearResize(rgba168, 168, 168, resizedROI, roiW, roiH)

        // 4. Composite with feathered edges
        val resultSize = originalFrame.size
        if (resultBuf == null || resultBuf!!.size < resultSize) {
            resultBuf = ByteArray(resultSize)
        }
        val result = resultBuf!!
        System.arraycopy(originalFrame, 0, result, 0, resultSize)

        val feather = 4
        for (row in 0 until roiH) {
            val dstY = roiY + row
            if (dstY < 0 || dstY >= frameHeight) continue

            val vBlend = min(
                row.toFloat() / feather,
                min((roiH - 1 - row).toFloat() / feather, 1.0f)
            )

            for (col in 0 until roiW) {
                val dstX = roiX + col
                if (dstX < 0 || dstX >= frameWidth) continue

                val hBlend = min(
                    col.toFloat() / feather,
                    min((roiW - 1 - col).toFloat() / feather, 1.0f)
                )

                val alpha = min(vBlend, hBlend)
                val oneMinusAlpha = 1.0f - alpha

                val srcIdx = (row * roiW + col) * 4
                val dstIdx = (dstY * frameWidth + dstX) * 4

                result[dstIdx] = round(
                    (resizedROI[srcIdx].toInt() and 0xFF) * alpha +
                    (originalFrame[dstIdx].toInt() and 0xFF) * oneMinusAlpha
                ).toInt().toByte()
                result[dstIdx + 1] = round(
                    (resizedROI[srcIdx + 1].toInt() and 0xFF) * alpha +
                    (originalFrame[dstIdx + 1].toInt() and 0xFF) * oneMinusAlpha
                ).toInt().toByte()
                result[dstIdx + 2] = round(
                    (resizedROI[srcIdx + 2].toInt() and 0xFF) * alpha +
                    (originalFrame[dstIdx + 2].toInt() and 0xFF) * oneMinusAlpha
                ).toInt().toByte()
                result[dstIdx + 3] = 0xFF.toByte()
            }
        }

        return Base64.encodeToString(result, 0, resultSize, Base64.NO_WRAP)
    }

    private fun bilinearResize(
        src: ByteArray, srcW: Int, srcH: Int,
        dst: ByteArray, dstW: Int, dstH: Int,
    ) {
        val xRatio = srcW.toFloat() / dstW
        val yRatio = srcH.toFloat() / dstH

        for (y in 0 until dstH) {
            val srcY = y * yRatio
            val y0 = srcY.toInt()
            val y1 = min(y0 + 1, srcH - 1)
            val fy = srcY - y0

            for (x in 0 until dstW) {
                val srcX = x * xRatio
                val x0 = srcX.toInt()
                val x1 = min(x0 + 1, srcW - 1)
                val fx = srcX - x0

                for (c in 0 until 4) {
                    val v00 = src[(y0 * srcW + x0) * 4 + c].toInt() and 0xFF
                    val v10 = src[(y0 * srcW + x1) * 4 + c].toInt() and 0xFF
                    val v01 = src[(y1 * srcW + x0) * 4 + c].toInt() and 0xFF
                    val v11 = src[(y1 * srcW + x1) * 4 + c].toInt() and 0xFF

                    val value = v00 * (1 - fx) * (1 - fy) +
                            v10 * fx * (1 - fy) +
                            v01 * (1 - fx) * fy +
                            v11 * fx * fy

                    dst[(y * dstW + x) * 4 + c] = round(value).toInt().toByte()
                }
            }
        }
    }

    private fun clamp(v: Int): Int = max(0, min(255, v))

    companion object {
        private const val TAG = "LipSyncProcessor"
    }
}
