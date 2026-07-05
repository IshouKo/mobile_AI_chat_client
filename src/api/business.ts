/**
 * Business API
 * AI Mobile App
 *
 * Fetches business settings, avatar info, AI prompts for WebView → native chat handoff
 */

import { api } from './client';
import { ENV } from '../config/env';

export interface VoiceSettings {
  businessId: string;
  voiceSpeed: number;
  openaiTemperature: number;
}

export interface AvatarMetadata {
  id: number;
  name: string;
  info_path?: string;
  version?: string;
  status?: string;
  voice_type?: 'male' | 'female';
  metadata?: {
    name?: string;
    face?: {
      model_type?: string;
      model_path_onnx?: string;
    };
    voice?: {
      model_path?: string;
    };
    features?: {
      enable_lipsync?: boolean;
    };
  };
}

export interface AISettings {
  setting_id: string;
  name: string;
  gender: string;
  birthday: string;
  birthplace: string;
  personality: string;
  values: string;
  memories: string;
  utterance: string;
  engine_name?: string;
  language?: string;
}

export interface BusinessHearing {
  hearing_id: string;
  industry: string;
  memo: string;
  scenario: string;
  hearingQuestions: string;
  questions: string;
  initial_greeting?: string;
}

export interface PreGeneratedGreeting {
  id: number;
  business_id: string;
  greeting_text: string;
  audio_path?: string;
  is_active: boolean;
}

/**
 * Get pre-generated greeting for a business (primary greeting source)
 */
export const getPreGeneratedGreeting = async (
  businessId: string,
): Promise<PreGeneratedGreeting | null> => {
  try {
    const response = await api.get<PreGeneratedGreeting>(
      `/api/v2/greetings/current?businessId=${businessId}`,
    );
    if (response && response.greeting_text) {
      console.log('[BusinessAPI] Pre-generated greeting found:', response.greeting_text.substring(0, 50));
      return response;
    }
    return null;
  } catch (error: any) {
    console.log('[BusinessAPI] No pre-generated greeting (404 or error)');
    return null;
  }
};

/**
 * Get voice settings (speed, temperature) for a business
 */
export const getVoiceSettings = async (
  businessId: string,
): Promise<VoiceSettings> => {
  try {
    const response = await api.get<{ success: boolean; data: VoiceSettings }>(
      `/api/businesses/${businessId}/voice-settings`,
    );
    return response.data;
  } catch (error: any) {
    console.error('[BusinessAPI] Get voice settings failed:', error.message);
    return { businessId, voiceSpeed: 1.0, openaiTemperature: 0.7 };
  }
};

/**
 * Get avatar metadata by name (e.g., "KenjiSE", "yui")
 */
export const getAvatarByName = async (
  avatarName: string,
): Promise<AvatarMetadata | null> => {
  try {
    const response = await api.get<AvatarMetadata>(
      `/api/avatars/name/${avatarName}`,
    );
    return response;
  } catch (error: any) {
    console.error('[BusinessAPI] Get avatar by name failed:', error.message);
    return null;
  }
};

/**
 * Fetch the AI settings prompt template
 */
const fetchPromptTemplate = async (path: string): Promise<string> => {
  try {
    const response = await api.get<string>(path);
    return typeof response === 'string' ? response : '';
  } catch (error: any) {
    console.error('[BusinessAPI] Fetch template failed:', error.message);
    return '';
  }
};

/**
 * Get AI settings for a business and build the system prompt
 */
