import { NativeModules } from 'react-native';

interface OnnxTTSInterface {
  initialize(voice: string): Promise<boolean>;
  synthesizeWavBase64(text: string): Promise<string>;
  switchVoice(voice: string): Promise<boolean>;
  destroy(): Promise<boolean>;
}

const { OnnxTTS } = NativeModules;

export default (OnnxTTS ?? null) as OnnxTTSInterface | null;
