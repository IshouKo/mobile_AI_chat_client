/**
 * 対話画面
 * AI Mobile App
 *
 * HTTP Streaming によるリアルタイムチャット
 */

import React, { useState, useRef, useEffect, useCallback } from 'react';
import {
  View,
  Text,
  StyleSheet,
  TouchableOpacity,
  TextInput,
  FlatList,
  KeyboardAvoidingView,
  Platform,
  ActivityIndicator,
  StatusBar,
} from 'react-native';
import { useSafeAreaInsets } from 'react-native-safe-area-context';
import { CameraView, useCameraPermissions } from 'expo-camera';
import * as Speech from 'expo-speech';
import { Audio } from 'expo-av';
import { cacheDirectory, writeAsStringAsync, deleteAsync, EncodingType } from 'expo-file-system/legacy';
import { useAvatarStore } from '../store/avatarStore';
import { ENV } from '../config/env';
import useGoogleSTT from '../hooks/useGoogleSTT';
import useChatStream from '../hooks/useChatStream';
import useModelLoader from '../hooks/useModelLoader';
import useLipSync from '../hooks/useLipSync';
import { useOnnxTTS } from '../hooks/useOnnxTTS';
import { useServerTTS } from '../hooks/useServerTTS';
import NativeAvatar from '../components/NativeAvatar';
import WebViewLipSync, { type WebViewLipSyncRef } from '../components/WebViewLipSync';

interface Props {
  route: any;
  navigation: any;
}

interface ChatMessage {
  id: string;
  text: string;
  sender: 'user' | 'ai';
  timestamp: Date;
}

// Default system prompt (used when no business prompt is provided)
const DEFAULT_SYSTEM_PROMPT = `あなたは親切で丁寧なAIアシスタントです。
ユーザーの質問に対して、簡潔で分かりやすい回答を心がけてください。
日本語で応答してください。`;

