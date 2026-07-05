/**
 * アバター関連の型定義
 * AI Mobile App
 */

// アバター情報
export interface Avatar {
  id: number;
  name: string;
  description?: string;
  avatar_image_url: string;
  avatar_video_url?: string;  // Video URL for animated avatar
  gender?: 'male' | 'female';  // Gender for TTS voice adjustment
  status: AvatarStatus;
  voice_model_id?: number;
  voice_model?: VoiceModel;
  created_at: string;
  updated_at: string;
}

// アバターステータス
export type AvatarStatus =
  | 'pending'      // 学習待ち
  | 'processing'   // 学習中
  | 'completed'    // 完了
  | 'failed';      // 失敗

// 音声モデル
export interface VoiceModel {
  id: number;
  name: string;
  status: VoiceModelStatus;
  metadata_info?: VoiceModelMetadata;
  created_at: string;
}

// 音声モデルステータス
export type VoiceModelStatus =
  | 'pending'
  | 'processing'
  | 'completed'
  | 'failed';

// 音声モデルメタデータ
export interface VoiceModelMetadata {
  model_path?: string;
  speaker_id?: number;
  language?: string;
}

// アバター作成リクエスト
export interface CreateAvatarRequest {
  name: string;
  description?: string;
  photo: {
    uri: string;
    type: string;
    name: string;
  };
}

// 音声学習リクエスト
export interface VoiceTrainingRequest {
  avatarId: number;
  audioFiles: {
    uri: string;
    type: string;
    name: string;
  }[];
}

// 対話メッセージ
export interface ChatMessage {
  id: string;
  role: 'user' | 'assistant';
  content: string;
  timestamp: Date;
  audioUrl?: string;
  lipSyncData?: LipSyncData;
}

// リップシンクデータ
export interface LipSyncData {
  frames: LipSyncFrame[];
  duration: number;
}

// リップシンクフレーム
export interface LipSyncFrame {
  time: number;
  viseme: string;
  weight: number;
}