export const getAISettingsPrompt = async (
  businessId: string,
): Promise<{ prompt: string; characterName: string; gender: string }> => {
  try {
    // Step 1: List AI settings for this business
    const settings = await api.get<AISettings[]>(
      `/list-ai-settings/?businessId=${businessId}`,
    );
    if (!settings || !Array.isArray(settings) || settings.length === 0) {
      console.log('[BusinessAPI] No AI settings found for business:', businessId);
      return { prompt: '', characterName: '', gender: 'female' };
    }
    console.log('[BusinessAPI] AI settings found:', settings.length, 'entries, first:', settings[0].name);

    const settingId = settings[0].setting_id;

    // Step 2: Fetch template and full settings in parallel
    const [template, fullSettings] = await Promise.all([
      fetchPromptTemplate('/assets/ai-settings/prompt_template_multi.txt'),
      api.get<AISettings>(
        `/get-ai-settings/${settingId}?businessId=${businessId}`,
      ),
    ]);

    if (!template || !fullSettings) {
      return {
        prompt: '',
        characterName: settings[0].name || '',
        gender: settings[0].gender || 'female',
      };
    }

    // Step 3: Replace placeholders in template
    const now = new Date().toLocaleString('ja-JP', {
      timeZone: 'Asia/Tokyo',
    });
    let prompt = template
      .replace(/\{性別\}/g, fullSettings.gender || '')
      .replace(/\{名前\}/g, fullSettings.name || '')
      .replace(/\{生年月日\}/g, fullSettings.birthday || '')
      .replace(/\{出身地\}/g, fullSettings.birthplace || '')
      .replace(/\{性格\}/g, fullSettings.personality || '')
      .replace(/\{価値観\}/g, fullSettings.values || '')
      .replace(/\{思い出\}/g, fullSettings.memories || '')
      .replace(/\{口調\}/g, fullSettings.utterance || '')
      .replace(/\{now\}/g, now);

    return {
      prompt,
      characterName: fullSettings.name || '',
      gender: fullSettings.gender || 'female',
    };
  } catch (error: any) {
    console.error('[BusinessAPI] Get AI settings prompt failed:', error.message);
    return { prompt: '', characterName: '', gender: 'female' };
  }
};

/**
 * Get business hearing prompt and initial greeting
 */
export const getBusinessHearingPrompt = async (
  businessId: string,
): Promise<{ prompt: string; greeting: string }> => {
  try {
    // Step 1: List hearings for this business
    // Note: server returns 404 when no hearings exist, so we catch that
    let hearings: BusinessHearing[];
    try {
      hearings = await api.get<BusinessHearing[]>(
        `/list-business-hearings/?businessId=${businessId}`,
      );
    } catch (e: any) {
      // Server returns 404 when no hearings exist — treat as empty
      console.log('[BusinessAPI] No business hearings found (404 or error)');
      return { prompt: '', greeting: '' };
    }
    if (!hearings || !Array.isArray(hearings) || hearings.length === 0) {
      return { prompt: '', greeting: '' };
    }

    const hearingId = hearings[0].hearing_id;

    // Step 2: Fetch template and full hearing data in parallel
    const [template, fullHearing] = await Promise.all([
      fetchPromptTemplate(
        '/assets/business-hearing/prompt_template_multi.txt',
      ),
      api.get<BusinessHearing>(
        `/get-business-hearing/${hearingId}?businessId=${businessId}`,
      ),
    ]);

    if (!template || !fullHearing) {
      return {
        prompt: '',
        greeting: hearings[0].initial_greeting || '',
      };
    }

    // Step 3: Replace placeholders
    const now = new Date().toLocaleString('ja-JP', {
      timeZone: 'Asia/Tokyo',
    });
    let prompt = template
      .replace(/\{業種\}/g, fullHearing.industry || '')
      .replace(/\{メモ\}/g, fullHearing.memo || '')
      .replace(/\{シナリオ\}/g, fullHearing.scenario || '')
      .replace(/\{ヒアリング項目\}/g, fullHearing.hearingQuestions || '')
      .replace(/\{FAQ\}/g, fullHearing.questions || '')
      .replace(/\{now\}/g, now);

    return {
      prompt,
      greeting: fullHearing.initial_greeting || '',
    };
  } catch (error: any) {
    console.error(
      '[BusinessAPI] Get business hearing prompt failed:',
      error.message,
    );
    return { prompt: '', greeting: '' };
  }
};

/**
 * Fetch all business chat settings in one call
 * Returns everything needed to open a native chatroom
 */