const ChatScreen: React.FC<Props> = ({ route, navigation }) => {
  const insets = useSafeAreaInsets();
  const { avatarId, avatarName, avatarImageUrl, avatarGender, businessId, temperature, voiceSpeed, systemPrompt, greeting } = route.params;
  const { selectedAvatar } = useAvatarStore();

  // Use business system prompt if provided, otherwise default
  const SYSTEM_PROMPT = systemPrompt || DEFAULT_SYSTEM_PROMPT;

  // Use route params or selectedAvatar from store
  // When coming from a business chatroom (businessId is set), always use route params
  const baseAvatar = (!businessId && selectedAvatar) ? selectedAvatar : {
    id: avatarId,
    name: avatarName || 'AI アバター',
    avatar_image_url: avatarImageUrl || 'https://via.placeholder.com/200',
  };

  // Ensure gender has a default value
  const avatar = {
    ...baseAvatar,
    gender: ((!businessId && selectedAvatar?.gender) || avatarGender || 'female') as 'male' | 'female',
  };

  // Derive avatar asset path for lip sync
  // Image: https://server.com/assets/path/to/avatar/face/first_frame.png -> /assets/path/to/avatar
  const getAvatarAssetPath = (imageUrl: string): string | null => {
    if (!imageUrl) return null;
    let url = imageUrl;
    // Convert GCS URL to server URL path
    if (url.includes('storage.googleapis.com/backend-development')) {
      url = url.replace('https://storage.googleapis.com/backend-development', '/assets/backend-development');
    }
    // Remove the server origin if present
    if (url.includes(ENV.API_BASE_URL)) {
      url = url.replace(ENV.API_BASE_URL, '');
    }
    // Extract path before /face/
    const faceIndex = url.indexOf('/face/');
    if (faceIndex !== -1) {
      return url.substring(0, faceIndex);
    }
    return null;
  };

  const avatarAssetPath = getAvatarAssetPath(avatar.avatar_image_url);

  // Build greeting with self-introduction if character name is available
  // Build greeting with self-introduction for default greetings only
  const DEFAULT_GREETING = 'こんにちは。何かお手伝い出来ることはありますか。';
  const greetingWithIntro = React.useMemo(() => {
    if (!greeting) return null;
    // If it's a custom greeting (pre-generated or from hearing), use as-is
    if (greeting !== DEFAULT_GREETING) return greeting;
    // For the default greeting, add self-introduction with character name
    const name = avatarName;
    if (name) {
      return `こんにちは、${name}です。何かお手伝い出来ることはありますか。`;
    }
    return greeting;
  }, [greeting, avatarName]);

  // Local state - all useState hooks must be together before useRef
  // Start with empty messages — greeting will be added when TTS is ready
  const [messages, setMessages] = useState<ChatMessage[]>([]);
  const [inputText, setInputText] = useState('');
  const [currentStreamText, setCurrentStreamText] = useState('');
  const [isMicOn, setIsMicOn] = useState(false);
  const [isCameraOn, setIsCameraOn] = useState(true);
  const [isMuted, setIsMuted] = useState(false);
  const [audioResumed, setAudioResumed] = useState(false); // Track if WebView AudioContext has been resumed
  const [conversationMode, setConversationMode] = useState(false);
  const [autoSendText, setAutoSendText] = useState<string | null>(null);
  const [isExiting, setIsExiting] = useState(false); // Track when exiting to disable video/camera
  const [isLipSyncSpeaking, setIsLipSyncSpeaking] = useState(false); // Whether lip sync is playing
  const [showModelReadyNotification, setShowModelReadyNotification] = useState(false); // Model ready notification
  const [isWebViewTTSReady, setIsWebViewTTSReady] = useState(false); // WebView VITS TTS ready

  // Camera permission
  const [cameraPermission, requestCameraPermission] = useCameraPermissions();

  // Refs
  const flatListRef = useRef<FlatList>(null);
  const conversationModeRef = useRef(false);
  const pendingSendRef = useRef<string | null>(null);
  const silenceTimerRef = useRef<NodeJS.Timeout | null>(null);
  const accumulatedTextRef = useRef<string>('');
  const isTTSPlayingRef = useRef(false);
  const sttRestartPendingRef = useRef(false); // Prevent multiple concurrent STT restarts
  const lastProcessedTranscriptRef = useRef(''); // Dedup: last processed transcript
  const lastProcessedTimeRef = useRef(0); // Dedup: timestamp of last processed transcript
  const isMountedRef = useRef(true); // Track if component is mounted
  const playTTSRef = useRef<(text: string) => void>(() => {}); // Updated once playTTS is defined
  const greetingPlayedRef = useRef(false); // Track if greeting has been spoken

  // Sentence queue for streaming TTS — process sentences as they arrive from LLM
  const sentenceQueueRef = useRef<string[]>([]);
  const sentenceTimestampRef = useRef(new Map<string, number>());
  const isPlayingSentenceRef = useRef(false); // True while a sentence is being synthesized+played
  const sentenceStreamDoneRef = useRef(false); // True when LLM streaming is complete

  // TTS prefetch — synthesize next sentence while current audio plays
  const isPrefetchingRef = useRef(false);
  const prefetchedAudioRef = useRef<{
    wavBase64: string;
    melBase64?: string;
    melTimeSteps?: number;
    melChannels?: number;
  } | null>(null);

  // Ref for startListening (populated after useGoogleSTT below)
  const startListeningRef = useRef<() => Promise<void>>(() => Promise.resolve());
  // WebView lip sync ref (VITS TTS + face generation)
  const lipSyncRef = useRef<WebViewLipSyncRef>(null);

  // Native ML model loader + lip sync hooks
  const modelLoader = useModelLoader({
    gender: avatar.gender,
    avatarAssetPath: avatarAssetPath,
  });

  const lipSync = useLipSync({
    gender: avatar.gender,
    models: modelLoader,
    onSpeakStart: () => {
      console.log('[ChatScreen] Native lip sync speaking started');
      setIsLipSyncSpeaking(true);
    },
    onPlaybackStart: () => {
      // Prefetch via WebView TTS disabled — native ONNX TTS handles synthesis now
    },
    onSpeakEnd: () => {
      console.log('[ChatScreen] Native lip sync speaking ended');
      setIsLipSyncSpeaking(false);
      isTTSPlayingRef.current = false;
      isPlayingSentenceRef.current = false;

      // Check if there are more sentences in the queue
      if (sentenceQueueRef.current.length > 0) {
        console.log(`[ChatScreen] ${sentenceQueueRef.current.length} sentences remaining in queue`);
        processNextSentenceRef.current();
      } else {
        // All sentences done — restart listening in conversation mode
        // Delay 1s to avoid picking up residual AI audio from speaker (echo prevention)
        if (isMountedRef.current && conversationModeRef.current) {
          console.log('[ChatScreen] Restarting listening after lip sync (conversation mode)');
          setTimeout(() => {
            if (isMountedRef.current && conversationModeRef.current && !isTTSPlayingRef.current) {
              startListeningRef.current();
            }
          }, 1000);
        }
      }
    },
    onError: (error) => {
      console.error('[ChatScreen] Lip sync error:', error.message);
      setIsLipSyncSpeaking(false);
      isTTSPlayingRef.current = false;
      isPlayingSentenceRef.current = false;
      // Try next sentence even if this one failed
      processNextSentenceRef.current();
    },
  });

  // Native ONNX TTS (on-device C++ engine, replaces TFLite pipeline)
  const nativeTTS = useOnnxTTS({ gender: avatar.gender });

  // Server TTS (API-based, same voice as web version — fallback when native ONNX unavailable)
  const serverTTS = useServerTTS({
    gender: avatar.gender,
    onSpeakEnd: () => {
      // Server TTS speak (MP3リトライ時) の再生完了時にChatScreenのstateをクリーンアップ
      console.log('[ChatScreen] Server TTS speak finished');
      isTTSPlayingRef.current = false;
      if (isMountedRef.current) setIsLipSyncSpeaking(false);
      isPlayingSentenceRef.current = false;
      if (sentenceQueueRef.current.length > 0) {
        processNextSentenceRef.current();
      } else if (isMountedRef.current && conversationModeRef.current) {
        setTimeout(() => {
          if (isMountedRef.current && conversationModeRef.current && !isTTSPlayingRef.current) {
            startListeningRef.current();
          }
        }, 1000);
      }
    },
  });

  // Show notification when models become ready
  useEffect(() => {
    if (modelLoader.isReady) {
      console.log('[ChatScreen] ML models ready for lip sync');
      setShowModelReadyNotification(true);
      setTimeout(() => setShowModelReadyNotification(false), 3000);
    }
  }, [modelLoader.isReady]);

  // Chat streaming hook — declared early so isStreaming is available to all effects
  // Uses sentence-level chunking: each sentence is queued for TTS as soon as detected
  const { isStreaming, sendMessage: streamChat, abort: abortStream } = useChatStream({
    onChunk: (chunk) => {
      if (isMountedRef.current) {
        setCurrentStreamText(prev => prev + chunk);
      }
    },
    onSentence: (sentence) => {
      if (!isMountedRef.current) return;
      const tsSentence = Date.now();
      console.log(`[TIMING] Sentence detected at T=0: "${sentence.substring(0, 40)}"`);
      sentenceQueueRef.current.push(sentence);
      (sentenceTimestampRef as any).current.set(sentence, tsSentence);
      // Start processing immediately if nothing is playing
      processNextSentenceRef.current();
    },
    onComplete: (fullText) => {
      if (!isMountedRef.current) return;
      setCurrentStreamText('');
      if (fullText) {
        const aiMessage: ChatMessage = {
          id: (Date.now() + 1).toString(),
          text: fullText,
          sender: 'ai',
          timestamp: new Date(),
        };
        setMessages(prev => [...prev, aiMessage]);
        // Mark stream as done — processNextSentence will handle the rest
        sentenceStreamDoneRef.current = true;
        // Kick the queue in case all sentences were already queued
        processNextSentenceRef.current();
      }
    },
    onError: (error) => {
      if (!isMountedRef.current) return;
      console.error('[ChatScreen] Stream error:', error);
      setCurrentStreamText('');
      sentenceQueueRef.current = [];
      isPlayingSentenceRef.current = false;
      sentenceStreamDoneRef.current = false;
      isPrefetchingRef.current = false;
      prefetchedAudioRef.current = null;
      const errorMessage: ChatMessage = {
        id: (Date.now() + 1).toString(),
        text: 'エラーが発生しました。もう一度お試しください。',
        sender: 'ai',
        timestamp: new Date(),
      };
      setMessages(prev => [...prev, errorMessage]);
    },
  });

  // Configuration for silence delay (in milliseconds)
  const SILENCE_DELAY_MS = 2000; // Wait 2 seconds of silence before sending

  // Google STT hook
  const {
    isListening,
    isProcessing: sttProcessing,
    interimTranscript,
    finalTranscript,
    error: sttError,
    startListening,
    stopListening,
    resetTranscript,
  } = useGoogleSTT({ debug: true });

  // Keep startListeningRef in sync (used by lip sync onSpeakEnd callback)
  useEffect(() => { startListeningRef.current = startListening; }, [startListening]);

  // Sync isMicOn with isListening
  useEffect(() => {
    setIsMicOn(isListening);
  }, [isListening]);

  // Sync conversationModeRef
  useEffect(() => {
    conversationModeRef.current = conversationMode;
  }, [conversationMode]);

  // Handle STT final transcript - with silence delay before auto-send
  useEffect(() => {
    if (finalTranscript && !isStreaming) {
      console.log('[ChatScreen] STT final:', finalTranscript);

      // Dedup: skip if this is the same text we just processed (iOS continuous mode
      // sometimes fires multiple isFinal events for the same utterance)
      const now = Date.now();
      if (
        finalTranscript === lastProcessedTranscriptRef.current &&
        now - lastProcessedTimeRef.current < 3000
      ) {
        console.log('[ChatScreen] Skipping duplicate finalTranscript:', finalTranscript.substring(0, 30));
        resetTranscript();
        return;
      }
      lastProcessedTranscriptRef.current = finalTranscript;
      lastProcessedTimeRef.current = now;

      // Accumulate text (in case user is speaking in segments)
      const newAccumulated = accumulatedTextRef.current
        ? `${accumulatedTextRef.current} ${finalTranscript}`
        : finalTranscript;
      accumulatedTextRef.current = newAccumulated;
      setInputText(newAccumulated);

      // Clear any existing silence timer
      if (silenceTimerRef.current) {
        clearTimeout(silenceTimerRef.current);
        silenceTimerRef.current = null;
        console.log('[ChatScreen] Reset silence timer - user continued speaking');
      }

      if (conversationMode && isMountedRef.current) {
        // Restart STT so user can continue speaking
        // (on iOS continuous=false, STT stops after each final; on Android it may also stop)
        startListening();

        // Start silence timer - wait for user to finish speaking
        console.log('[ChatScreen] Starting silence timer:', SILENCE_DELAY_MS, 'ms');
        silenceTimerRef.current = setTimeout(() => {
          // Check if still mounted before updating state
          if (!isMountedRef.current) return;

          const textToSend = accumulatedTextRef.current;
          if (textToSend) {
            console.log('[ChatScreen] Silence timer expired - triggering auto-send:', textToSend.substring(0, 50));
            accumulatedTextRef.current = ''; // Reset accumulated text
            setInputText(''); // Clear input since we're sending
            // Stop listening before sending
            stopListening();
            // Trigger auto-send via state change
            setAutoSendText(textToSend);
          }
          silenceTimerRef.current = null;
        }, SILENCE_DELAY_MS);
      }

      resetTranscript();
    }
  }, [finalTranscript, isStreaming, conversationMode, resetTranscript, startListening, stopListening]);

  // Show interim transcript in input field
  useEffect(() => {
    if (interimTranscript && isListening) {
      // Show accumulated text + current interim
      const displayText = accumulatedTextRef.current
        ? `${accumulatedTextRef.current} ${interimTranscript}`
        : interimTranscript;
      setInputText(displayText);
    }
  }, [interimTranscript, isListening]);

  // Audio resume callback (no longer needs WebView AudioContext)
  const ensureAudioResumed = useCallback(() => {
    if (!audioResumed) {
      setAudioResumed(true);
    }
  }, [audioResumed]);

  // Toggle conversation mode
  const toggleMic = useCallback(async () => {
    if (conversationMode) {
      // Turn off conversation mode
      console.log('[ChatScreen] Stopping conversation mode');
      setConversationMode(false);
      Speech.stop();
      lipSync.stop();
      isTTSPlayingRef.current = false;
      await stopListening();
      // Cleanup accumulated text, timers, and auto-send state
      if (silenceTimerRef.current) {
        clearTimeout(silenceTimerRef.current);
        silenceTimerRef.current = null;
      }
      accumulatedTextRef.current = '';
      setAutoSendText(null);
    } else {
      // Turn on conversation mode
      console.log('[ChatScreen] Starting conversation mode');
      setConversationMode(true);
      accumulatedTextRef.current = ''; // Start fresh
      ensureAudioResumed(); // Resume WebView AudioContext on first user gesture
      await startListening();
    }
  }, [conversationMode, startListening, stopListening, ensureAudioResumed]);

  // Play TTS - Native TFLite primary, WebView VITS secondary, device speech fallback
  const playTTS = useCallback(async (text: string) => {
    if (isMuted || !text) return;

    const tsDetected = sentenceTimestampRef.current.get(text) || Date.now();
    console.log(`[TIMING] playTTS called +${Date.now() - tsDetected}ms: "${text.substring(0, 40)}"`);
    console.log('[ChatScreen] TTS:', text.substring(0, 50), '| Gender:', avatar.gender,
      '| Native ONNX:', nativeTTS.isReady, '| Native ML:', lipSync.isReady);

    // Stop listening during TTS to prevent echo (AI voice picked up by mic)
    isTTSPlayingRef.current = true;
    if (isListening) {
      await stopListening();
    }

    // Reset audio session to playback mode (STT may have set it to recording mode,
    // which causes iOS to duck playback volume)
    try {
      await Audio.setAudioModeAsync({
        playsInSilentModeIOS: true,
        allowsRecordingIOS: false,
        staysActiveInBackground: false,
        shouldDuckAndroid: true,
      });
    } catch (e) {
      console.warn('[ChatScreen] Audio mode reset failed:', e);
    }

    // Primary: Native TFLite TTS (fully on-device)
    if (nativeTTS.isReady) {
      // Secondary: Native TFLite TTS (on-device, no WebView needed)
      console.log(`[TIMING] Native TFLite TTS dispatched +${Date.now() - tsDetected}ms`);
      isTTSPlayingRef.current = true;
      setIsLipSyncSpeaking(true);
      try {
        const wavBase64 = await nativeTTS.synthesizeToWavBase64(text);
        if (!wavBase64 || !isMountedRef.current) {
          console.warn('[ChatScreen] Native TFLite TTS returned null');
          playDeviceSpeech(text);
          return;
        }
        console.log(`[TIMING] Native TFLite TTS done +${Date.now() - tsDetected}ms`);
        // Save audio to file for debugging
        const savePath = `${cacheDirectory}native_tts_${Date.now()}.wav`;
        await writeAsStringAsync(savePath, wavBase64, { encoding: EncodingType.Base64 });
        console.log(`[NativeTTS] Audio saved to: ${savePath}`);
        // Feed audio into native ML lip sync if available
        if (lipSync.isReady) {
          await lipSync.speakWithAudio(wavBase64);
        } else {
          // Play audio directly without lip sync
          const tempPath = `${cacheDirectory}tts_${Date.now()}.wav`;
          await writeAsStringAsync(tempPath, wavBase64, { encoding: EncodingType.Base64 });
          const { sound } = await Audio.Sound.createAsync({ uri: tempPath }, { shouldPlay: true });
          sound.setOnPlaybackStatusUpdate((status) => {
            if (status.isLoaded && status.didJustFinish) {
              sound.unloadAsync();
              setIsLipSyncSpeaking(false);
              isTTSPlayingRef.current = false;
              isPlayingSentenceRef.current = false;
              if (sentenceQueueRef.current.length > 0) {
                processNextSentenceRef.current();
              } else if (isMountedRef.current && conversationModeRef.current) {
                setTimeout(() => {
                  if (isMountedRef.current && conversationModeRef.current && !isTTSPlayingRef.current) {
                    startListeningRef.current();
                  }
                }, 1000);
              }
            }
          });
        }
      } catch (err: any) {
        console.error('[ChatScreen] Native TFLite TTS failed:', err.message);
        setIsLipSyncSpeaking(false);
        playDeviceSpeech(text);
      }
    } else {
      // Secondary: Server TTS (same voice as web version) + lip sync
      console.log('[ChatScreen] Using server TTS (web voice)');
      isTTSPlayingRef.current = true;
      setIsLipSyncSpeaking(true);
      try {
        // Always get WAV data from server (needed for both lip sync and direct playback)
        const result = await serverTTS.speakWithLipSync(text);
        if (!result || !isMountedRef.current) {
          throw new Error('Server TTS returned no audio');
        }
        console.log(`[TIMING] Server TTS done +${Date.now() - tsDetected}ms, duration=${result.duration_ms}ms`);

        if (lipSync.isReady) {
          // Feed WAV audio to lip sync pipeline (handles audio playback + frames)
          await lipSync.speakWithAudio(result.base64Audio);
          // lipSync.onSpeakEnd handles state cleanup — clean up server TTS resources
          result.sound.unloadAsync().catch(() => {});
          deleteAsync(result.tempPath, { idempotent: true }).catch(() => {});
        } else {
          // Lip sync not ready — play server audio directly via Sound callback
          console.log('[ChatScreen] Playing server TTS without lip sync');
          result.sound.setOnPlaybackStatusUpdate((status) => {
            if (status.isLoaded && status.didJustFinish) {
              console.log('[ChatScreen] Server TTS playback finished');
              result.sound.unloadAsync().catch(() => {});
              deleteAsync(result.tempPath, { idempotent: true }).catch(() => {});
              isTTSPlayingRef.current = false;
              if (isMountedRef.current) setIsLipSyncSpeaking(false);
              isPlayingSentenceRef.current = false;
              if (sentenceQueueRef.current.length > 0) {
                processNextSentenceRef.current();
              } else if (isMountedRef.current && conversationModeRef.current) {
                setTimeout(() => {
                  if (isMountedRef.current && conversationModeRef.current && !isTTSPlayingRef.current) {
                    startListeningRef.current();
                  }
                }, 1000);
              }
            }
          });
          await result.sound.playAsync();
        }
      } catch (err: any) {
        console.error('[ChatScreen] Server TTS failed:', err.message, err.code, err.response?.status);
        // Server TTSが失敗した場合、リップシンクなしでもう一度speakを試す
        // (speakWithLipSyncはWAV+デコードが必要だが、speakはMP3再生のみで軽い)
        try {
          console.log('[ChatScreen] Retrying with server TTS speak (mp3, no lip sync)');
          await serverTTS.speak(text);
          // speak成功 — onSpeakEndコールバックでstate cleanupされる
          return;
        } catch (retryErr: any) {
          console.error('[ChatScreen] Server TTS retry also failed:', retryErr.message);
        }
        if (isMountedRef.current) setIsLipSyncSpeaking(false);
        isTTSPlayingRef.current = false;
        // Last resort fallback: device speech
        playDeviceSpeech(text);
      }
    }
  }, [isMuted, avatar.gender, stopListening, isListening, nativeTTS.isReady, lipSync.isReady, nativeTTS.synthesizeToWavBase64]);

  // Process next sentence from the queue
  const processNextSentence = useCallback(() => {
    if (isPlayingSentenceRef.current) return; // Still playing current sentence
    if (!isMountedRef.current) return;

    // Check if we have prefetched audio ready for the next sentence
    const prefetched = prefetchedAudioRef.current;
    if (prefetched && sentenceQueueRef.current.length > 0) {
      const next = sentenceQueueRef.current.shift();
      console.log(`[ChatScreen] Using prefetched TTS for sentence (${sentenceQueueRef.current.length} remaining):`, next?.substring(0, 30));
      prefetchedAudioRef.current = null;
      isPlayingSentenceRef.current = true;

      // Feed prefetched audio directly to lip sync (skip TTS wait)
      if (lipSync.isReady) {
        if (prefetched.melBase64 && prefetched.melTimeSteps && prefetched.melChannels) {
          lipSync.speakWithAudioAndMel(
            prefetched.wavBase64, prefetched.melBase64,
            prefetched.melTimeSteps, prefetched.melChannels,
          ).catch((err: any) => {
            console.error('[ChatScreen] Prefetched lip sync failed:', err);
          });
        } else {
          lipSync.speakWithAudio(prefetched.wavBase64).catch((err: any) => {
            console.error('[ChatScreen] Prefetched lip sync failed:', err);
          });
        }
      } else {
        playTTS(next!);
      }
      return;
    }

    const next = sentenceQueueRef.current.shift();
    if (next) {
      console.log(`[ChatScreen] Processing next sentence (${sentenceQueueRef.current.length} remaining):`, next.substring(0, 30));
      isPlayingSentenceRef.current = true;
      playTTS(next);
    } else if (sentenceStreamDoneRef.current) {
      // All sentences processed, stream is done
      console.log('[ChatScreen] All sentences played');
      sentenceStreamDoneRef.current = false;
    }
  }, [playTTS, lipSync.isReady]);

  // Keep processNextSentenceRef in sync
  const processNextSentenceRef = useRef(processNextSentence);
  useEffect(() => { processNextSentenceRef.current = processNextSentence; }, [processNextSentence]);

  // Keep playTTSRef in sync with latest playTTS callback
  useEffect(() => { playTTSRef.current = playTTS; }, [playTTS]);

  // Play greeting with TTS once TTS is ready (lip sync optional)
  useEffect(() => {
    if (greetingPlayedRef.current || !greetingWithIntro) return;
    // Need TTS engine at minimum — native ONNX or server TTS (always available)
    // Server TTS is always ready, so on iOS we can start immediately
    if (!nativeTTS.isReady && Platform.OS !== 'ios') return;
    // Wait for model loader to finish (ready OR errored) so we can try lip sync
    if (modelLoader.isLoading) return;

    greetingPlayedRef.current = true;
    console.log('[ChatScreen] Playing greeting with TTS:', greetingWithIntro.substring(0, 50),
      '| LipSync:', modelLoader.isReady ? 'ready' : 'unavailable');

    // Add greeting as AI message
    setMessages(prev => {
      if (prev.some(m => m.id === 'greeting')) return prev;
      return [...prev, {
        id: 'greeting',
        text: greetingWithIntro,
        sender: 'ai' as const,
        timestamp: new Date(),
      }];
    });

    // Speak the greeting with TTS + lip sync
    setTimeout(() => {
      if (isMountedRef.current) {
        sentenceQueueRef.current.push(greetingWithIntro);
        sentenceTimestampRef.current.set(greetingWithIntro, Date.now());
        processNextSentenceRef.current();
      }
    }, 500);
  }, [nativeTTS.isReady, modelLoader.isReady, modelLoader.isLoading, greetingWithIntro]);

  // Helper: Play using device speech (expo-speech)
  const playDeviceSpeech = useCallback((text: string) => {
    console.log('[ChatScreen] Using device speech');
    Speech.stop();
    isTTSPlayingRef.current = true;
    setIsLipSyncSpeaking(true); // Trigger lip-sync frame animation
    const isFemale = avatar.gender === 'female';
    const pitch = isFemale ? 1.15 : 0.65;
    const defaultRate = isFemale ? 0.95 : 0.85;
    const rate = voiceSpeed ?? defaultRate;

    Speech.speak(text, {
      language: 'ja-JP',
      pitch,
      rate,
      onStart: () => {
        console.log('[ChatScreen] Device TTS started speaking');
      },
      onDone: () => {
        console.log('[ChatScreen] Device TTS finished');
        isTTSPlayingRef.current = false;
        setIsLipSyncSpeaking(false); // Stop lip-sync frame animation
        isPlayingSentenceRef.current = false;

        // Check for more sentences in the queue
        if (sentenceQueueRef.current.length > 0) {
          console.log(`[ChatScreen] ${sentenceQueueRef.current.length} sentences remaining in queue`);
          processNextSentenceRef.current();
        } else if (isMountedRef.current && conversationModeRef.current) {
          console.log('[ChatScreen] Restarting listening after device TTS (conversation mode)');
          // Delay restart to avoid picking up residual audio (echo prevention)
          setTimeout(() => {
            if (isMountedRef.current && conversationModeRef.current && !isTTSPlayingRef.current) {
              startListening();
            }
          }, 1000);
        }
      },
      onError: (error) => {
        console.error('[ChatScreen] Device TTS error:', error);
        isTTSPlayingRef.current = false;
        setIsLipSyncSpeaking(false); // Stop lip-sync on error too
        isPlayingSentenceRef.current = false;
        processNextSentenceRef.current(); // Try next sentence
      },
    });
  }, [avatar.gender, startListening]);

  // Note: Lip sync event handlers are now provided inline to useLipSync hook above

  // Track mounted state and cleanup on unmount
  useEffect(() => {
    isMountedRef.current = true;

    return () => {
      console.log('[ChatScreen] Unmounting - cleaning up...');
      isMountedRef.current = false;

      // Stop all audio
      Speech.stop();
      serverTTS.stop();
      stopListening();
      // Stop lip sync
      lipSync.stop();

      // Clear sentence queue
      sentenceQueueRef.current = [];
      isPlayingSentenceRef.current = false;
      sentenceStreamDoneRef.current = false;
      isPrefetchingRef.current = false;
      prefetchedAudioRef.current = null;

      // Abort any ongoing API requests
      abortStream();

      // Cleanup silence timer
      if (silenceTimerRef.current) {
        clearTimeout(silenceTimerRef.current);
        silenceTimerRef.current = null;
      }

      // Reset refs
      accumulatedTextRef.current = '';
      isTTSPlayingRef.current = false;
      conversationModeRef.current = false;
    };
  }, [stopListening]);

  // Restart listening after error in conversation mode
  useEffect(() => {
    // Don't restart if AI is speaking or restart already pending
    if (sttError && conversationMode && !isListening && !isStreaming && !isTTSPlayingRef.current && !isLipSyncSpeaking && !serverTTS.isSpeaking && !sttRestartPendingRef.current) {
      console.log('[ChatScreen] STT error in conversation mode:', sttError);
      sttRestartPendingRef.current = true;
      const timer = setTimeout(() => {
        sttRestartPendingRef.current = false;
        if (isMountedRef.current && conversationModeRef.current && !isStreaming && !isTTSPlayingRef.current && !isLipSyncSpeaking && !serverTTS.isSpeaking) {
          console.log('[ChatScreen] Restarting STT after error...');
          startListening();
        }
      }, 1500);
      return () => {
        clearTimeout(timer);
        sttRestartPendingRef.current = false;
      };
    }
  }, [sttError, conversationMode, isListening, isStreaming, startListening, isLipSyncSpeaking, serverTTS.isSpeaking]);

  // Auto-restart if STT stops unexpectedly in conversation mode (e.g., server disconnect)
  useEffect(() => {
    // Don't restart if AI is speaking (lip sync or TTS), server TTS is active, or if restart is already pending
    if (conversationMode && !isListening && !isStreaming && !sttError && !isTTSPlayingRef.current && !isLipSyncSpeaking && !serverTTS.isSpeaking && !sttRestartPendingRef.current) {
      // STT stopped but we're still in conversation mode - restart it
      console.log('[ChatScreen] STT stopped unexpectedly, scheduling restart...');
      sttRestartPendingRef.current = true;
      const timer = setTimeout(() => {
        sttRestartPendingRef.current = false;
        // Double-check TTS is not playing before restarting (echo prevention)
        if (isMountedRef.current && conversationModeRef.current && !isStreaming && !isTTSPlayingRef.current && !isLipSyncSpeaking && !serverTTS.isSpeaking) {
          console.log('[ChatScreen] Executing STT restart');
          startListening();
        }
      }, 800);
      return () => {
        clearTimeout(timer);
        sttRestartPendingRef.current = false;
      };
    }
  }, [conversationMode, isListening, isStreaming, sttError, startListening, isLipSyncSpeaking, serverTTS.isSpeaking]);

  // Auto-scroll on new messages
  useEffect(() => {
    if (messages.length > 0 || currentStreamText) {
      setTimeout(() => {
        flatListRef.current?.scrollToEnd({ animated: true });
      }, 100);
    }
  }, [messages, currentStreamText]);

  // Send message via streaming chat hook
  const handleSend = useCallback(async (overrideText?: string) => {
    const textToSend = overrideText || inputText;
    if (!textToSend.trim() || isStreaming) return;

    const messageText = textToSend.trim();
    setInputText('');
    setCurrentStreamText('');
    ensureAudioResumed();

    // Clear STT state to prevent double-send
    // (silence timer may still be pending with the same text)
    if (silenceTimerRef.current) {
      clearTimeout(silenceTimerRef.current);
      silenceTimerRef.current = null;
    }
    accumulatedTextRef.current = '';
    lastProcessedTranscriptRef.current = '';
    setAutoSendText(null);
    resetTranscript();
    // Stop listening — TTS will restart it after AI response completes
    if (isListening) {
      stopListening();
    }

    // Reset sentence queue for new message
    sentenceQueueRef.current = [];
    isPlayingSentenceRef.current = false;
    sentenceStreamDoneRef.current = false;
    // Stop any ongoing TTS/lip-sync from previous message
    lipSync.stop();
    Speech.stop();

    // Add user message
    const userMessage: ChatMessage = {
      id: Date.now().toString(),
      text: messageText,
      sender: 'user',
      timestamp: new Date(),
    };
    setMessages(prev => [...prev, userMessage]);

    // Build messages array for API
    const apiMessages = [
      { role: 'system' as const, content: SYSTEM_PROMPT },
      ...messages.map(m => ({
        role: (m.sender === 'user' ? 'user' : 'assistant') as 'user' | 'assistant',
        content: m.text,
      })),
      { role: 'user' as const, content: messageText },
    ];

    console.log('[ChatScreen] Sending via streaming hook', businessId ? `(business: ${businessId}, temp: ${temperature})` : '');
    await streamChat(apiMessages, 'gpt-4o', temperature ?? 0.1);
  }, [inputText, isStreaming, isListening, messages, streamChat, ensureAudioResumed, businessId, temperature, resetTranscript, stopListening]);

  // Auto-send in conversation mode - triggers when autoSendText is set
  useEffect(() => {
    if (autoSendText && !isStreaming && isMountedRef.current) {
      console.log('[ChatScreen] Auto-sending message:', autoSendText.substring(0, 30));
      const textToSend = autoSendText;
      setAutoSendText(null); // Clear immediately to prevent double-send
      handleSend(textToSend);
    }
  }, [autoSendText, isStreaming, handleSend]);

  // Stop streaming
  const handleStopStreaming = useCallback(() => {
    abortStream();
  }, [abortStream]);

  // Handle back navigation with proper cleanup
  const handleGoBack = useCallback(async () => {
    console.log('[ChatScreen] ========== NAVIGATING BACK ==========');

    // Set exiting state first to stop video/camera rendering
    setIsExiting(true);
    console.log('[ChatScreen] Set isExiting to true');

    // Small delay to allow video/camera to stop
    await new Promise(resolve => setTimeout(resolve, 100));

    try {
      // Mark as unmounted to prevent further state updates
      isMountedRef.current = false;
      console.log('[ChatScreen] Set isMountedRef to false');

      // Stop TTS
      try {
        Speech.stop();
        lipSync.stop();
        lipSyncRef.current?.stop?.();
        console.log('[ChatScreen] Speech stopped');
      } catch (e) {
        console.log('[ChatScreen] Error stopping speech:', e);
      }

      // Stop STT
      try {
        await stopListening();
        console.log('[ChatScreen] STT stopped');
      } catch (e) {
        console.log('[ChatScreen] Error stopping STT:', e);
      }

      // Abort any pending requests
      try {
        abortStream();
        console.log('[ChatScreen] Aborted pending requests');
      } catch (e) {
        console.log('[ChatScreen] Error aborting requests:', e);
      }

      // Clear timers
      if (silenceTimerRef.current) {
        clearTimeout(silenceTimerRef.current);
        silenceTimerRef.current = null;
        console.log('[ChatScreen] Cleared silence timer');
      }

      // Reset refs
      conversationModeRef.current = false;
      isTTSPlayingRef.current = false;
      accumulatedTextRef.current = '';

      console.log('[ChatScreen] Cleanup complete, navigating...');
    } catch (error) {
      console.error('[ChatScreen] Error during cleanup:', error);
    }

    // Navigate back (outside try-catch to ensure navigation happens)
    navigation.goBack();
    console.log('[ChatScreen] goBack() called');
  }, [navigation, stopListening]);

  // Render message bubble
  const renderMessage = useCallback(({ item }: { item: ChatMessage }) => (
    <View
      style={[
        styles.messageBubble,
        item.sender === 'user' ? styles.userBubble : styles.aiBubble,
      ]}
    >
      <Text
        style={[
          styles.messageText,
          item.sender === 'user' ? styles.userText : styles.aiText,
        ]}
      >
        {item.text}
      </Text>
    </View>
  ), []);

  // Build display messages (including streaming)
  const displayMessages = currentStreamText
    ? [...messages, { id: 'streaming', text: currentStreamText, sender: 'ai' as const, timestamp: new Date() }]
    : messages;

  return (
      <KeyboardAvoidingView
        style={styles.container}
        behavior={Platform.OS === 'ios' ? 'padding' : 'height'}
      >
        <StatusBar barStyle="light-content" translucent backgroundColor="transparent" />
        {/* アバター表示エリア */}
      <View style={[styles.avatarArea, { paddingTop: Math.max(insets.top, 20) }]}>
        <TouchableOpacity
          style={[styles.backButton, { top: insets.top + 8 }]}
          onPress={handleGoBack}
        >
          <Text style={styles.backButtonText}>← 戻る</Text>
        </TouchableOpacity>

        {/* STT Listening Indicator */}
        {isListening && !isLipSyncSpeaking && !isStreaming && (
          <View style={styles.listeningIndicator}>
            <View style={styles.listeningDot} />
            <Text style={styles.listeningText}>聴いています...</Text>
          </View>
        )}


        {/* Model Loading Status */}
        {modelLoader.isLoading && (
          <View style={styles.ttsDownloadProgress}>
            <Text style={styles.ttsDownloadText}>
              MLモデルを読み込み中...
            </Text>
            <ActivityIndicator color="#fff" size="small" />
          </View>
        )}

        {/* Model Load Error */}
        {modelLoader.error && (
          <View style={[styles.ttsDownloadProgress, { backgroundColor: '#EF4444' }]}>
            <Text style={styles.ttsDownloadText}>
              モデル読み込みエラー: {modelLoader.error}
            </Text>
          </View>
        )}

        {/* Model Ready Notification */}
        {showModelReadyNotification && (
          <View style={styles.ttsReadyNotification}>
            <Text style={styles.ttsReadyText}>ML lip sync ready</Text>
          </View>
        )}

        {/* アバター表示 - Native video for idle loop, ML lip-sync overlay */}
        <View style={[styles.avatarContainer, isListening && styles.avatarListening]}>
          <View style={[styles.avatarVideoContainer, isLipSyncSpeaking && styles.avatarVideoSpeaking]}>
            {/* Native idle video + ML lip-sync overlay */}
            {!isExiting && (
              <NativeAvatar
                gender={avatar.gender}
                avatarAssetPath={avatarAssetPath || undefined}
                isSpeaking={isLipSyncSpeaking}
                isGenerating={lipSync.isGenerating}
                lipSyncFrame={lipSync.currentFrame}
                lipSyncWidth={lipSync.frameWidth}
                lipSyncHeight={lipSync.frameHeight}
                style={styles.avatarVideo}
              />
            )}
          </View>
          {isStreaming && (
            <View style={styles.avatarSpeaking}>
              <ActivityIndicator color="#8E44AD" />
              <Text style={styles.streamingText}>応答中...</Text>
            </View>
          )}
        </View>

        {/* 自分のカメラ（PIP） */}
        {isCameraOn && !isExiting && (
          <View style={styles.pipContainer}>
            {cameraPermission?.granted ? (
              <CameraView
                style={styles.pipCamera}
                facing="front"
              />
            ) : (
              <TouchableOpacity
                style={styles.pipPlaceholder}
                onPress={requestCameraPermission}
              >
                <Text style={styles.pipText}>📷 タップして許可</Text>
              </TouchableOpacity>
            )}
          </View>
        )}

        {/* アバター名 */}
        <Text style={styles.avatarName}>
          {avatar?.name || 'AI アバター'}
        </Text>
      </View>

      {/* Hidden WebView for VITS TTS + lip sync (WASM-based) — only load as fallback */}
      {!nativeTTS.isReady && <View style={styles.hiddenWebView}>
        <WebViewLipSync
          ref={lipSyncRef}
          gender={avatar.gender}
          avatarAssetPath={avatarAssetPath || undefined}
          onReady={() => {
            console.log('[ChatScreen] WebView lip sync ready');
          }}
          onTTSReady={() => {
            console.log('[ChatScreen] WebView VITS TTS ready');
            setIsWebViewTTSReady(true);
          }}
          onAudioWithMelSynthesized={(wavBase64: string, melBase64: string, melTimeSteps: number, melChannels: number) => {
            // If prefetching, buffer the result instead of processing
            if (isPrefetchingRef.current) {
              console.log('[ChatScreen] Prefetched TTS audio + mel buffered (', melTimeSteps, 'timeSteps)');
              prefetchedAudioRef.current = { wavBase64, melBase64, melTimeSteps, melChannels };
              isPrefetchingRef.current = false;
              return;
            }

            // Best path: WebView computed mel via ONNX — no JS mel needed
            console.log(`[TIMING] ChatScreen feeding audio+mel to lipSync (${melTimeSteps} timeSteps)`);
            if (lipSync.isReady) {
              lipSync.speakWithAudioAndMel(wavBase64, melBase64, melTimeSteps, melChannels).catch((err: any) => {
                console.error('[ChatScreen] Native lip sync failed:', err);
              });
            } else {
              // Native ML not ready — play audio without lip sync
              console.log('[ChatScreen] Native ML not ready, playing audio only');
              const tempPath = `${cacheDirectory}tts_${Date.now()}.wav`;
              writeAsStringAsync(tempPath, wavBase64, { encoding: EncodingType.Base64 })
                .then(() => Audio.Sound.createAsync({ uri: tempPath }, { shouldPlay: true }))
                .then(({ sound }) => {
                  sound.setOnPlaybackStatusUpdate((status) => {
                    if (status.isLoaded && status.didJustFinish) {
                      sound.unloadAsync();
                      setIsLipSyncSpeaking(false);
                      isTTSPlayingRef.current = false;
                    }
                  });
                });
              setIsLipSyncSpeaking(true);
              isTTSPlayingRef.current = true;
            }
          }}
          onAudioSynthesized={(wavBase64: string) => {
            // If prefetching, buffer the result instead of processing
            if (isPrefetchingRef.current) {
              console.log('[ChatScreen] Prefetched TTS audio buffered (no mel)');
              prefetchedAudioRef.current = { wavBase64 };
              isPrefetchingRef.current = false;
              return;
            }

            // Fallback path: WebView ONNX mel failed, RN uses JS mel
            console.log('[TIMING] ChatScreen feeding audio (no mel) to lipSync — will compute JS mel');
            if (lipSync.isReady) {
              lipSync.speakWithAudio(wavBase64).catch((err: any) => {
                console.error('[ChatScreen] Native lip sync failed:', err);
              });
            } else {
              console.log('[ChatScreen] Native ML not ready, playing audio only');
              const tempPath = `${cacheDirectory}tts_${Date.now()}.wav`;
              writeAsStringAsync(tempPath, wavBase64, { encoding: EncodingType.Base64 })
                .then(() => Audio.Sound.createAsync({ uri: tempPath }, { shouldPlay: true }))
                .then(({ sound }) => {
                  sound.setOnPlaybackStatusUpdate((status) => {
                    if (status.isLoaded && status.didJustFinish) {
                      sound.unloadAsync();
                      setIsLipSyncSpeaking(false);
                      isTTSPlayingRef.current = false;
                    }
                  });
                });
              setIsLipSyncSpeaking(true);
              isTTSPlayingRef.current = true;
            }
          }}
          onSpeakStart={() => {
            console.log('[ChatScreen] WebView lip sync speaking started');
            setIsLipSyncSpeaking(true);
          }}
          onSpeakEnd={() => {
            console.log('[ChatScreen] WebView lip sync speaking ended');
            setIsLipSyncSpeaking(false);
            isTTSPlayingRef.current = false;
            isPlayingSentenceRef.current = false;

            // Check for more sentences
            if (sentenceQueueRef.current.length > 0) {
              console.log(`[ChatScreen] ${sentenceQueueRef.current.length} sentences remaining in queue`);
              processNextSentenceRef.current();
            } else if (isMountedRef.current && conversationModeRef.current) {
              console.log('[ChatScreen] Restarting listening after WebView lip sync (conversation mode)');
              setTimeout(() => {
                if (isMountedRef.current && conversationModeRef.current && !isTTSPlayingRef.current) {
                  startListeningRef.current();
                }
              }, 1000);
            }
          }}
          onError={(error) => {
            console.error('[ChatScreen] WebView lip sync error:', error);
          }}
        />
      </View>}

      {/* チャット履歴 */}
      <View style={styles.chatArea}>
        <FlatList
          ref={flatListRef}
          data={displayMessages}
          renderItem={renderMessage}
          keyExtractor={(item) => item.id}
          contentContainerStyle={styles.messageList}
          showsVerticalScrollIndicator={false}
          ListEmptyComponent={
            <View style={styles.emptyChat}>
              <Text style={styles.emptyChatText}>
                アバターに話しかけてみましょう
              </Text>
            </View>
          }
        />
      </View>

      {/* 入力エリア */}
      <View style={[styles.inputArea, { paddingBottom: Math.max(insets.bottom, 16) }]}>
        {/* STT Status indicator */}
        {(conversationMode || isListening || sttProcessing || sttError || interimTranscript) && (
          <View style={styles.sttStatus}>
            {conversationMode && !isListening && !sttProcessing && !isStreaming && !interimTranscript && (
              <Text style={styles.sttConversation}>🗣️ 会話モード - 話しかけてください</Text>
            )}
            {isListening && !interimTranscript && (
              <Text style={styles.sttListening}>🎙️ 音声認識中...</Text>
            )}
            {interimTranscript && (
              <Text style={styles.sttTranscript}>🎙️ {interimTranscript}</Text>
            )}
            {sttProcessing && (
              <Text style={styles.sttProcessing}>⏳ 処理中...</Text>
            )}
            {isStreaming && conversationMode && (
              <Text style={styles.sttProcessing}>💭 応答中...</Text>
            )}
            {sttError && (
              <Text style={styles.sttError}>{sttError}</Text>
            )}
          </View>
        )}

        {/* コントロールバー */}
        <View style={styles.controlBar}>
          <TouchableOpacity
            style={[styles.controlButton, conversationMode && styles.micActive]}
            onPress={toggleMic}
          >
            <Text style={styles.controlIcon}>{conversationMode ? '🔴' : '🎤'}</Text>
          </TouchableOpacity>

          <TouchableOpacity
            style={[styles.controlButton, isCameraOn && styles.controlActive]}
            onPress={() => setIsCameraOn(!isCameraOn)}
          >
            <Text style={styles.controlIcon}>📹</Text>
          </TouchableOpacity>

          <TouchableOpacity
            style={[styles.controlButton, !isMuted && styles.controlActive]}
            onPress={() => setIsMuted(!isMuted)}
          >
            <Text style={styles.controlIcon}>{isMuted ? '🔇' : '🔊'}</Text>
          </TouchableOpacity>

          {isStreaming ? (
            <TouchableOpacity
              style={[styles.controlButton, styles.stopButton]}
              onPress={handleStopStreaming}
            >
              <Text style={styles.controlIcon}>⏹️</Text>
            </TouchableOpacity>
          ) : (
            <TouchableOpacity
              style={[styles.controlButton, styles.endCallButton]}
              onPress={handleGoBack}
            >
              <Text style={styles.controlIcon}>📞</Text>
            </TouchableOpacity>
          )}
        </View>

        {/* テキスト入力 */}
        <View style={styles.inputRow}>
          <TextInput
            style={styles.textInput}
            value={inputText}
            onChangeText={setInputText}
            placeholder="メッセージを入力..."
            placeholderTextColor="#9CA3AF"
            multiline
            maxLength={500}
            editable={!isStreaming}
          />
          <TouchableOpacity
            style={[
              styles.sendButton,
              (!inputText.trim() || isStreaming) && styles.sendDisabled,
            ]}
            onPress={() => handleSend()}
            disabled={!inputText.trim() || isStreaming}
          >
            {isStreaming ? (
              <ActivityIndicator color="#fff" size="small" />
            ) : (
              <Text style={styles.sendIcon}>➤</Text>
            )}
          </TouchableOpacity>
        </View>
      </View>
      </KeyboardAvoidingView>
  );
};

