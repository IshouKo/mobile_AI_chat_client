/**
 * Chat Stream Hook using expo/fetch for real-time SSE streaming
 * AI Mobile App
 *
 * Expo SDK 54 ships expo/fetch which provides real ReadableStream support,
 * unlike React Native's built-in fetch which buffers the entire response.
 */

import { useCallback, useRef, useState, useEffect } from 'react';
import { fetch as expoFetch } from 'expo/fetch';
import { ENV } from '../config/env';

interface ChatMessage {
  role: 'system' | 'user' | 'assistant';
  content: string;
}

// Sentence boundary pattern for Japanese/English text
const SENTENCE_BOUNDARY = /([。！？!?])/;

/**
 * Split text into complete sentences + remainder.
 * Returns { sentences: string[], remainder: string }
 */
function extractSentences(text: string): { sentences: string[]; remainder: string } {
  const parts = text.split(SENTENCE_BOUNDARY);
  const sentences: string[] = [];
  let i = 0;

  // parts alternates: [text, punct, text, punct, ..., text]
  while (i < parts.length - 1) {
    if (i + 1 < parts.length && SENTENCE_BOUNDARY.test(parts[i + 1])) {
      const sentence = parts[i] + parts[i + 1];
      if (sentence.trim()) sentences.push(sentence.trim());
      i += 2;
    } else {
      break;
    }
  }

  // Remaining text (incomplete sentence)
  const remainder = parts.slice(i).join('');
  return { sentences, remainder };
}

interface ChatStreamOptions {
  onChunk?: (chunk: string) => void;
  onSentence?: (sentence: string) => void; // Fires when a complete sentence is detected during streaming
  onComplete?: (fullText: string) => void;
  onError?: (error: Error) => void;
}

export const useChatStream = (options: ChatStreamOptions = {}) => {
  const [isStreaming, setIsStreaming] = useState(false);
  const abortControllerRef = useRef<AbortController | null>(null);

  // Use refs for callbacks to avoid stale closures
  const onChunkRef = useRef(options.onChunk);
  const onSentenceRef = useRef(options.onSentence);
  const onCompleteRef = useRef(options.onComplete);
  const onErrorRef = useRef(options.onError);

  useEffect(() => {
    onChunkRef.current = options.onChunk;
    onSentenceRef.current = options.onSentence;
    onCompleteRef.current = options.onComplete;
    onErrorRef.current = options.onError;
  }, [options.onChunk, options.onSentence, options.onComplete, options.onError]);

  const sendMessage = useCallback(
    async (messages: ChatMessage[], model: string = 'gpt-4o', temperature: number = 0.1) => {
      setIsStreaming(true);
      let fullText = '';
      let sentenceBuffer = ''; // Accumulates tokens for sentence detection

      const controller = new AbortController();
      abortControllerRef.current = controller;

      try {
        const response = await expoFetch(`${ENV.API_BASE_URL}/api/chatStream`, {
          method: 'POST',
          headers: {
            'Content-Type': 'application/json',
            'Accept': 'text/event-stream',
          },
          body: JSON.stringify({ model, messages, temperature }),
          signal: controller.signal,
        });

        if (!response.ok) {
          throw new Error(`HTTP error! status: ${response.status}`);
        }

        const reader = response.body!.getReader();
        const decoder = new TextDecoder();
        let buffer = '';

        while (true) {
          const { done, value } = await reader.read();
          if (done) break;

          buffer += decoder.decode(value, { stream: true });

          // Process complete SSE lines from buffer
          const lines = buffer.split('\n');
          // Keep the last potentially incomplete line in the buffer
          buffer = lines.pop() || '';

          // Collect tokens from this batch of lines
          const tokens: string[] = [];
          for (const line of lines) {
            if (line.startsWith('data: ')) {
              const data = line.slice(6);
              if (data === '[DONE]') continue;
              try {
                const parsed = JSON.parse(data);
                const content = parsed.choices?.[0]?.delta?.content;
                if (content) {
                  tokens.push(content);
                }
              } catch {
                // Incomplete JSON chunk, skip
              }
            }
          }

          // Deliver tokens one by one with a small delay for visible streaming effect
          for (const token of tokens) {
            fullText += token;
            sentenceBuffer += token;
            onChunkRef.current?.(token);

            // Check for sentence boundaries and emit complete sentences
            if (onSentenceRef.current) {
              const { sentences, remainder } = extractSentences(sentenceBuffer);
              for (const sentence of sentences) {
                onSentenceRef.current(sentence);
              }
              sentenceBuffer = remainder;
            }

            // Yield to allow UI updates without artificial delay
            await new Promise(resolve => setTimeout(resolve, 0));
          }
        }

        // Emit any remaining text as the final sentence
        if (onSentenceRef.current && sentenceBuffer.trim()) {
          onSentenceRef.current(sentenceBuffer.trim());
          sentenceBuffer = '';
        }

        onCompleteRef.current?.(fullText);
      } catch (error: any) {
        if (error.name === 'AbortError') {
          console.log('[ChatStream] Request aborted');
        } else {
          console.error('[ChatStream] Error:', error.message);
          onErrorRef.current?.(error);
        }
      } finally {
        setIsStreaming(false);
        abortControllerRef.current = null;
      }

      return fullText;
    },
    []
  );

  const abort = useCallback(() => {
    abortControllerRef.current?.abort();
  }, []);

  return {
    isStreaming,
    sendMessage,
    abort,
  };
};

export default useChatStream;
