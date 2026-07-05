/**
 * Keitaiso Input Preparation
 *
 * Builds 11 input tensors for the KeiYomiBERT TFLite model.
 * Ported from infer_class.py:119-224 and data_utils.py:196-345.
 *
 * TFLite model shape constraints:
 *   japa:       [1, 128]       int64
 *   kouho_japa: [1, 16, 128, 10] int64
 *   kouho_hira: [1, 16, 128, 20] int64
 *   kouho_len:  [1, 16, 128]   int64
 *   japa_mask1: [1, 16, 128, 10] float32
 *   japa_mask2: [1, 16, 128, 10] float32
 *   hira_mask1: [1, 16, 128, 20] float32
 *   hira_mask2: [1, 16, 128, 20] float32
 *   pre_info:   [1, 128]       int64
 *   post_info:  [1, 128]       int64
 *   segment:    [1, 128]       int64
 */

// Model constants (from hparams.json)
const MAX_SEQ_LEN = 128;
const KOUHO_DIM = 16;        // Total candidate slots (0=pad, 1=no_answer, 2=unknown, 3..15=actual)
const KOUHO_MAX_NUM = 13;    // KOUHO_DIM - 3 (actual candidates)
const LIMIT_KOUHO_JAPA_LEN = 10;
const LIMIT_KOUHO_HIRA_LEN = 20;
const INFO_MAX_NUM = 16;
const MAX_KEI = 50;          // Max search range for dictionary matching

// Special indices
const PAD_IDX = 0;
const SOS_IDX = 1;  // Unknown word marker
const EOS_IDX = 2;  // No-answer marker
const BLANK_IDX = 3; // ▁

export type CharDict = Record<string, number>;
export type YomiDict = Record<string, number>;

// total_dict: surface → { reading → [dict_pitch, acc_pitch] }
// weight_dict: surface → weight (number)
export type TotalDict = Record<string, Record<string, [string, string]>>;
export type WeightDict = Record<string, number>;

// Candidate list: per character position, array of [kanji, reading] pairs
type KouhoList = [string, string][][];
type PaddedKouhoList = [string, string][][];

/**
 * Embed gradient mask: linspace(1, 0, len) and its reverse.
 */
function getEmbedMask(len: number): [Float32Array, Float32Array] {
  if (len <= 1) {
    return [new Float32Array([1]), new Float32Array([1])];
  }
  const mask1 = new Float32Array(len);
  const mask2 = new Float32Array(len);
  for (let i = 0; i < len; i++) {
    mask1[i] = 1.0 - i / (len - 1);
    mask2[i] = i / (len - 1);
  }
  return [mask1, mask2];
}

/**
 * Build pre_info and post_info arrays + kouho (candidate) list.
 * Ported from data_utils.py:make_info_array (lines 196-254).
 *
 * For each character position, finds all dictionary entries starting at that position
 * and accumulates weighted scores for pre/post boundary info.
 */
export function makeInfoArray(
  weightDict: WeightDict,
  totalDict: TotalDict,
  text: string,
): {
  preInfo: Int32Array;
  postInfo: Int32Array;
  kouhoList: KouhoList;
  maxKouhoJapaLen: number;
  maxKouhoHiraLen: number;
} {
  const chars = Array.from(text);
  const leng = chars.length;

  const kouhoList: KouhoList = new Array(leng).fill(null).map(() => []);
  const preInfo = new Int32Array(leng).fill(1);
  const postInfo = new Int32Array(leng).fill(1);
  let maxKouhoJapaLen = 1;
  let maxKouhoHiraLen = 1;

  for (let i = 0; i < leng; i++) {
    for (let j = i + 1; j <= Math.min(leng, i + MAX_KEI); j++) {
      const substr = chars.slice(i, j).join('');

      // Check weight_dict (use explicit get instead of 'in' for Proxy compatibility)
      if (weightDict[substr] !== undefined) {
        const kouho = substr;
        if (totalDict[kouho] !== undefined) {
          const readings = totalDict[kouho];
          for (const yomi of Object.keys(readings)) {
            kouhoList[i].push([kouho, yomi]);
            if (yomi.length > maxKouhoHiraLen) {
              maxKouhoHiraLen = yomi.length;
            }
          }
        }
        if (kouho.length > maxKouhoJapaLen) {
          maxKouhoJapaLen = kouho.length;
        }
        const w = weightDict[substr];
        preInfo[i] += Math.round(1 + w);
        postInfo[j - 1] += Math.round(1 + w);
      }
    }
  }

  // Clip to INFO_MAX_NUM
  for (let i = 0; i < leng; i++) {
    preInfo[i] = Math.min(preInfo[i], INFO_MAX_NUM);
    postInfo[i] = Math.min(postInfo[i], INFO_MAX_NUM);
  }

  return {
    preInfo,
    postInfo,
    kouhoList,
    maxKouhoJapaLen: Math.min(maxKouhoJapaLen, LIMIT_KOUHO_JAPA_LEN),
    maxKouhoHiraLen: Math.min(maxKouhoHiraLen, LIMIT_KOUHO_HIRA_LEN),
  };
}