const styles = StyleSheet.create({
  container: {
    flex: 1,
    backgroundColor: '#1A1A2E',
  },
  avatarArea: {
    height: '45%',
    justifyContent: 'center',
    alignItems: 'center',
    position: 'relative',
  },
  backButton: {
    position: 'absolute',
    left: 16,
    zIndex: 10,
    padding: 8,
  },
  backButtonText: {
    color: '#fff',
    fontSize: 16,
  },
  avatarContainer: {
    alignItems: 'center',
  },
  avatarListening: {
    borderWidth: 3,
    borderColor: '#22C55E',
    borderRadius: 12,
    padding: 4,
  },
  listeningIndicator: {
    flexDirection: 'row',
    alignItems: 'center',
    backgroundColor: '#22C55E',
    paddingHorizontal: 16,
    paddingVertical: 8,
    borderRadius: 20,
    marginBottom: 12,
    shadowColor: '#22C55E',
    shadowOffset: { width: 0, height: 0 },
    shadowOpacity: 0.5,
    shadowRadius: 10,
    elevation: 5,
  },
  listeningDot: {
    width: 12,
    height: 12,
    borderRadius: 6,
    backgroundColor: '#FFFFFF',
    marginRight: 8,
  },
  listeningText: {
    color: '#FFFFFF',
    fontWeight: '700',
    fontSize: 14,
  },
  ttsReadyNotification: {
    flexDirection: 'row',
    alignItems: 'center',
    backgroundColor: '#10B981',
    paddingHorizontal: 16,
    paddingVertical: 8,
    borderRadius: 20,
    marginBottom: 12,
  },
  ttsReadyText: {
    color: '#FFFFFF',
    fontWeight: '600',
    fontSize: 14,
  },
  ttsDownloadProgress: {
    alignItems: 'center',
    backgroundColor: '#3B82F6',
    paddingHorizontal: 16,
    paddingVertical: 10,
    borderRadius: 12,
    marginBottom: 12,
    width: '80%',
  },
  ttsDownloadText: {
    color: '#FFFFFF',
    fontWeight: '600',
    fontSize: 13,
    marginBottom: 6,
  },
  avatarImage: {
    width: 160,
    height: 160,
    borderRadius: 80,
    borderWidth: 4,
    borderColor: '#8E44AD',
  },
  avatarVideoContainer: {
    width: 180,
    height: 240,
    borderRadius: 16,
    borderWidth: 3,
    borderColor: '#8E44AD',
    overflow: 'hidden',
    backgroundColor: '#000',
  },
  avatarVideoSpeaking: {
    borderColor: '#2ECC71',
  },
  avatarVideo: {
    width: '100%',
    height: '100%',
  },
  avatarSpeaking: {
    position: 'absolute',
    bottom: -30,
    flexDirection: 'row',
    alignItems: 'center',
  },
  streamingText: {
    color: '#8E44AD',
    marginLeft: 8,
    fontSize: 14,
  },
  avatarName: {
    color: '#fff',
    fontSize: 20,
    fontWeight: '600',
    marginTop: 40,
  },
  pipContainer: {
    position: 'absolute',
    bottom: 20,
    right: 20,
  },
  pipPlaceholder: {
    width: 80,
    height: 100,
    backgroundColor: '#27AE60',
    borderRadius: 12,
    justifyContent: 'center',
    alignItems: 'center',
    borderWidth: 2,
    borderColor: '#fff',
  },
  pipCamera: {
    width: 80,
    height: 100,
    borderRadius: 12,
    overflow: 'hidden',
    borderWidth: 2,
    borderColor: '#fff',
  },
  pipText: {
    color: '#fff',
    fontSize: 12,
  },
  chatArea: {
    flex: 1,
    backgroundColor: '#fff',
    borderTopLeftRadius: 24,
    borderTopRightRadius: 24,
    paddingTop: 16,
  },
  messageList: {
    paddingHorizontal: 16,
    paddingBottom: 16,
  },
  emptyChat: {
    flex: 1,
    justifyContent: 'center',
    alignItems: 'center',
    paddingTop: 40,
  },
  emptyChatText: {
    color: '#9CA3AF',
    fontSize: 14,
  },
  messageBubble: {
    maxWidth: '80%',
    padding: 12,
    borderRadius: 16,
    marginVertical: 4,
  },
  userBubble: {
    alignSelf: 'flex-end',
    backgroundColor: '#8E44AD',
    borderBottomRightRadius: 4,
  },
  aiBubble: {
    alignSelf: 'flex-start',
    backgroundColor: '#F3F4F6',
    borderBottomLeftRadius: 4,
  },
  messageText: {
    fontSize: 15,
    lineHeight: 22,
  },
  userText: {
    color: '#fff',
  },
  aiText: {
    color: '#1F2937',
  },
  inputArea: {
    backgroundColor: '#fff',
    paddingHorizontal: 16,
    borderTopWidth: 1,
    borderTopColor: '#E5E7EB',
  },
  controlBar: {
    flexDirection: 'row',
    justifyContent: 'center',
    paddingVertical: 12,
    gap: 16,
  },
  controlButton: {
    width: 50,
    height: 50,
    borderRadius: 25,
    backgroundColor: '#F3F4F6',
    justifyContent: 'center',
    alignItems: 'center',
  },
  controlActive: {
    backgroundColor: '#E0E7FF',
  },
  micActive: {
    backgroundColor: '#FEE2E2',
    borderWidth: 2,
    borderColor: '#EF4444',
  },
  hiddenWebView: {
    position: 'absolute',
    width: 180,
    height: 240,
    opacity: 0,
    pointerEvents: 'none',
  },
  sttStatus: {
    alignItems: 'center',
    paddingVertical: 8,
  },
  sttListening: {
    color: '#EF4444',
    fontSize: 14,
    fontWeight: '600',
  },
  sttProcessing: {
    color: '#F59E0B',
    fontSize: 14,
    fontWeight: '600',
  },
  sttConversation: {
    color: '#10B981',
    fontSize: 14,
    fontWeight: '600',
  },
  sttTranscript: {
    color: '#3B82F6',
    fontSize: 16,
    fontWeight: '600',
    textAlign: 'center',
    paddingHorizontal: 16,
  },
  sttError: {
    color: '#DC2626',
    fontSize: 12,
  },
  endCallButton: {
    backgroundColor: '#FEE2E2',
  },
  stopButton: {
    backgroundColor: '#FEF3C7',
  },
  controlIcon: {
    fontSize: 24,
  },
  inputRow: {
    flexDirection: 'row',
    alignItems: 'flex-end',
  },
  textInput: {
    flex: 1,
    backgroundColor: '#F3F4F6',
    borderRadius: 20,
    paddingHorizontal: 16,
    paddingVertical: 12,
    fontSize: 16,
    maxHeight: 100,
    color: '#1F2937',
  },
  sendButton: {
    width: 44,
    height: 44,
    borderRadius: 22,
    backgroundColor: '#8E44AD',
    justifyContent: 'center',
    alignItems: 'center',
    marginLeft: 8,
  },
  sendDisabled: {
    backgroundColor: '#D1D5DB',
  },
  sendIcon: {
    color: '#fff',
    fontSize: 20,
  },
});

export default ChatScreen;
