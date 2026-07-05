/**
 * Text Encoder
 *
 * Encodes romaji text and NJD word info into integer ID arrays for the TTS models.
 * Ported from test_kiriyama.py:389-519.
 *
 * Dictionaries hardcoded from:
 * - alpha_yomi_dict.pkl → ROMA_DICT
 * - hinshi_dict.tsv → HINSHI_DICT
 * - pitch_dict.tsv → PITCH_DICT
 */

import { katakanaToRomaji, type NjdWord } from './romajiConverter';

// Romaji character → ID (from alpha_yomi_dict.pkl)
export const ROMA_DICT: Record<string, number> = {
  '<PAD>': 0, '<SOS>': 1, '<EOS>': 2, '▁': 3, '*': 4,
  'a': 5, 'b': 6, 'c': 7, 'd': 8, 'e': 9, 'f': 10, 'g': 11,
  'h': 12, 'i': 13, 'j': 14, 'k': 15, 'l': 16, 'm': 17, 'n': 18,
  'o': 19, 'p': 20, 'q': 21, 'r': 22, 's': 23, 't': 24, 'u': 25,
  'v': 26, 'w': 27, 'x': 28, 'y': 29, 'z': 30,
  'Q': 31, 'N': 32, ',': 33, '.': 34, '[': 35, ']': 36, '?': 37,
};

// POS tag → ID (from hinshi_dict.tsv)
export const HINSHI_DICT: Record<string, number> = {
  '<PAD>': 0, '<SOS>': 1, '<EOS>': 2, '▁': 3, '*': 4,
  '感動詞': 5, '記号': 6, '名詞': 7, '助動詞': 8, '助詞': 9,
  '動詞': 10, '副詞': 11, '接頭詞': 12, '接続詞': 13, '連体詞': 14,
  '形容詞': 15, 'フィラー': 16, 'その他': 17,
};

// Pitch accent symbol → ID (from pitch_dict.tsv)
export const PITCH_DICT: Record<string, number> = {
  '<PAD>': 0, '<SOS>': 1, '<EOS>': 2, '▁': 3, '*': 4,
  '0': 5, '1': 6, '2': 7, '3': 8, '4': 9, '5': 10, '6': 11,
  '7': 12, '8': 13,
};

const BLANK_HINSHI = HINSHI_DICT['▁'];
const BLANK_PITCH = PITCH_DICT['▁'];
const STAR_HINSHI = HINSHI_DICT['*'];
const STAR_PITCH = PITCH_DICT['*'];

/**
 * Encode romaji text to integer IDs.
 */
export function encodeRomaji(text: string): number[] {
  const unkId = ROMA_DICT['▁'];
  return Array.from(text).map(c => ROMA_DICT[c] ?? unkId);
}

// Vowel row mapping for ー normalization in dictionary lookup
const KATA_VOWEL: Record<string, string> = {};
for (const [row, vowel] of [
  ['アカサタナハマヤラワガザダバパ', 'ア'],
  ['イキシチニヒミリギジヂビピ', 'イ'],
  ['ウクスツヌフムユルグズヅブプ', 'ウ'],
  ['エケセテネヘメレゲゼデベペ', 'エ'],
  ['オコソトノホモヨロヲゴゾドボポ', 'オ'],
] as const) {
  for (const ch of row) KATA_VOWEL[ch] = vowel;
}
for (const [ch, v] of [
  ['ャ', 'ア'], ['ュ', 'ウ'], ['ョ', 'オ'],
  ['ァ', 'ア'], ['ィ', 'イ'], ['ゥ', 'ウ'], ['ェ', 'エ'], ['ォ', 'オ'],
] as const) {
  KATA_VOWEL[ch] = v;
}

/**
 * Normalize pronunciation for dictionary lookup.
 * Handles: strip apostrophe, ー→vowel, particle は/へ.
 */