/**
 * Pad candidate list to fixed count per position.
 * Ported from data_utils.py:make_padded_kouho_list_infer (lines 326-345).
 *
 * Sorts candidates by kanji length (descending), pads with ["▁","▁"].
 */
export function makePaddedKouhoList(
  kouhoList: KouhoList,
): PaddedKouhoList {
  const outputs: PaddedKouhoList = [];
  for (const thisKouhos of kouhoList) {
    // Sort by kanji length descending
    const sorted = [...thisKouhos].sort((a, b) => b[0].length - a[0].length);
    let selected: [string, string][];
    if (sorted.length > KOUHO_MAX_NUM) {
      selected = sorted.slice(0, KOUHO_MAX_NUM);
    } else if (sorted.length === KOUHO_MAX_NUM) {
      selected = [...sorted];
    } else {
      // Pad with blank markers
      selected = [
        ...sorted,
        ...new Array(KOUHO_MAX_NUM - sorted.length).fill(['▁', '▁'] as [string, string]),
      ];
    }
    outputs.push(selected);
  }
  return outputs;
}

function accessDict(dict: Record<string, number>, key: string): number {
  return dict[key] ?? dict['▁'] ?? BLANK_IDX;
}

export interface KeitaisoTensors {
  japa: Int32Array;         // [128]
  kouhoJapa: Int32Array;    // [16, 128, 10] = [KOUHO_DIM * MAX_SEQ_LEN * LIMIT_KOUHO_JAPA_LEN]
  kouhoHira: Int32Array;    // [16, 128, 20]
  kouhoLen: Int32Array;     // [16, 128]
  japaMask1: Float32Array;  // [16, 128, 10]
  japaMask2: Float32Array;  // [16, 128, 10]
  hiraMask1: Float32Array;  // [16, 128, 20]
  hiraMask2: Float32Array;  // [16, 128, 20]
  preInfo: Int32Array;      // [128]
  postInfo: Int32Array;     // [128]
  segment: Int32Array;      // [128]
  kouhoListPadded: PaddedKouhoList;
  textLen: number;
}

/**
 * Build all 11 input tensors for the Keitaiso TFLite model.
 * Ported from infer_class.py:make_input_tensor (lines 119-224).
 */
