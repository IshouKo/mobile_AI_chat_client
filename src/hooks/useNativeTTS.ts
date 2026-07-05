/**
 * Native TTS Hook
 *
 * Full on-device TTS pipeline using TFLite models:
 *   Text → Keitaiso → romaji → PED → Encoder → Duration → Decoder → Audio
 *
 * Returns Float32Array audio at 22050 Hz, which can be encoded to WAV base64
 * and fed into the existing lip-sync pipeline.
 */

import { useCallback, useRef } from 'react';
import { splitSentences } from '../utils/tts/sentenceSplitter';
import { njdToRomajiWords, katakanaToRomaji } from '../utils/tts/romajiConverter';
import { encodeRomaji, buildPitchInputs, type TotalDict } from '../utils/tts/textEncoder';
import { expandDuration } from '../utils/tts/durationExpander';
import { getSpeakerConfig, genderToSpeaker } from '../utils/tts/speakerConfig';
import { makeInputTensors } from '../utils/tts/keitaisoPrep';
import { processKeitaisoOutput } from '../utils/tts/keitaisoPostprocess';
import type { TTSModels } from './useTTSModelLoader';

const SAMPLE_RATE = 22050;
const SEQ_LEN_PITCH = 128;
const SEQ_LEN_ENCODER = 92;
const MAX_FRAMES = 1024;
const CHANNELS = 128;

interface UseNativeTTSOptions {
  models: TTSModels;
  gender?: 'male' | 'female';
}

export interface UseNativeTTSReturn {
  synthesize: (text: string) => Promise<Float32Array | null>;
  synthesizeToWavBase64: (text: string) => Promise<string | null>;
  isReady: boolean;
}

/**
 * Pad a number[] to target length as BigInt64Array (for int64 TFLite inputs).
 */
function padInt32(arr: number[], targetLen: number, padValue = 0): BigInt64Array {
  const result = new BigInt64Array(targetLen);
  for (let i = 0; i < Math.min(arr.length, targetLen); i++) {
    result[i] = BigInt(arr[i]);
  }
  for (let i = arr.length; i < targetLen; i++) {
    result[i] = BigInt(padValue);
  }
  return result;
}

/**
 * Convert Int32Array to BigInt64Array (for int64 TFLite inputs).
 */
function int32ToBigInt64(arr: Int32Array): BigInt64Array {
  const result = new BigInt64Array(arr.length);
  for (let i = 0; i < arr.length; i++) {
    result[i] = BigInt(arr[i]);
  }
  return result;
}

/**
 * Convert Float32Array audio to WAV base64 string.
 */
function float32ToWavBase64(audio: Float32Array, sampleRate: number): string {
  const numSamples = audio.length;
  const bytesPerSample = 2; // 16-bit
  const dataSize = numSamples * bytesPerSample;
  const buffer = new ArrayBuffer(44 + dataSize);
  const view = new DataView(buffer);

  // WAV header
  const writeString = (offset: number, str: string) => {
    for (let i = 0; i < str.length; i++) {
      view.setUint8(offset + i, str.charCodeAt(i));
    }
  };

  writeString(0, 'RIFF');
  view.setUint32(4, 36 + dataSize, true);
  writeString(8, 'WAVE');
  writeString(12, 'fmt ');
  view.setUint32(16, 16, true);         // Subchunk1Size
  view.setUint16(20, 1, true);          // PCM format
  view.setUint16(22, 1, true);          // Mono
  view.setUint32(24, sampleRate, true);  // Sample rate
  view.setUint32(28, sampleRate * bytesPerSample, true); // Byte rate
  view.setUint16(32, bytesPerSample, true); // Block align
  view.setUint16(34, 16, true);         // Bits per sample
  writeString(36, 'data');
  view.setUint32(40, dataSize, true);

  // Audio data (float32 → int16)
  for (let i = 0; i < numSamples; i++) {
    const val = Math.max(-1, Math.min(1, audio[i]));
    const int16 = val < 0 ? val * 32768 : val * 32767;
    view.setInt16(44 + i * 2, int16, true);
  }

  // Convert to base64
  const bytes = new Uint8Array(buffer);
  let binary = '';
  for (let i = 0; i < bytes.length; i++) {
    binary += String.fromCharCode(bytes[i]);
  }
  return btoa(binary);
}

