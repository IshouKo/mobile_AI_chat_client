/**
 * アバターAPI
 * AI Mobile App
 *
 * Avatar API
 */

import { api } from './client';
import {
  Avatar,
  VoiceModel,
  CreateAvatarRequest,
  VoiceTrainingRequest,
} from '../types/avatar';

// アバターAPIエンドポイント
const AVATAR_ENDPOINTS = {
  LIST: '/api/public/homepage-avatars',  // Public endpoint (no auth required)
  LIST_PRIVATE: '/api/avatars',          // For authenticated users
  CREATE: '/api/avatar-creation/create',
  DETAIL: (id: number) => `/api/avatars/${id}`,
  VOICE_MODELS: '/api/voice-models',
  VOICE_TRAINING: '/api/voice-training/start',
  VOICE_TRAINING_STATUS: (id: number) => `/api/voice-training/status/${id}`,
};

/**
 * アバター一覧取得
 */
export const getAvatars = async (): Promise<Avatar[]> => {
  try {
    const response = await api.get<Avatar[]>(AVATAR_ENDPOINTS.LIST);
    return response;
  } catch (error) {
    console.error('[AvatarAPI] Get avatars failed:', error);
    return [];
  }
};

/**
 * アバター詳細取得
 */
export const getAvatarDetail = async (id: number): Promise<Avatar | null> => {
  try {
    const response = await api.get<Avatar>(AVATAR_ENDPOINTS.DETAIL(id));
    return response;
  } catch (error) {
    console.error('[AvatarAPI] Get avatar detail failed:', error);
    return null;
  }
};

/**
 * アバター作成（写真アップロード）
 */
export const createAvatar = async (data: CreateAvatarRequest): Promise<{
  success: boolean;
  avatarId?: number;
  message?: string;
}> => {
  try {
    const formData = new FormData();
    formData.append('name', data.name);
    if (data.description) {
      formData.append('description', data.description);
    }
    formData.append('photo', {
      uri: data.photo.uri,
      type: data.photo.type,
      name: data.photo.name,
    } as any);

    const response = await api.upload<{
      success: boolean;
      avatarId?: number;
      message?: string;
    }>(AVATAR_ENDPOINTS.CREATE, formData);

    return response;
  } catch (error: any) {
    console.error('[AvatarAPI] Create avatar failed:', error);
    return {
      success: false,
      message: error.response?.data?.error || 'アバター作成に失敗しました',
    };
  }
};

/**
 * 音声モデル一覧取得
 */
export const getVoiceModels = async (): Promise<VoiceModel[]> => {
  try {
    const response = await api.get<VoiceModel[]>(AVATAR_ENDPOINTS.VOICE_MODELS);
    return response;
  } catch (error) {
    console.error('[AvatarAPI] Get voice models failed:', error);
    return [];
  }
};

/**
 * 音声学習開始
 */
export const startVoiceTraining = async (data: VoiceTrainingRequest): Promise<{
  success: boolean;
  trainingId?: number;
  message?: string;
}> => {
  try {
    const formData = new FormData();
    formData.append('avatarId', data.avatarId.toString());

    data.audioFiles.forEach((file, index) => {
      formData.append(`audio_${index}`, {
        uri: file.uri,
        type: file.type,
        name: file.name,
      } as any);
    });

    const response = await api.upload<{
      success: boolean;
      trainingId?: number;
      message?: string;
    }>(AVATAR_ENDPOINTS.VOICE_TRAINING, formData);

    return response;
  } catch (error: any) {
    console.error('[AvatarAPI] Start voice training failed:', error);
    return {
      success: false,
      message: error.response?.data?.error || '音声学習の開始に失敗しました',
    };
  }
};

/**
 * 音声学習ステータス取得
 */
export const getVoiceTrainingStatus = async (trainingId: number): Promise<{
  status: string;
  progress?: number;
  message?: string;
}> => {
  try {
    const response = await api.get<{
      status: string;
      progress?: number;
      message?: string;
    }>(AVATAR_ENDPOINTS.VOICE_TRAINING_STATUS(trainingId));
    return response;
  } catch (error) {
    console.error('[AvatarAPI] Get voice training status failed:', error);
    return { status: 'unknown' };
  }
};

export default {
  getAvatars,
  getAvatarDetail,
  createAvatar,
  getVoiceModels,
  startVoiceTraining,
  getVoiceTrainingStatus,
};