export function normalizePronForLookup(pron: string, surface: string, pos: string): string {
  // Strip devoicing markers
  pron = pron.replace(/['\u2019]+$/, '');

  // Particle exceptions
  if (surface === 'は' && pos === '助詞') return 'ハ';
  if (surface === 'へ' && pos === '助詞') return 'ヘ';

  if (!pron.includes('ー')) return pron;

  const result = Array.from(pron);
  for (let i = 0; i < result.length; i++) {
    if (result[i] === 'ー' && i > 0) {
      const prev = result[i - 1];
      const vowelRow = KATA_VOWEL[prev] || 'ウ';
      if (vowelRow === 'オ') result[i] = 'ウ';
      else if (vowelRow === 'エ') result[i] = 'イ';
      else result[i] = vowelRow;
    }
  }
  return result.join('');
}

export type TotalDict = Record<string, Record<string, [string, string]>>;

/**
 * Look up dict_pitch and acc_pitch from total_dict.
 */
export function lookupPitchAccent(
  totalDict: TotalDict,
  surface: string,
  pron: string,
  pos: string,
): [string, string] {
  const normPron = normalizePronForLookup(pron, surface, pos);

  // Exact match
  if (totalDict[surface]?.[normPron]) {
    return totalDict[surface][normPron];
  }

  // Fallback: try with エ段→エ, オ段→オ
  if (pron.includes('ー')) {
    const result2 = Array.from(pron.replace(/['\u2019]+$/, ''));
    for (let i = 0; i < result2.length; i++) {
      if (result2[i] === 'ー' && i > 0) {
        const prev = result2[i - 1];
        const vowelRow = KATA_VOWEL[prev] || 'ウ';
        if (vowelRow === 'オ') result2[i] = 'オ';
        else if (vowelRow === 'エ') result2[i] = 'エ';
        else result2[i] = vowelRow;
      }
    }
    const altPron = result2.join('');
    if (totalDict[surface]?.[altPron]) {
      return totalDict[surface][altPron];
    }
  }

  // Fallback: first reading for this surface
  if (totalDict[surface]) {
    const readings = Object.values(totalDict[surface]);
    if (readings.length > 0) return readings[0];
  }

  return ['', ''];
}

export interface PitchInputs {
  japaIds: number[];
  hiraIds: number[];
  hinshiIds: number[];
  dictPitchIds: number[];
  accPitchIds: number[];
  seqLen: number;
}

/**
 * Build all 5 pitch model input arrays from NJD words + romaji.
 * japaDict: all_char_dict (character → ID)
 * totalDict: total_dict_300k for pitch accent lookup (optional)
 */
export function buildPitchInputs(
  words: NjdWord[],
  romaji: string,
  japaDict: Record<string, number>,
  totalDict?: TotalDict,
): PitchInputs {
  const textIds = encodeRomaji(romaji);
  const hiraIds = [...textIds]; // Same encoding for hira

  const japaIds: number[] = [];
  const hinshiIds: number[] = [];
  const dictPitchIds: number[] = [];
  const accPitchIds: number[] = [];

  const BLANK_JAPA = japaDict['▁'] ?? 3;
  const STAR_JAPA = japaDict['*'] ?? 4;

  // Count total meaningful words (for star separator logic)
  let totalWords = 0;
  for (const w of words) {
    if (w.pos !== '記号' || ['、', '，', ',', '。', '．', '.'].includes(w.surface)) {
      totalWords++;
    }
  }

  let wordCount = 0;

  for (const item of words) {
    const { surface, pron, pos } = item;

    if (pos === '記号') {
      if (['、', '，', ','].includes(surface)) {
        // Comma punctuation
        japaIds.push(japaDict[surface] ?? BLANK_JAPA);
        hinshiIds.push(HINSHI_DICT['記号'] ?? BLANK_HINSHI);
        dictPitchIds.push(BLANK_PITCH);
        accPitchIds.push(BLANK_PITCH);
      } else if (['。', '．', '.'].includes(surface)) {
        // Period punctuation
        japaIds.push(japaDict[surface] ?? BLANK_JAPA);
        hinshiIds.push(HINSHI_DICT['記号'] ?? BLANK_HINSHI);
        dictPitchIds.push(BLANK_PITCH);
        accPitchIds.push(BLANK_PITCH);
      } else {
        continue;
      }
    } else {
      const romaWord = katakanaToRomaji(pron);
      if (!romaWord) continue;
      const romaLen = romaWord.length;

      // JAPA: left-justified surface chars + ▁ padding
      for (const ch of surface) {
        japaIds.push(japaDict[ch] ?? BLANK_JAPA);
      }
      const padLen = romaLen - surface.length;
      for (let j = 0; j < padLen; j++) {
        japaIds.push(BLANK_JAPA);
      }

      // HINSHI: POS at position 0 + ▁ for rest
      hinshiIds.push(HINSHI_DICT[pos] ?? BLANK_HINSHI);
      for (let j = 0; j < romaLen - 1; j++) {
        hinshiIds.push(BLANK_HINSHI);
      }

      // DICT_PITCH & ACC_PITCH from dictionary
      let [dpStr, apStr] = totalDict
        ? lookupPitchAccent(totalDict, surface, pron, pos)
        : ['', ''];

      // Pad/truncate dict_pitch to romaLen
      if (!dpStr) dpStr = '▁'.repeat(romaLen);
      else if (dpStr.length > romaLen) dpStr = dpStr.slice(0, romaLen);
      else if (dpStr.length < romaLen) dpStr += '▁'.repeat(romaLen - dpStr.length);
      for (const ch of dpStr) {
        dictPitchIds.push(PITCH_DICT[ch] ?? BLANK_PITCH);
      }

      // Pad/truncate acc_pitch to romaLen
      if (!apStr) apStr = '▁'.repeat(romaLen);
      else if (apStr.length > romaLen) apStr = apStr.slice(0, romaLen);
      else if (apStr.length < romaLen) apStr += '▁'.repeat(romaLen - apStr.length);
      for (const ch of apStr) {
        accPitchIds.push(PITCH_DICT[ch] ?? BLANK_PITCH);
      }
    }

    // Add * separator between morphemes
    wordCount++;
    if (wordCount < totalWords) {
      japaIds.push(STAR_JAPA);
      hinshiIds.push(STAR_HINSHI);
      dictPitchIds.push(STAR_PITCH);
      accPitchIds.push(STAR_PITCH);
    }
  }

  // Trim/pad to match romaji length
  const seqLen = romaji.length;
  const trim = (arr: number[]) => {
    if (arr.length > seqLen) return arr.slice(0, seqLen);
    if (arr.length < seqLen) return [...arr, ...new Array(seqLen - arr.length).fill(0)];
    return arr;
  };

  return {
    japaIds: trim(japaIds),
    hiraIds: hiraIds,
    hinshiIds: trim(hinshiIds),
    dictPitchIds: trim(dictPitchIds),
    accPitchIds: trim(accPitchIds),
    seqLen,
  };
}
