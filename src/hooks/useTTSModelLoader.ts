/**
 * TTS Model Loader Hook
 *
 * Loads bundled TFLite models for the native TTS pipeline based on gender:
 * - Keitaiso (keiyomibert_small.tflite, 47 MB) — morphological analysis (shared)
 * - PED (PED_small_litert.tflite, 56 MB) — pitch/energy/duration (shared)
 * - Encoder (8.6 MB) — text → latent (speaker-specific: ITAman or kiriyama)
 * - Decoder (29 MB) — latent → audio (speaker-specific: ITAman or kiriyama)
 *
 * Also loads bundled data files: all_char_dict.json, yomi_char_dict.json,
 * total_dict.json, weight_dict.json
 *
 * Large dicts (total_dict, weight_dict) are stored with first-character nesting
 * to stay under Hermes' 196K property limit. Proxy wrappers provide transparent
 * flat-object access to the rest of the codebase.
 *
 * All assets are bundled in the app — no network downloads required.
 */

import { useState, useRef, useCallback } from 'react';

// Bundled JSON dictionaries (loaded into JS bundle via require)
// Small dicts: flat objects (well under 196K properties)
import charDictJson from '../../assets/tts-tflite/all_char_dict.json';
import yomiDictJson from '../../assets/tts-tflite/yomi_char_dict.json';
// Large dicts: nested by first character to avoid Hermes property limit
import nestedTotalDict from '../../assets/tts-tflite/total_dict.json';
import nestedWeightDict from '../../assets/tts-tflite/weight_dict.json';

/**
 * Create a Proxy that makes a first-char-nested dict look flat.
 * Nested structure: { "あ": { "あい": value, ... }, "い": { ... }, ... }
 * Proxy exposes: proxy["あい"] → nested["あ"]["あい"]
 */
function createNestedProxy<V>(nested: Record<string, Record<string, V>>): Record<string, V> {
  return new Proxy({} as Record<string, V>, {
    get(_target, key: string | symbol) {
      if (typeof key !== 'string' || key.length === 0) return undefined;
      return nested[key[0]]?.[key];
    },
    has(_target, key: string | symbol) {
      if (typeof key !== 'string' || key.length === 0) return false;
      return nested[key[0]] != null && key in nested[key[0]];
    },
    ownKeys() {
      const keys: string[] = [];
      for (const bucket of Object.values(nested)) {
        keys.push(...Object.keys(bucket));
      }
      return keys;
    },
    getOwnPropertyDescriptor(_target, key: string | symbol) {
      if (typeof key !== 'string' || key.length === 0) return undefined;
      const val = nested[key[0]]?.[key];
      if (val !== undefined) {
        return { configurable: true, enumerable: true, value: val };
      }
      return undefined;
    },
  });
}

// Create flat-looking proxies over the nested dicts
const totalDictProxy = createNestedProxy(
  nestedTotalDict as unknown as Record<string, Record<string, Record<string, [string, string]>>>,
) as unknown as Record<string, Record<string, [string, string]>>;

const weightDictProxy = createNestedProxy(
  nestedWeightDict as unknown as Record<string, Record<string, number>>,
) as unknown as Record<string, number>;

export interface TTSModels {
  keitaisoModel: any | null;
  pedModel: any | null;
  encoderModel: any | null;
  decoderModel: any | null;
  charDict: Record<string, number> | null;
  yomiDict: Record<string, number> | null;
  totalDict: Record<string, Record<string, [string, string]>> | null;
  weightDict: Record<string, number> | null;
  isReady: boolean;
  isLoading: boolean;
  error: string | null;
  loadModels: () => Promise<void>;
}

interface UseTTSModelLoaderOptions {
  gender?: 'male' | 'female';
}

export const useTTSModelLoader = (options: UseTTSModelLoaderOptions = {}): TTSModels => {
  const { gender = 'male' } = options;
  const [keitaisoModel, setKeitaisoModel] = useState<any>(null);
  const [pedModel, setPedModel] = useState<any>(null);
  const [encoderModel, setEncoderModel] = useState<any>(null);
  const [decoderModel, setDecoderModel] = useState<any>(null);
  const [isReady, setIsReady] = useState(false);
  const [isLoading, setIsLoading] = useState(false);
  const [error, setError] = useState<string | null>(null);

  const isMountedRef = useRef(true);
  const loadedRef = useRef(false);

  const loadTFLiteModel = useCallback(async (
    asset: number,
    label: string,
  ): Promise<any> => {
    const { loadTensorflowModel } = require('react-native-fast-tflite');
    const delegates = ['nnapi', 'default'] as const;

    for (const delegate of delegates) {
      try {
        console.log(`[TTSModelLoader] Loading ${label} with delegate: ${delegate}`);
        const model = await loadTensorflowModel(asset, delegate);
        console.log(`[TTSModelLoader] ${label} loaded with delegate: ${delegate}`);
        return model;
      } catch (err: any) {
        console.warn(`[TTSModelLoader] ${label} delegate '${delegate}' failed:`, err.message);
      }
    }
    throw new Error(`All delegates failed for ${label}`);
  }, []);

  const loadModels = useCallback(async () => {
    if (loadedRef.current || isLoading) return;
    loadedRef.current = true;
    setIsLoading(true);
    setError(null);

    const speakerName = gender === 'female' ? 'kiriyama' : 'ITAman';

    try {
      console.log(`[TTSModelLoader] Loading TFLite models for ${speakerName}...`);

      // Load speaker-specific encoder/decoder
      const encAsset = gender === 'female'
        ? require('../../assets/tts-tflite/G_best_encoder_kiriyama.tflite')
        : require('../../assets/tts-tflite/G_best_encoder.tflite');
      const enc = await loadTFLiteModel(encAsset, `Encoder (${speakerName})`);
      if (!isMountedRef.current) return;

      const decAsset = gender === 'female'
        ? require('../../assets/tts-tflite/G_best_decoder_kiriyama.tflite')
        : require('../../assets/tts-tflite/G_best_decoder.tflite');
      const dec = await loadTFLiteModel(decAsset, `Decoder (${speakerName})`);
      if (!isMountedRef.current) return;

      // Load shared models
      const ped = await loadTFLiteModel(
        require('../../assets/tts-tflite/PED_small_litert.tflite'),
        'PED',
      );
      if (!isMountedRef.current) return;

      const kei = await loadTFLiteModel(
        require('../../assets/tts-tflite/keiyomibert_small.tflite'),
        'Keitaiso',
      );
      if (!isMountedRef.current) return;

      if (isMountedRef.current) {
        setKeitaisoModel(kei);
        setPedModel(ped);
        setEncoderModel(enc);
        setDecoderModel(dec);
        setIsReady(true);
        setIsLoading(false);
        console.log(`[TTSModelLoader] All TTS models loaded (${speakerName})`);
      }
    } catch (err: any) {
      console.error('[TTSModelLoader] Error:', err.message);
      if (isMountedRef.current) {
        setError(err.message);
        setIsLoading(false);
        loadedRef.current = false; // Allow retry
      }
    }
  }, [isLoading, loadTFLiteModel, gender]);

  return {
    keitaisoModel,
    pedModel,
    encoderModel,
    decoderModel,
    charDict: charDictJson as Record<string, number>,
    yomiDict: yomiDictJson as Record<string, number>,
    totalDict: totalDictProxy,
    weightDict: weightDictProxy,
    isReady,
    isLoading,
    error,
    loadModels,
  };
};

export default useTTSModelLoader;