export const useNativeTTS = (options: UseNativeTTSOptions): UseNativeTTSReturn => {
  const { models, gender = 'male' } = options;
  const isProcessingRef = useRef(false);

  const runKeitaiso = useCallback(async (
    text: string,
  ): Promise<Array<{ surface: string; pron: string; pos: string }>> => {
    const { keitaisoModel, charDict, yomiDict, totalDict, weightDict } = models;

    if (!keitaisoModel || !charDict || !yomiDict) {
      throw new Error('Keitaiso model or dictionaries not loaded');
    }

    // If we have weight_dict and total_dict, do full keitaiso inference
    if (weightDict && totalDict) {
      const tensors = makeInputTensors(text, charDict, yomiDict, weightDict, totalDict);

      // Run keitaiso model with 11 input tensors.
      // IMPORTANT: Input order follows TFLite internal tensor indices, NOT args_N order.
      // TFLite order: args_5, args_2, args_3, args_9, args_0, args_10, args_6, args_4, args_8, args_1, args_7
      // Use runSync to avoid JNI thread-attach crash in Promise::reject
      const outputs = keitaisoModel.runSync([
        tensors.japaMask2,                      // idx0: args_5 [1,16,128,10] float32
        int32ToBigInt64(tensors.kouhoHira),      // idx1: args_2 [1,16,128,20] int64
        int32ToBigInt64(tensors.kouhoLen),        // idx2: args_3 [1,16,128]    int64
        int32ToBigInt64(tensors.postInfo),        // idx3: args_9 [1,128]       int64
        int32ToBigInt64(tensors.japa),            // idx4: args_0 [1,128]       int64
        int32ToBigInt64(tensors.segment),         // idx5: args_10 [1,128]      int64
        tensors.hiraMask1,                       // idx6: args_6 [1,16,128,20] float32
        tensors.japaMask1,                       // idx7: args_4 [1,16,128,10] float32
        int32ToBigInt64(tensors.preInfo),         // idx8: args_8 [1,128]       int64
        int32ToBigInt64(tensors.kouhoJapa),       // idx9: args_1 [1,16,128,10] int64
        tensors.hiraMask2,                       // idx10: args_7 [1,16,128,20] float32
      ]);

      // Output order: :1 (label_logits) first, :0 (hinshi_logits) second
      const labelLogits = new Float32Array(outputs[0]);   // StatefulPartitionedCall:1
      const hinshiLogits = new Float32Array(outputs[1]);  // StatefulPartitionedCall:0

      return processKeitaisoOutput(
        hinshiLogits, labelLogits,
        tensors.kouhoListPadded, text.replace(/\*/g, ''),
        totalDict,
      );
    }

    // Fallback: treat each character as its own morpheme with 名詞 POS
    // This is a simplified fallback when dictionaries aren't available
    console.warn('[NativeTTS] No weight/total dict — using character-level fallback');
    return Array.from(text).map(ch => ({
      surface: ch,
      pron: ch,  // Will need katakana — this is a rough fallback
      pos: '名詞',
    }));
  }, [models]);

  const runPED = useCallback(async (
    pitchInputs: ReturnType<typeof buildPitchInputs>,
    speakerName: string,
  ): Promise<Float32Array> => {
    const { pedModel } = models;
    if (!pedModel) throw new Error('PED model not loaded');

    const speaker = getSpeakerConfig(speakerName);
    const seqLen = pitchInputs.seqLen;

    // Build attention mask: 0 for real positions, 1 for padding
    const attnMask = new Float32Array(SEQ_LEN_PITCH);
    for (let i = seqLen; i < SEQ_LEN_PITCH; i++) {
      attnMask[i] = 1.0;
    }

    // Pad all inputs to 128.
    // IMPORTANT: Input order follows TFLite internal tensor indices, NOT args_N order.
    // TFLite order: args_5, args_2, args_3, args_0, args_6, args_4, args_8, args_1, args_7
    const outputs = pedModel.runSync([
      speaker.pitchProb,                                    // idx0: args_5 [1,18]  float32
      padInt32(pitchInputs.hinshiIds, SEQ_LEN_PITCH),      // idx1: args_2 [1,128] int64
      padInt32(pitchInputs.dictPitchIds, SEQ_LEN_PITCH),   // idx2: args_3 [1,128] int64
      padInt32(pitchInputs.japaIds, SEQ_LEN_PITCH),        // idx3: args_0 [1,128] int64
      speaker.energyProb,                                   // idx4: args_6 [1,7]   float32
      padInt32(pitchInputs.accPitchIds, SEQ_LEN_PITCH),    // idx5: args_4 [1,128] int64
      attnMask,                                             // idx6: args_8 [1,128] float32
      padInt32(pitchInputs.hiraIds, SEQ_LEN_PITCH),        // idx7: args_1 [1,128] int64
      speaker.durProb,                                      // idx8: args_7 [1,13]  float32
    ]);

    // Output order: :1 (energy) first, :0 (pitch) second, :2 (duration) third
    const energy = new Float32Array(outputs[0]);    // StatefulPartitionedCall:1
    const pitch = new Float32Array(outputs[1]);     // StatefulPartitionedCall:0
    const duration = new Float32Array(outputs[2]);  // StatefulPartitionedCall:2

    // Stack as [seqLen, 3] for encoder input
    const ped = new Float32Array(seqLen * 3);
    for (let i = 0; i < seqLen; i++) {
      ped[i * 3 + 0] = pitch[i];
      ped[i * 3 + 1] = energy[i];
      ped[i * 3 + 2] = duration[i];
    }
    return ped;
  }, [models]);

  const runEncoderDecoder = useCallback(async (
    textIds: number[],
    ped: Float32Array,
    seqLen: number,
    speakerName: string,
  ): Promise<Float32Array> => {
    const { encoderModel, decoderModel } = models;
    if (!encoderModel || !decoderModel) throw new Error('Encoder/Decoder not loaded');

    const speaker = getSpeakerConfig(speakerName);

    // Pad text IDs and PED to encoder compiled size (92)
    const textPadded = padInt32(textIds, SEQ_LEN_ENCODER);
    const pedPadded = new Float32Array(SEQ_LEN_ENCODER * 3);
    for (let i = 0; i < Math.min(seqLen, SEQ_LEN_ENCODER) * 3; i++) {
      pedPadded[i] = ped[i];
    }

    const actualLen = Math.min(seqLen, SEQ_LEN_ENCODER);
    const textLenArr = new BigInt64Array([BigInt(actualLen)]);
    // Encoder model has single speaker embedding (index 0 only).
    // Speaker characteristics come from PED model's speaker-specific parameters.
    const sidArr = new BigInt64Array([BigInt(0)]);

    // Run encoder.
    // IMPORTANT: Input order follows TFLite internal tensor indices, NOT args_N order.
    // TFLite order: args_2, args_3, args_0, args_1
    const encOutputs = encoderModel.runSync([
      textLenArr,   // idx0: args_2 [1] int64
      sidArr,       // idx1: args_3 [1] int64
      textPadded,   // idx2: args_0 [1,92] int64
      pedPadded,    // idx3: args_1 [1,92,3] float32
    ]);

    // Encoder output order: :4(g), :1(logs_p), :3(x_mask), :0(m_p), :2(logw)
    const g = new Float32Array(encOutputs[0]);       // StatefulPartitionedCall:4
    const logs_p = new Float32Array(encOutputs[1]);  // StatefulPartitionedCall:1
    const x_mask = new Float32Array(encOutputs[2]);  // StatefulPartitionedCall:3
    const m_p = new Float32Array(encOutputs[3]);     // StatefulPartitionedCall:0
    const logw = new Float32Array(encOutputs[4]);    // StatefulPartitionedCall:2

    // Duration expansion
    const { z_p, y_mask, yLength } = expandDuration(
      m_p, logs_p, logw, x_mask,
      SEQ_LEN_ENCODER,
      0.667,           // noiseScale
      speaker.tempo,   // lengthScale
    );

    console.log(`[NativeTTS] Duration: ${yLength} frames (${(yLength * 256 / SAMPLE_RATE).toFixed(2)}s)`);

    // Run decoder.
    // IMPORTANT: Input order follows TFLite internal tensor indices, NOT args_N order.
    // TFLite order: args_2, args_0, args_1
    const decOutputs = decoderModel.runSync([
      g,       // idx0: args_2 [1,128,1] float32
      z_p,     // idx1: args_0 [1,128,1024] float32
      y_mask,  // idx2: args_1 [1,1,1024] float32
    ]);

    // Decoder output: audio [1, 1, 262144]
    const audioFull = new Float32Array(decOutputs[0]);

    // Trim to actual duration
    const actualSamples = yLength * 256;
    return audioFull.slice(0, actualSamples);
  }, [models]);

  const synthesize = useCallback(async (text: string): Promise<Float32Array | null> => {
    if (!models.isReady || isProcessingRef.current) return null;
    isProcessingRef.current = true;

    const speakerName = genderToSpeaker(gender);

    try {
      console.log(`[NativeTTS] Synthesizing: "${text.substring(0, 40)}..." (${speakerName})`);
      const startTime = Date.now();

      const segments = splitSentences(text);
      const audioChunks: Float32Array[] = [];

      for (const segment of segments) {
        console.log(`[NativeTTS] Segment: "${segment}"`);

        // Step 1: Keitaiso morphological analysis
        const words = await runKeitaiso(segment);
        console.log(`[NativeTTS] Keitaiso: ${words.length} morphemes`);
        for (const w of words) {
          console.log(`[NativeTTS]   word: surface="${w.surface}" pron="${w.pron}" pos="${w.pos}"`);
        }

        // Step 2: Convert to romaji
        const romaji = njdToRomajiWords(words);
        console.log(`[NativeTTS] Romaji: ${romaji} (${romaji.length} chars)`);

        if (romaji.length > SEQ_LEN_ENCODER) {
          console.warn(`[NativeTTS] Romaji too long (${romaji.length} > ${SEQ_LEN_ENCODER}), truncating`);
        }

        // Step 3: Encode romaji
        const textIds = encodeRomaji(romaji);

        // Step 4: Build pitch inputs
        const pitchInputs = buildPitchInputs(
          words, romaji,
          models.charDict!,
          models.totalDict ?? undefined,
        );

        // Step 5: Run PED model
        console.log(`[NativeTTS] Running PED (seqLen=${pitchInputs.seqLen})...`);
        const ped = await runPED(pitchInputs, speakerName);
        console.log(`[NativeTTS] PED done`);

        // Step 6-8: Run encoder → duration expand → decoder
        console.log(`[NativeTTS] Running Encoder (speaker=${speakerName}, textLen=${Math.min(pitchInputs.seqLen, SEQ_LEN_ENCODER)})...`);
        const audio = await runEncoderDecoder(textIds, ped, pitchInputs.seqLen, speakerName);
        audioChunks.push(audio);
      }

      // Concatenate segments
      const totalLen = audioChunks.reduce((sum, chunk) => sum + chunk.length, 0);
      const result = new Float32Array(totalLen);
      let offset = 0;
      for (const chunk of audioChunks) {
        result.set(chunk, offset);
        offset += chunk.length;
      }

      const elapsed = Date.now() - startTime;
      console.log(`[NativeTTS] Done: ${(totalLen / SAMPLE_RATE).toFixed(2)}s audio in ${elapsed}ms`);

      return result;
    } catch (err: any) {
      console.error('[NativeTTS] Synthesis error:', err.message);
      return null;
    } finally {
      isProcessingRef.current = false;
    }
  }, [models, gender, runKeitaiso, runPED, runEncoderDecoder]);

  const synthesizeToWavBase64 = useCallback(async (text: string): Promise<string | null> => {
    const audio = await synthesize(text);
    if (!audio) return null;
    return float32ToWavBase64(audio, SAMPLE_RATE);
  }, [synthesize]);

  return {
    synthesize,
    synthesizeToWavBase64,
    isReady: models.isReady,
  };
};

export default useNativeTTS;
