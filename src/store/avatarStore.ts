/**
 * アバターストア（Zustand）
 * AI Mobile App
 */

import { create } from 'zustand';
import { Avatar, VoiceModel } from '../types/avatar';
import avatarApi from '../api/avatar';
import { ENV } from '../config/env';

// Default avatars with lip-sync landmarks (always shown at top)
const DEFAULT_AVATARS: Avatar[] = [
  {
    id: -1,
    name: 'デフォルト（女性）',
    description: 'リップシンク対応の女性アバター',
    avatar_image_url: `${ENV.API_BASE_URL}/assets/common/avatars/female-default/face/full_body_img_10fps/0.jpg`,
    gender: 'female',
    status: 'completed',
    created_at: '',
    updated_at: '',
  },
  {
    id: -2,
    name: 'デフォルト（男性）',
    description: 'リップシンク対応の男性アバター',
    avatar_image_url: `${ENV.API_BASE_URL}/assets/common/avatars/male-default/face/full_body_img_10fps/0.jpg`,
    gender: 'male',
    status: 'completed',
    created_at: '',
    updated_at: '',
  },
];

interface AvatarStore {
  // State
  avatars: Avatar[];
  selectedAvatar: Avatar | null;
  voiceModels: VoiceModel[];
  isLoading: boolean;
  error: string | null;

  // Actions
  fetchAvatars: () => Promise<void>;
  selectAvatar: (avatar: Avatar | null) => void;
  fetchVoiceModels: () => Promise<void>;
  clearError: () => void;
}

export const useAvatarStore = create<AvatarStore>((set, get) => ({
  // Initial State
  avatars: DEFAULT_AVATARS,
  selectedAvatar: null,
  voiceModels: [],
  isLoading: false,
  error: null,

  // アバター一覧取得
  fetchAvatars: async () => {
    set({ isLoading: true, error: null });

    try {
      const serverAvatars = await avatarApi.getAvatars();
      // Prepend default avatars, filtering out any server duplicates with same negative IDs
      const combined = [...DEFAULT_AVATARS, ...serverAvatars];
      set({
        avatars: combined,
        isLoading: false,
        error: null,
      });
    } catch (error: any) {
      set({
        avatars: DEFAULT_AVATARS,
        isLoading: false,
        error: error.message || 'アバターの取得に失敗しました',
      });
    }
  },

  // アバター選択
  selectAvatar: (avatar: Avatar | null) => {
    set({ selectedAvatar: avatar });
  },

  // 音声モデル一覧取得
  fetchVoiceModels: async () => {
    set({ isLoading: true, error: null });

    try {
      const voiceModels = await avatarApi.getVoiceModels();
      set({
        voiceModels,
        isLoading: false,
        error: null,
      });
    } catch (error: any) {
      set({
        isLoading: false,
        error: error.message || '音声モデルの取得に失敗しました',
      });
    }
  },

  // エラークリア
  clearError: () => {
    set({ error: null });
  },
}));

export default useAvatarStore;
