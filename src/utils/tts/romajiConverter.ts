/**
 * Romaji Converter
 *
 * Converts katakana pronunciation strings to romaji text with word separators.
 * Ported from test_kiriyama.py:177-250 (Hepburn romanization).
 */

const KATA_TO_ROMA: Record<string, string> = {
  'ア': 'a', 'イ': 'i', 'ウ': 'u', 'エ': 'e', 'オ': 'o',
  'カ': 'ka', 'キ': 'ki', 'ク': 'ku', 'ケ': 'ke', 'コ': 'ko',
  'サ': 'sa', 'シ': 'shi', 'ス': 'su', 'セ': 'se', 'ソ': 'so',
  'タ': 'ta', 'チ': 'chi', 'ツ': 'tsu', 'テ': 'te', 'ト': 'to',
  'ナ': 'na', 'ニ': 'ni', 'ヌ': 'nu', 'ネ': 'ne', 'ノ': 'no',
  'ハ': 'ha', 'ヒ': 'hi', 'フ': 'fu', 'ヘ': 'he', 'ホ': 'ho',
  'マ': 'ma', 'ミ': 'mi', 'ム': 'mu', 'メ': 'me', 'モ': 'mo',
  'ヤ': 'ya', 'ユ': 'yu', 'ヨ': 'yo',
  'ラ': 'ra', 'リ': 'ri', 'ル': 'ru', 'レ': 're', 'ロ': 'ro',
  'ワ': 'wa', 'ヲ': 'wo', 'ン': 'N', 'ッ': 'Q',
  'ガ': 'ga', 'ギ': 'gi', 'グ': 'gu', 'ゲ': 'ge', 'ゴ': 'go',
  'ザ': 'za', 'ジ': 'ji', 'ズ': 'zu', 'ゼ': 'ze', 'ゾ': 'zo',
  'ダ': 'da', 'ヂ': 'di', 'ヅ': 'du', 'デ': 'de', 'ド': 'do',
  'バ': 'ba', 'ビ': 'bi', 'ブ': 'bu', 'ベ': 'be', 'ボ': 'bo',
  'パ': 'pa', 'ピ': 'pi', 'プ': 'pu', 'ペ': 'pe', 'ポ': 'po',
  'ャ': 'ya', 'ュ': 'yu', 'ョ': 'yo',
  'ァ': 'a', 'ィ': 'i', 'ゥ': 'u', 'ェ': 'e', 'ォ': 'o',
};

const CONSONANT_OF: Record<string, string> = {
  'ki': 'ky', 'shi': 'sh', 'chi': 'ch', 'ni': 'ny', 'hi': 'hy',
  'mi': 'my', 'ri': 'ry', 'gi': 'gy', 'ji': 'j', 'di': 'dy',
  'bi': 'by', 'pi': 'py',
};

const SMALL_KANA = new Set(['ャ', 'ュ', 'ョ', 'ァ', 'ィ', 'ゥ', 'ェ', 'ォ']);

/**
 * Convert a katakana string to romaji.
 */
export function katakanaToRomaji(kana: string): string {
  const result: string[] = [];
  const chars = Array.from(kana);
  let i = 0;
  while (i < chars.length) {
    const c = chars[i];
    // Skip devoicing markers
    if (c === "'" || c === '\u2019') {
      i++;
      continue;
    }
    // Long vowel mark: repeat previous vowel
    if (c === '\u30FC') {
      if (result.length > 0) {
        const last = result[result.length - 1];
        if ('aiueo'.includes(last)) {
          result.push(last);
        }
      }
      i++;
      continue;
    }
    const roma = KATA_TO_ROMA[c];
    if (roma !== undefined) {
      // Check for small kana combination
      if (i + 1 < chars.length && SMALL_KANA.has(chars[i + 1])) {
        const small = KATA_TO_ROMA[chars[i + 1]];
        if (small !== undefined) {
          const consonant = CONSONANT_OF[roma];
          if (consonant) {
            // e.g., ki + ya → kya: consonant='ky' + small last char='a'
            const combined = consonant + small[small.length - 1];
            for (const ch of combined) result.push(ch);
          } else {
            for (const ch of roma) result.push(ch);
            for (const ch of small) result.push(ch);
          }
          i += 2;
          continue;
        }
      }
      for (const ch of roma) result.push(ch);
    }
    i++;
  }
  return result.join('');
}

export interface NjdWord {
  surface: string;
  pron: string;
  pos: string;
}

/**
 * Apply NJD-style pronunciation fixes.
 * In Japanese, the particle は is pronounced "wa" (ワ) not "ha" (ハ),
 * and the particle へ is pronounced "e" (エ) not "he" (ヘ).
 */
function fixParticlePron(pron: string, surface: string, pos: string): string {
  // Particle は → ワ
  if (pos === '助詞' && surface === 'は') return 'ワ';
  // Particle へ → エ
  if (pos === '助詞' && surface === 'へ') return 'エ';
  // Words ending with は where it's the topic particle (e.g., こんにちは)
  if (surface.endsWith('は') && pron.endsWith('ハ')) {
    return pron.slice(0, -1) + 'ワ';
  }
  return pron;
}

/**
 * Convert NJD word list to romaji with * word separators.
 * Replaces pyopenjtalk.run_frontend() output processing.
 */
export function njdToRomajiWords(words: NjdWord[]): string {
  const parts: string[] = [];
  for (const word of words) {
    if (word.pos === '記号') {
      if (['、', '，', ','].includes(word.surface)) {
        parts.push(',');
      } else if (['。', '．', '.'].includes(word.surface)) {
        parts.push('.');
      } else if (['！', '!'].includes(word.surface)) {
        parts.push('.');
      } else if (['？', '?'].includes(word.surface)) {
        parts.push('?');
      }
    } else {
      let pron = word.pron === '▁' ? '' : word.pron;
      if (pron) pron = fixParticlePron(pron, word.surface, word.pos);
      const roma = pron ? katakanaToRomaji(pron) : '';
      if (roma) {
        parts.push(roma);
      }
    }
  }
  // Ensure ending with period
  if (parts.length === 0 || parts[parts.length - 1] !== '.') {
    parts.push('.');
  }
  return parts.join('*');
}