export function makeInputTensors(
  text: string,
  japaDict: CharDict,
  yomiDict: YomiDict,
  weightDict: WeightDict,
  totalDict: TotalDict,
): KeitaisoTensors {
  // Remove * separators for character-level processing
  const cleanText = text.replace(/\*/g, '');
  const chars = Array.from(cleanText);
  const textLen = chars.length;

  // Step 1: Build info arrays and candidate lists
  const {
    preInfo: rawPreInfo,
    postInfo: rawPostInfo,
    kouhoList,
    maxKouhoJapaLen: _mjl,
    maxKouhoHiraLen: _mhl,
  } = makeInfoArray(weightDict, totalDict, cleanText);

  // Fixed lengths for TFLite model
  const maxKouhoJapaLen = LIMIT_KOUHO_JAPA_LEN;
  const maxKouhoHiraLen = LIMIT_KOUHO_HIRA_LEN;

  // Step 2: Pad candidates
  const kouhoListPadded = makePaddedKouhoList(kouhoList);

  // Step 3: Build output arrays (flattened for TFLite)
  const japa = new Int32Array(MAX_SEQ_LEN); // Padded with 0
  const kouhoJapa = new Int32Array(KOUHO_DIM * MAX_SEQ_LEN * maxKouhoJapaLen).fill(BLANK_IDX);
  const kouhoHira = new Int32Array(KOUHO_DIM * MAX_SEQ_LEN * maxKouhoHiraLen).fill(BLANK_IDX);
  const kouhoLen = new Int32Array(KOUHO_DIM * MAX_SEQ_LEN);
  const japaMask1 = new Float32Array(KOUHO_DIM * MAX_SEQ_LEN * maxKouhoJapaLen);
  const japaMask2 = new Float32Array(KOUHO_DIM * MAX_SEQ_LEN * maxKouhoJapaLen);
  const hiraMask1 = new Float32Array(KOUHO_DIM * MAX_SEQ_LEN * maxKouhoHiraLen);
  const hiraMask2 = new Float32Array(KOUHO_DIM * MAX_SEQ_LEN * maxKouhoHiraLen);
  const preInfo = new Int32Array(MAX_SEQ_LEN);
  const postInfo = new Int32Array(MAX_SEQ_LEN);
  const segment = new Int32Array(MAX_SEQ_LEN);

  // Helper: index into flat [kouho_dim, seq_len, char_len] array
  const kjIdx = (k: number, s: number, c: number) => k * MAX_SEQ_LEN * maxKouhoJapaLen + s * maxKouhoJapaLen + c;
  const khIdx = (k: number, s: number, c: number) => k * MAX_SEQ_LEN * maxKouhoHiraLen + s * maxKouhoHiraLen + c;
  const klIdx = (k: number, s: number) => k * MAX_SEQ_LEN + s;

  // Preset mask for no-answer (slot 1) and unknown (slot 2): first position = 1.0
  for (let s = 0; s < MAX_SEQ_LEN; s++) {
    japaMask1[kjIdx(1, s, 0)] = 1.0;
    japaMask2[kjIdx(1, s, 0)] = 1.0;
    hiraMask1[khIdx(1, s, 0)] = 1.0;
    hiraMask2[khIdx(1, s, 0)] = 1.0;
    japaMask1[kjIdx(2, s, 0)] = 1.0;
    japaMask2[kjIdx(2, s, 0)] = 1.0;
    hiraMask1[khIdx(2, s, 0)] = 1.0;
    hiraMask2[khIdx(2, s, 0)] = 1.0;
  }

  // Fill tensors character by character
  const noKouhoJapaIdx = japaDict['▁'] ?? BLANK_IDX;
  const noAnsJapaIdx = japaDict['<EOS>'] ?? EOS_IDX;
  const unknownJapaIdx = japaDict['<SOS>'] ?? SOS_IDX;
  const noKouhoHiraIdx = yomiDict['▁'] ?? BLANK_IDX;
  const noAnsHiraIdx = yomiDict['<EOS>'] ?? EOS_IDX;
  const unknownHiraIdx = yomiDict['<SOS>'] ?? SOS_IDX;

  for (let pos = 0; pos < Math.min(textLen, MAX_SEQ_LEN); pos++) {
    const ch = chars[pos];
    japa[pos] = accessDict(japaDict, ch);
    segment[pos] = 1;
    preInfo[pos] = rawPreInfo[pos] ?? 1;
    postInfo[pos] = rawPostInfo[pos] ?? 1;

    const koList = kouhoListPadded[pos];

    // Slot 0: pad/blank candidate
    for (let c = 0; c < maxKouhoJapaLen; c++) {
      kouhoJapa[kjIdx(0, pos, c)] = noKouhoJapaIdx;
    }
    for (let c = 0; c < maxKouhoHiraLen; c++) {
      kouhoHira[khIdx(0, pos, c)] = noKouhoHiraIdx;
    }
    kouhoLen[klIdx(0, pos)] = 0;

    // Slot 1: no-answer
    for (let c = 0; c < maxKouhoJapaLen; c++) {
      kouhoJapa[kjIdx(1, pos, c)] = noAnsJapaIdx;
    }
    for (let c = 0; c < maxKouhoHiraLen; c++) {
      kouhoHira[khIdx(1, pos, c)] = noAnsHiraIdx;
    }
    kouhoLen[klIdx(1, pos)] = 0;

    // Slot 2: unknown
    for (let c = 0; c < maxKouhoJapaLen; c++) {
      kouhoJapa[kjIdx(2, pos, c)] = unknownJapaIdx;
    }
    for (let c = 0; c < maxKouhoHiraLen; c++) {
      kouhoHira[khIdx(2, pos, c)] = unknownHiraIdx;
    }
    kouhoLen[klIdx(2, pos)] = 0;

    // Slots 3..15: actual candidates
    for (let j = 0; j < koList.length; j++) {
      const slotIdx = j + 3;
      if (slotIdx >= KOUHO_DIM) break;

      const [koJa, koHi] = koList[j];

      // Encode kanji candidate (padded to maxKouhoJapaLen)
      const jaChars = Array.from(koJa).slice(0, maxKouhoJapaLen);
      for (let c = 0; c < maxKouhoJapaLen; c++) {
        kouhoJapa[kjIdx(slotIdx, pos, c)] = c < jaChars.length
          ? accessDict(japaDict, jaChars[c])
          : noKouhoJapaIdx;
      }

      // Encode hiragana candidate (padded to maxKouhoHiraLen)
      const hiChars = Array.from(koHi).slice(0, maxKouhoHiraLen);
      for (let c = 0; c < maxKouhoHiraLen; c++) {
        kouhoHira[khIdx(slotIdx, pos, c)] = c < hiChars.length
          ? accessDict(yomiDict, hiChars[c])
          : noKouhoHiraIdx;
      }

      // Candidate length
      kouhoLen[klIdx(slotIdx, pos)] = koJa === '▁' ? 0 : Array.from(koJa).length;

      // Embed gradient masks
      const [jaMask1, jaMask2] = getEmbedMask(Array.from(koJa).length);
      const [hiMask1, hiMask2] = getEmbedMask(Array.from(koHi).length);
      for (let c = 0; c < Math.min(jaMask1.length, maxKouhoJapaLen); c++) {
        japaMask1[kjIdx(slotIdx, pos, c)] = jaMask1[c];
        japaMask2[kjIdx(slotIdx, pos, c)] = jaMask2[c];
      }
      for (let c = 0; c < Math.min(hiMask1.length, maxKouhoHiraLen); c++) {
        hiraMask1[khIdx(slotIdx, pos, c)] = hiMask1[c];
        hiraMask2[khIdx(slotIdx, pos, c)] = hiMask2[c];
      }
    }
  }

  return {
    japa,
    kouhoJapa,
    kouhoHira,
    kouhoLen,
    japaMask1,
    japaMask2,
    hiraMask1,
    hiraMask2,
    preInfo,
    postInfo,
    segment,
    kouhoListPadded,
    textLen,
  };
}

/**
 * Load character dictionary from JSON.
 * JSON format: { "char": id, ... }
 */
export function loadCharDict(json: Record<string, number>): CharDict {
  return json;
}

/**
 * Load total dictionary from JSON.
 * JSON format: { "surface": { "reading": ["dict_pitch", "acc_pitch"], ... }, ... }
 */
export function loadTotalDict(json: Record<string, Record<string, [string, string]>>): TotalDict {
  return json;
}

/**
 * Load weight dictionary from JSON.
 * JSON format: { "surface": weight, ... }
 */
export function loadWeightDict(json: Record<string, number>): WeightDict {
  return json;
}
