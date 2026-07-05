/**
 * Keitaiso Postprocessing
 *
 * Processes KeiYomiBERT TFLite model outputs to extract morpheme boundaries,
 * readings, and POS tags.
 * Ported from infer_class.py:262-425.
 *
 * Model outputs:
 *   hinshi_logits: [1, 128, 18] — POS tag logits per character
 *   label_logits:  [1, 128, 16] — candidate selection logits per character
 */

import type { NjdWord } from './romajiConverter';

const HINSHI_LIST = [
  '<PAD>', '<SOS>', '<EOS>', '▁', '*',
  '感動詞', '記号', '名詞', '助動詞', '助詞',
  '動詞', '副詞', '接頭詞', '接続詞', '連体詞',
  '形容詞', 'フィラー', 'その他',
];

type PaddedKouhoList = [string, string][][];
type TotalDict = Record<string, Record<string, [string, string]>>;

/**
 * Softmax over an array.
 */
function softmax(logits: Float32Array, start: number, len: number): Float32Array {
  const result = new Float32Array(len);
  let maxVal = -Infinity;
  for (let i = 0; i < len; i++) {
    if (logits[start + i] > maxVal) maxVal = logits[start + i];
  }
  let sumExp = 0;
  for (let i = 0; i < len; i++) {
    result[i] = Math.exp(logits[start + i] - maxVal);
    sumExp += result[i];
  }
  for (let i = 0; i < len; i++) {
    result[i] /= sumExp;
  }
  return result;
}

/**
 * Argmax over a range of values.
 */
function argmax(arr: Float32Array, start: number, len: number): number {
  let maxIdx = 0;
  let maxVal = arr[start];
  for (let i = 1; i < len; i++) {
    if (arr[start + i] > maxVal) {
      maxVal = arr[start + i];
      maxIdx = i;
    }
  }
  return maxIdx;
}

/**
 * Try to get reading for a word from total_dict.
 * Simple lookup — returns first available reading or the word itself if katakana/hiragana.
 */
function tryGetYomi(
  ja: string,
  totalDict: TotalDict,
): string {
  if (totalDict[ja]) {
    const readings = Object.keys(totalDict[ja]);
    if (readings.length > 0) return readings[0];
  }

  // Check if it's already hiragana → convert to katakana
  if (/^[\u3041-\u309F]+$/.test(ja)) {
    return hiraToKata(ja);
  }

  // Check if it's already katakana
  if (/^[\u30A1-\u30FF・ー]+$/.test(ja)) {
    return ja;
  }

  return '▁';
}

/**
 * Convert hiragana to katakana.
 */
function hiraToKata(text: string): string {
  return Array.from(text).map(ch => {
    const code = ch.charCodeAt(0);
    // Hiragana range: 0x3041-0x3096 → Katakana: 0x30A1-0x30F6
    if (code >= 0x3041 && code <= 0x3096) {
      return String.fromCharCode(code + 0x60);
    }
    return ch;
  }).join('');
}

/**
 * Get replacement morphemes when there's a gap (hole) in predictions.
 * Ported from infer_class.py:get_ana_replace_keitaiso (lines 226-256).
 */
function getAnaReplaceKeitaiso(
  labelSoftmaxed: Float32Array[],
  hinshiPredIds: number[],
  kouhoListPadded: PaddedKouhoList,
  sta: number,
  size: number,
): Array<[string, string, string]> {
  let replacedSize = 0;
  const outKeis: Array<[string, string, string]> = [];

  while (replacedSize < size) {
    if (sta >= labelSoftmaxed.length) break;

    const scores = labelSoftmaxed[sta];
    // Get sorted indices descending
    const indices = Array.from({ length: scores.length }, (_, i) => i);
    indices.sort((a, b) => scores[b] - scores[a]);

    const kouhoPadded = kouhoListPadded[sta];
    const hinshiPredId = hinshiPredIds[sta];

    let found = false;
    for (const kouhoIdx of indices) {
      if (kouhoIdx >= kouhoPadded.length) continue;
      const [koJa, koHi] = kouhoPadded[kouhoIdx];
      const koHin = HINSHI_LIST[hinshiPredId] ?? '名詞';

      if (koJa === '▁') {
        // No useful candidate — give up
        return [];
      }

      if (Array.from(koJa).length <= size) {
        replacedSize += Array.from(koJa).length;
        outKeis.push([koJa, koHi, koHin]);
        sta += Array.from(koJa).length;
        found = true;
        break;
      }
    }

    if (!found) break;
  }

  return outKeis;
}

/**
 * Process Keitaiso model outputs into morpheme list.
 * Ported from infer_class.py:inference (lines 262-425).
 *
 * @param hinshiLogits  [128, 18] flattened — POS logits
 * @param labelLogits   [128, 16] flattened — candidate label logits
 * @param kouhoListPadded Per-position padded candidate list
 * @param text Original input text (without *)
 * @param totalDict For reading lookup of unknown words
 */
