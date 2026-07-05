/**
 * Sentence Splitter
 *
 * Splits Japanese text into segments that fit within the encoder's 92-romaji-char limit.
 * Primary split at 。!？, secondary split at 、 if still too long.
 */

const MAX_ROMAJI_LEN = 92;
const PRIMARY_SPLIT = /([。！？!?])/;
const SECONDARY_SPLIT = /([、，,])/;

/**
 * Split text into segments suitable for the TTS encoder.
 * Each segment should produce romaji shorter than MAX_ROMAJI_LEN.
 *
 * Since we don't know exact romaji length without conversion, we estimate:
 * average ~2.5 romaji chars per Japanese character + separators.
 * Conservative max: ~30 Japanese characters per segment.
 */
export function splitSentences(text: string): string[] {
  if (!text) return [];

  // First split at primary punctuation
  const primaryParts = text.split(PRIMARY_SPLIT);
  const segments: string[] = [];

  // Recombine: "text" + "。" pairs
  let current = '';
  for (let i = 0; i < primaryParts.length; i++) {
    const part = primaryParts[i];
    if (PRIMARY_SPLIT.test(part)) {
      current += part;
      if (current.trim()) segments.push(current.trim());
      current = '';
    } else {
      current += part;
    }
  }
  if (current.trim()) segments.push(current.trim());

  // Secondary split: if any segment is too long, split at 、
  const result: string[] = [];
  for (const seg of segments) {
    if (estimateRomajiLen(seg) <= MAX_ROMAJI_LEN) {
      result.push(seg);
    } else {
      // Try splitting at secondary punctuation
      const subParts = seg.split(SECONDARY_SPLIT);
      let accum = '';
      for (let i = 0; i < subParts.length; i++) {
        const part = subParts[i];
        if (SECONDARY_SPLIT.test(part)) {
          accum += part;
          if (estimateRomajiLen(accum) > MAX_ROMAJI_LEN) {
            // This accumulated part is already too long, push what we have
            if (accum.trim()) result.push(accum.trim());
            accum = '';
          }
        } else {
          if (accum && estimateRomajiLen(accum + part) > MAX_ROMAJI_LEN) {
            if (accum.trim()) result.push(accum.trim());
            accum = part;
          } else {
            accum += part;
          }
        }
      }
      if (accum.trim()) result.push(accum.trim());
    }
  }

  return result.filter(s => s.length > 0);
}

/**
 * Rough estimate of romaji length for a Japanese text segment.
 * Average: ~2.5 romaji chars per kana/kanji + ~1 for * separators + 1 for trailing period.
 */
function estimateRomajiLen(text: string): number {
  // Count characters (excluding punctuation which maps to 1 char each)
  let count = 0;
  for (const ch of text) {
    if ('。、！？!?,，.'.includes(ch)) {
      count += 1; // Punctuation → 1 romaji char
    } else {
      count += 2.5; // Kana/kanji → ~2.5 romaji chars average
    }
  }
  // Add ~1 char per estimated word for * separators (rough: 1 word per 2 chars)
  count += Math.floor(text.length / 2);
  return Math.ceil(count);
}
