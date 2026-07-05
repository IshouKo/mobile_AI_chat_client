/**
 * TTS Service
 * Calls server API to generate speech audio for lip sync
 * Uses apiClient (Axios) for proper session cookie handling in React Native
 */

import { api } from '../api/client';
import { Platform } from 'react-native';

interface TTSOptions {
  voice?: 'alloy' | 'echo' | 'fable' | 'onyx' | 'nova' | 'shimmer';
  model?: 'tts-1' | 'tts-1-hd';
  format?: 'mp3' | 'wav' | 'pcm';
}

// TTS生成は時間がかかるため、デフォルトのAPIタイムアウト(10s)では不足
const TTS_TIMEOUT_MS = 60000;

interface TTSResponse {
  success: boolean;
  base64Audio: string;
  audioUrl?: string;
  size: number;
  format: string;
  duration_ms: number;
}

/**
 * Generate speech audio from text using server TTS API
 * @param text The text to convert to speech
 * @param options TTS options (voice, model, format)
 * @returns Base64 encoded audio data
 */
export async function generateSpeech(
  text: string,
  options: TTSOptions = {}
): Promise<TTSResponse> {
  const {
    voice = 'nova', // Good female voice
    model = 'tts-1',
    format = 'wav', // WAV format for lip sync processing
  } = options;

  console.log(`[TTSService] Generating speech (${Platform.OS}, ${format}):`, text.substring(0, 50));

  try {
    const data = await api.post<TTSResponse>('/api/audio/generate', {
      text,
      voice,
      model,
      format,
      saveFile: false, // Don't save on server, just return base64
    }, { timeout: TTS_TIMEOUT_MS });

    if (!data.success || !data.base64Audio) {
      throw new Error('Invalid response from TTS API');
    }

    console.log('[TTSService] Audio generated:', {
      size: data.size,
      format: data.format,
      duration_ms: data.duration_ms,
    });

    return data;
  } catch (error: any) {
    console.error('[TTSService] Error:', error.message);
    throw error;
  }
}

/**
 * Get the appropriate voice for avatar gender
 */
export function getVoiceForGender(gender: 'male' | 'female'): TTSOptions['voice'] {
  // OpenAI voices:
  // Female-sounding: nova, shimmer, alloy
  // Male-sounding: echo, onyx, fable
  return gender === 'male' ? 'onyx' : 'nova';
}
