/**
 * Speech-to-Text Hook for React Native
 * Uses native device speech recognition via expo-speech-recognition
 */

import { useState, useCallback, useEffect, useRef } from 'react';
import { Platform } from 'react-native';
import { ExpoSpeechRecognitionModule } from 'expo-speech-recognition';

interface STTConfig {
  languageCode?: string;
  debug?: boolean;
}

interface UseGoogleSTTReturn {
  isListening: boolean;
  isProcessing: boolean;
  interimTranscript: string;
  finalTranscript: string;
  error: string | null;
  startListening: () => Promise<void>;
  stopListening: () => Promise<void>;
  resetTranscript: () => void;
}

const useGoogleSTT = (config: STTConfig = {}): UseGoogleSTTReturn => {
  const [isListening, setIsListening] = useState(false);
  const [isProcessing, setIsProcessing] = useState(false);
  const [interimTranscript, setInterimTranscript] = useState('');
  const [finalTranscript, setFinalTranscript] = useState('');
  const [error, setError] = useState<string | null>(null);

  const settings = useRef({
    languageCode: config.languageCode || 'ja-JP',
    debug: config.debug || false,
  });

  const isMountedRef = useRef(true);
  const isStartingRef = useRef(false); // Prevent concurrent starts
  const lastStartTimeRef = useRef(0); // Debounce rapid restarts
  const lastFinalTranscriptRef = useRef(''); // Deduplication: last final transcript text
  const lastFinalTimeRef = useRef(0); // Deduplication: timestamp of last final transcript

  const log = useCallback((message: string, type: string = 'info') => {
    if (settings.current.debug) {
      console.log(`[STT ${type}] ${message}`);
    }
  }, []);

  // Set up event listeners
  useEffect(() => {
    isMountedRef.current = true;

    const startSubscription = ExpoSpeechRecognitionModule.addListener('start', () => {
      log('Recognition started', 'event');
      if (isMountedRef.current) {
        setIsListening(true);
        setError(null);
      }
    });

    const endSubscription = ExpoSpeechRecognitionModule.addListener('end', () => {
      log('Recognition ended', 'event');
      if (isMountedRef.current) {
        setIsListening(false);
        setIsProcessing(false);
      }
    });

    const resultSubscription = ExpoSpeechRecognitionModule.addListener('result', (event: any) => {
      log(`Result: ${JSON.stringify(event)}`, 'event');

      if (!isMountedRef.current) return;

      // expo-speech-recognition format:
      // { results: [{ transcript, confidence, segments }], isFinal: boolean }
      // Note: isFinal is at event level, NOT inside results!
      let transcript = '';
      const isFinal = event.isFinal === true;

      if (event.results && event.results.length > 0) {
        // Get the best transcript (first result has highest confidence)
        transcript = event.results[0].transcript || '';
      }

      if (transcript) {
        if (isFinal) {
          // Deduplication: ignore identical transcript within 2 seconds
          const now = Date.now();
          if (transcript === lastFinalTranscriptRef.current && now - lastFinalTimeRef.current < 2000) {
            log(`Duplicate final ignored: ${transcript}`, 'dedup');
            return;
          }
          lastFinalTranscriptRef.current = transcript;
          lastFinalTimeRef.current = now;

          log(`Final: ${transcript}`, 'transcript');
          setFinalTranscript(transcript);
          setInterimTranscript('');
        } else {
          log(`Interim: ${transcript}`, 'transcript');
          setInterimTranscript(transcript);
        }
      }
    });

    const errorSubscription = ExpoSpeechRecognitionModule.addListener('error', (event: any) => {
      log(`Error: ${event.error} - ${event.message}`, 'error');

      if (!isMountedRef.current) return;

      const lowerMsg = (event.message || event.error || '').toLowerCase();

      // "no-speech" is not a critical error - it's expected when user is silent
      // Don't set error state for it, just let the recognition end naturally
      if (lowerMsg.includes('no speech') || lowerMsg.includes('no-speech')) {
        // Don't set error - this is normal behavior
        setIsListening(false);
        setIsProcessing(false);
        return;
      }

      // Translate common error messages to Japanese
      let errorMsg = event.message || event.error;

      if (lowerMsg.includes('network') || lowerMsg.includes('server') || lowerMsg.includes('disconnect')) {
        errorMsg = '接続が切断されました。再接続中...';
      } else if (lowerMsg.includes('audio') || lowerMsg.includes('recording')) {
        errorMsg = 'マイクエラー';
      } else if (lowerMsg.includes('timeout')) {
        errorMsg = 'タイムアウト';
      } else if (lowerMsg.includes('client')) {
        // Generic client errors - don't show to user, just restart
        setIsListening(false);
        setIsProcessing(false);
        return;
      }

      setError(errorMsg);
      setIsListening(false);
      setIsProcessing(false);
    });

    return () => {
      log('Cleaning up STT listeners', 'control');
      isMountedRef.current = false;
      startSubscription.remove();
      endSubscription.remove();
      resultSubscription.remove();
      errorSubscription.remove();
    };
  }, [log]);

  // Start listening
  const startListening = useCallback(async () => {
    // Prevent concurrent starts
    if (isStartingRef.current) {
      log('Already starting, ignoring duplicate start request', 'control');
      return;
    }

    // Debounce rapid restarts (minimum 300ms between starts)
    const now = Date.now();
    if (now - lastStartTimeRef.current < 300) {
      log('Too rapid restart, debouncing', 'control');
      return;
    }

    isStartingRef.current = true;
    lastStartTimeRef.current = now;

    try {
      setError(null);
      setInterimTranscript('');

      // Check permissions
      const result = await ExpoSpeechRecognitionModule.requestPermissionsAsync();
      if (!result.granted) {
        setError('マイクの許可が必要です');
        log('Permission denied', 'error');
        isStartingRef.current = false;
        return;
      }

      // Check if speech recognition is available
      const available = await ExpoSpeechRecognitionModule.isRecognitionAvailable();
      if (!available) {
        setError('この端末では音声認識を利用できません');
        log('Recognition not available', 'error');
        isStartingRef.current = false;
        return;
      }

      log(`Starting recognition with language: ${settings.current.languageCode}`, 'control');

      // Start recognition
      // Android: continuous=true works well (stops after final, needs restart)
      // iOS: continuous=true fires duplicate finals, so use continuous=false
      //       and restart after each final transcript in ChatScreen
      await ExpoSpeechRecognitionModule.start({
        lang: settings.current.languageCode,
        interimResults: true,
        continuous: Platform.OS !== 'ios',
      });

    } catch (e: any) {
      log(`Start error: ${e.message}`, 'error');
      setError(`開始できませんでした: ${e.message}`);
    } finally {
      // Reset starting flag after a short delay to allow the 'start' event to fire
      setTimeout(() => {
        isStartingRef.current = false;
      }, 100);
    }
  }, [log]);

  // Stop listening
  const stopListening = useCallback(async () => {
    try {
      log('Stopping recognition', 'control');
      // ExpoSpeechRecognitionModule.stop() is synchronous (returns void)
      ExpoSpeechRecognitionModule.stop();
      log('Recognition stopped successfully', 'control');
    } catch (e: any) {
      log(`Stop error: ${e.message}`, 'error');
    }
  }, [log]);

  // Reset transcript
  const resetTranscript = useCallback(() => {
    setInterimTranscript('');
    setFinalTranscript('');
  }, []);

  // Cleanup on unmount
  useEffect(() => {
    return () => {
      console.log('[useGoogleSTT] Unmounting, stopping recognition...');
      try {
        ExpoSpeechRecognitionModule.stop();
      } catch (e) {
        console.log('[useGoogleSTT] Stop on unmount error (ignored):', e);
      }
    };
  }, []);

  return {
    isListening,
    isProcessing,
    interimTranscript,
    finalTranscript,
    error,
    startListening,
    stopListening,
    resetTranscript,
  };
};

export default useGoogleSTT;
