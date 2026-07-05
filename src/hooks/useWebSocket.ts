/**
 * WebSocket Hook for Real-time Chat
 * AI Mobile App
 */

import { useRef, useCallback, useEffect, useState } from 'react';
import { ENV } from '../config/env';

interface WebSocketMessage {
  type: 'content' | 'done' | 'error';
  content?: string;
}

interface UseWebSocketOptions {
  onMessage?: (message: WebSocketMessage) => void;
  onOpen?: () => void;
  onClose?: () => void;
  onError?: (error: Event) => void;
}

export const useWebSocket = (options: UseWebSocketOptions = {}) => {
  const wsRef = useRef<WebSocket | null>(null);
  const [isConnected, setIsConnected] = useState(false);
  const [isConnecting, setIsConnecting] = useState(false);
  const messageQueueRef = useRef<WebSocketMessage[]>([]);
  const resolveNextMessageRef = useRef<(() => void) | null>(null);

  const connect = useCallback(() => {
    if (wsRef.current?.readyState === WebSocket.OPEN) {
      return;
    }

    setIsConnecting(true);

    const wsUrl = ENV.WS_URL + '/ws';
    console.log('[WebSocket] Connecting to:', wsUrl);

    const ws = new WebSocket(wsUrl);

    ws.onopen = () => {
      console.log('[WebSocket] Connected');
      setIsConnected(true);
      setIsConnecting(false);
      options.onOpen?.();
    };

    ws.onmessage = (event) => {
      try {
        const data = JSON.parse(event.data) as WebSocketMessage;
        messageQueueRef.current.push(data);

        // Resolve any waiting promise
        if (resolveNextMessageRef.current) {
          resolveNextMessageRef.current();
          resolveNextMessageRef.current = null;
        }

        options.onMessage?.(data);
      } catch (error) {
        console.error('[WebSocket] Failed to parse message:', error);
      }
    };

    ws.onclose = () => {
      console.log('[WebSocket] Disconnected');
      setIsConnected(false);
      setIsConnecting(false);
      wsRef.current = null;
      options.onClose?.();
    };

    ws.onerror = (error) => {
      console.error('[WebSocket] Error:', error);
      setIsConnecting(false);
      options.onError?.(error);
    };

    wsRef.current = ws;
  }, [options]);

  const disconnect = useCallback(() => {
    if (wsRef.current) {
      wsRef.current.close();
      wsRef.current = null;
    }
  }, []);

  const sendMessage = useCallback((message: object) => {
    if (wsRef.current?.readyState === WebSocket.OPEN) {
      wsRef.current.send(JSON.stringify(message));
      return true;
    }
    console.warn('[WebSocket] Cannot send - not connected');
    return false;
  }, []);

  // Async generator for streaming responses
  const messageGenerator = useCallback(
    async function* (signal?: AbortSignal): AsyncGenerator<WebSocketMessage> {
      while (true) {
        if (signal?.aborted) break;

        if (messageQueueRef.current.length === 0) {
          // Wait for new messages
          await new Promise<void>((resolve) => {
            resolveNextMessageRef.current = resolve;
          });
        }

        const nextMessage = messageQueueRef.current.shift();
        if (!nextMessage || nextMessage.type === 'done') {
          break;
        }
        if (nextMessage.type === 'error') {
          throw new Error(nextMessage.content || 'WebSocket error');
        }
        yield nextMessage;
      }
    },
    []
  );

  const clearMessageQueue = useCallback(() => {
    messageQueueRef.current = [];
  }, []);

  // Cleanup on unmount
  useEffect(() => {
    return () => {
      disconnect();
    };
  }, [disconnect]);

  return {
    isConnected,
    isConnecting,
    connect,
    disconnect,
    sendMessage,
    messageGenerator,
    clearMessageQueue,
  };
};

export default useWebSocket;