export const fetchBusinessChatSettings = async (
  businessId: string,
  avatarIdParam: string,
) => {
  console.log(
    '[BusinessAPI] Fetching chat settings for business:',
    businessId,
    'avatar:',
    avatarIdParam,
  );

  // Fetch all settings in parallel
  const [voiceSettings, aiPrompt, hearingPrompt, preGenGreeting] =
    await Promise.all([
      getVoiceSettings(businessId),
      getAISettingsPrompt(businessId),
      getBusinessHearingPrompt(businessId),
      getPreGeneratedGreeting(businessId),
    ]);

  console.log('[BusinessAPI] Results:', {
    voiceSpeed: voiceSettings.voiceSpeed,
    temperature: voiceSettings.openaiTemperature,
    hasAIPrompt: !!aiPrompt.prompt,
    aiPromptLength: aiPrompt.prompt.length,
    hasHearingPrompt: !!hearingPrompt.prompt,
    hearingPromptLength: hearingPrompt.prompt.length,
    hearingGreeting: hearingPrompt.greeting?.substring(0, 50),
    hasPreGenGreeting: !!preGenGreeting?.greeting_text,
    preGenGreeting: preGenGreeting?.greeting_text?.substring(0, 50),
  });

  // Avatar name comes from the URL parameter
  const avatarName = avatarIdParam;

  // Fetch avatar metadata by name
  const avatar = await getAvatarByName(avatarName);

  console.log('[BusinessAPI] Avatar metadata:', {
    avatarName,
    avatarId: avatar?.id,
    infoPath: avatar?.info_path,
    voiceType: avatar?.voice_type,
    hasMetadata: !!avatar?.metadata,
    faceModelPath: avatar?.metadata?.face?.model_path_onnx,
    enableLipsync: avatar?.metadata?.features?.enable_lipsync,
  });

  // Determine gender
  const gender: 'male' | 'female' =
    avatar?.voice_type ||
    (aiPrompt.gender === 'male' ? 'male' : 'female');

  // Build combined system prompt
  const systemPrompt = [aiPrompt.prompt, hearingPrompt.prompt]
    .filter(Boolean)
    .join('\n\n');

  // Build greeting — priority: pre-generated > business hearing > default
  const greeting =
    preGenGreeting?.greeting_text ||
    hearingPrompt.greeting ||
    'こんにちは。何かお手伝い出来ることはありますか。';

  // Resolve avatar asset path from metadata
  // The ONNX model path tells us where the avatar assets are:
  //   e.g. /assets/common/avatars/シナリオ3/face/facegen_v2_ultra_mini.onnx
  //   → base path = /assets/common/avatars/シナリオ3
  let avatarAssetPath = '';
  if (avatar?.metadata?.face?.model_path_onnx) {
    // Extract base path: everything before /face/
    const onnxPath = avatar.metadata.face.model_path_onnx;
    const faceIdx = onnxPath.indexOf('/face/');
    if (faceIdx !== -1) {
      avatarAssetPath = onnxPath.substring(0, faceIdx);
    }
  } else if (avatar?.info_path) {
    // Fallback: use info_path directory
    // e.g. /assets/common/avatars/シナリオ3/info.json → /assets/common/avatars/シナリオ3
    const lastSlash = avatar.info_path.lastIndexOf('/');
    if (lastSlash !== -1) {
      avatarAssetPath = avatar.info_path.substring(0, lastSlash);
    }
  }

  // Build avatar image URL from resolved asset path
  const avatarImageUrl = avatarAssetPath
    ? `${ENV.API_BASE_URL}${avatarAssetPath}/face/full_body_img_10fps/0.jpg`
    : `${ENV.API_BASE_URL}/assets/common/avatars/female-default/face/full_body_img_10fps/0.jpg`;

  console.log('[BusinessAPI] Resolved avatar asset path:', avatarAssetPath || '(default)');
  console.log('[BusinessAPI] Avatar image URL:', avatarImageUrl);

  return {
    businessId,
    avatarName: aiPrompt.characterName || avatarName,
    avatarRawName: avatarName, // Raw avatar name for asset paths
    avatarGender: gender,
    avatarImageUrl,
    temperature: voiceSettings.openaiTemperature,
    voiceSpeed: voiceSettings.voiceSpeed,
    systemPrompt,
    greeting,
    enableLipsync: avatar?.metadata?.features?.enable_lipsync ?? true,
  };
};

export default {
  getVoiceSettings,
  getAvatarByName,
  getPreGeneratedGreeting,
  getAISettingsPrompt,
  getBusinessHearingPrompt,
  fetchBusinessChatSettings,
};