export function processKeitaisoOutput(
  hinshiLogits: Float32Array,
  labelLogits: Float32Array,
  kouhoListPadded: PaddedKouhoList,
  text: string,
  totalDict: TotalDict,
): NjdWord[] {
  const chars = Array.from(text);
  const textLen = chars.length;
  const numHinshi = 18;
  const numLabels = 16;

  // Compute predictions
  // hinshi_pred_ids: argmax over positions 5+ (skip PAD/SOS/EOS/▁/*) + 5
  const hinshiPredIds: number[] = [];
  for (let i = 0; i < textLen; i++) {
    const base = i * numHinshi;
    const idx = argmax(hinshiLogits, base + 5, numHinshi - 5) + 5;
    hinshiPredIds.push(idx);
  }

  // label_pred_ids: argmax - 3 (to map: 0→pad=-3, 1→no_ans=-2, 2→unknown=-1, 3+→candidate idx)
  const labelPredIds: number[] = [];
  for (let i = 0; i < textLen; i++) {
    const base = i * numLabels;
    const idx = argmax(labelLogits, base, numLabels) - 3;
    labelPredIds.push(idx);
  }

  // Softmax over label positions 3+ (for gap-filling)
  const labelSoftmaxed: Float32Array[] = [];
  for (let i = 0; i < textLen; i++) {
    const base = i * numLabels;
    labelSoftmaxed.push(softmax(labelLogits, base + 3, numLabels - 3));
  }

  // Reconstruct morphemes
  const outJapaList: string[] = [];
  const outHiraList: string[] = [];
  const outHinshiList: string[] = [];

  let posCnt = 0;
  let michigoTmp = '';

  for (let i = 0; i < textLen; i++) {
    const hinshiPredId = hinshiPredIds[i];
    const labelPredId = labelPredIds[i];

    // Unknown word: label_pred_id == -1
    if (labelPredId === -1) {
      if (posCnt > i) continue; // Overlap from previous morpheme
      if (michigoTmp.length > 0) {
        // Flush previous unknown word
        const mHinshiId = hinshiPredIds[i - Array.from(michigoTmp).length];
        const mHinshi = HINSHI_LIST[mHinshiId] ?? '名詞';
        outJapaList.push(michigoTmp);
        posCnt += Array.from(michigoTmp).length;
        outHiraList.push(tryGetYomi(michigoTmp, totalDict));
        outHinshiList.push(mHinshi);
        michigoTmp = '';
      }
      michigoTmp += chars[i];
    }

    // Gap (hole): label_pred_id == -2
    if (labelPredId === -2) {
      if (michigoTmp.length > 0) {
        michigoTmp += chars[i];
      } else if (posCnt <= i) {
        // Determine gap size
        let gapSize = 0;
        while (i + gapSize < textLen && labelPredIds[i + gapSize] === -2) {
          gapSize++;
        }
        const anaKeis = getAnaReplaceKeitaiso(
          labelSoftmaxed, hinshiPredIds, kouhoListPadded, i, gapSize,
        );
        if (anaKeis.length === 0) {
          michigoTmp += chars[i];
        } else {
          for (const [anaJa, anaHi, anaHin] of anaKeis) {
            outJapaList.push(anaJa);
            outHiraList.push(anaHi);
            outHinshiList.push(anaHin);
            posCnt += Array.from(anaJa).length;
          }
        }
      }
    }

    // Known candidate: label_pred_id > -1
    if (labelPredId > -1) {
      // Flush unknown word buffer
      if (michigoTmp.length > 0) {
        const mHinshiId = hinshiPredIds[i - Array.from(michigoTmp).length];
        const mHinshi = HINSHI_LIST[mHinshiId] ?? '名詞';
        outJapaList.push(michigoTmp);
        posCnt += Array.from(michigoTmp).length;
        outHiraList.push(tryGetYomi(michigoTmp, totalDict));
        outHinshiList.push(mHinshi);
        michigoTmp = '';
      }

      if (labelPredId >= kouhoListPadded[i]?.length) continue;
      const predKouho = kouhoListPadded[i][labelPredId];
      let predHinshi = HINSHI_LIST[hinshiPredId] ?? '名詞';
      let [predJapa, predHira] = predKouho;

      // Handle overlap with previous morpheme
      if (posCnt > i) {
        if (posCnt >= i + Array.from(predJapa).length) {
          continue; // Fully contained — skip
        }
        // Partial overlap: trim and try to find in candidates
        const overlapNum = Array.from(predJapa).length - (i + Array.from(predJapa).length - posCnt);
        const trimmedJapa = Array.from(predJapa).slice(overlapNum).join('');
        const trimIdx = i + overlapNum;

        // Look for trimmed version in candidates at adjusted position
        if (trimIdx < kouhoListPadded.length) {
          const newKouho = kouhoListPadded[trimIdx]?.find(
            ([ja]) => ja === trimmedJapa,
          );
          if (newKouho) {
            [predJapa, predHira] = newKouho;
            const newHinshiId = hinshiPredIds[trimIdx];
            predHinshi = HINSHI_LIST[newHinshiId] ?? '名詞';
          } else {
            predJapa = trimmedJapa;
            predHira = tryGetYomi(predJapa, totalDict);
          }
        }
      }

      outJapaList.push(predJapa);
      outHiraList.push(predHira);
      outHinshiList.push(predHinshi);
      posCnt += Array.from(predJapa).length;
    }
  }

  // Flush remaining unknown
  if (michigoTmp.length > 0) {
    const lastIdx = textLen - 1;
    const mHinshiId = hinshiPredIds[lastIdx - Array.from(michigoTmp).length + 1] ?? 7;
    const mHinshi = HINSHI_LIST[mHinshiId] ?? '名詞';
    outJapaList.push(michigoTmp);
    outHiraList.push(tryGetYomi(michigoTmp, totalDict));
    outHinshiList.push(mHinshi);
  }

  // Convert to NjdWord array
  const words: NjdWord[] = [];
  for (let i = 0; i < outJapaList.length; i++) {
    words.push({
      surface: outJapaList[i],
      pron: outHiraList[i],
      pos: outHinshiList[i],
    });
  }

  return words;
}
