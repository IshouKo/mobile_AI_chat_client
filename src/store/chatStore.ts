/**
 * Chat Store (Zustand)
 * AI Mobile App
 */

import { create } from 'zustand';
import chatApi, { Message } from '../api/chat';

interface ChatState {
  // State
  messages: Message[];
  conversationId: string | null;
  avatarId: number | null;
  isLoading: boolean;
  isStreaming: boolean;
  error: string | null;
  currentStreamedText: string;

  // Actions
  setAvatarId: (avatarId: number) => void;
  initConversation: (avatarId: number) => Promise<string | null>;
  loadHistory: (conversationId: string) => Promise<void>;
  addUserMessage: (text: string) => void;
  addAIMessage: (text: string) => void;
  appendToCurrentStream: (chunk: string) => void;
  finalizeStream: () => void;
  setIsStreaming: (isStreaming: boolean) => void;
  setIsLoading: (isLoading: boolean) => void;
  setError: (error: string | null) => void;
  clearMessages: () => void;
  saveMessage: (text: string, sender: 'user' | 'ai') => Promise<void>;
}

export const useChatStore = create<ChatState>((set, get) => ({
  // Initial State
  messages: [],
  conversationId: null,
  avatarId: null,
  isLoading: false,
  isStreaming: false,
  error: null,
  currentStreamedText: '',

  // Set avatar ID
  setAvatarId: (avatarId: number) => {
    set({ avatarId });
  },

  // Initialize conversation
  initConversation: async (avatarId: number) => {
    set({ isLoading: true, error: null, avatarId, messages: [] });

    try {
      const response = await chatApi.createConversation(avatarId);

      if (response.success && response.conversationId) {
        set({
          conversationId: response.conversationId,
          isLoading: false,
        });
        return response.conversationId;
      } else {
        // Server conversation failed, but we can still chat locally
        console.warn('[ChatStore] Server conversation creation failed, continuing without persistence');
        set({
          conversationId: null,
          isLoading: false,
          error: null, // Don't show error to user
        });
        return null;
      }
    } catch (error: any) {
      // Server error, but we can still chat locally
      console.warn('[ChatStore] Server error, continuing without persistence:', error.message);
      set({
        conversationId: null,
        isLoading: false,
        error: null, // Don't show error to user
      });
      return null;
    }
  },

  // Load conversation history
  loadHistory: async (conversationId: string) => {
    set({ isLoading: true });

    try {
      const messages = await chatApi.getConversationHistory(conversationId);
      set({
        messages,
        conversationId,
        isLoading: false,
      });
    } catch (error: any) {
      set({
        error: error.message || 'Failed to load history',
        isLoading: false,
      });
    }
  },

  // Add user message to state
  addUserMessage: (text: string) => {
    const newMessage: Message = {
      text,
      sender: 'user',
      timestamp: new Date().toISOString(),
    };
    set((state) => ({
      messages: [...state.messages, newMessage],
    }));
  },

  // Add AI message to state
  addAIMessage: (text: string) => {
    const newMessage: Message = {
      text,
      sender: 'ai',
      timestamp: new Date().toISOString(),
    };
    set((state) => ({
      messages: [...state.messages, newMessage],
    }));
  },

  // Append to current streaming message
  appendToCurrentStream: (chunk: string) => {
    set((state) => ({
      currentStreamedText: state.currentStreamedText + chunk,
    }));
  },

  // Finalize streaming and add as AI message
  finalizeStream: () => {
    const { currentStreamedText, conversationId } = get();
    if (currentStreamedText) {
      const newMessage: Message = {
        text: currentStreamedText,
        sender: 'ai',
        timestamp: new Date().toISOString(),
      };
      set((state) => ({
        messages: [...state.messages, newMessage],
        currentStreamedText: '',
        isStreaming: false,
      }));

      // Save to server
      if (conversationId) {
        chatApi.addMessage(conversationId, currentStreamedText, 'ai');
      }
    }
  },

  // Set streaming state
  setIsStreaming: (isStreaming: boolean) => {
    set({ isStreaming });
    if (isStreaming) {
      set({ currentStreamedText: '' });
    }
  },

  // Set loading state
  setIsLoading: (isLoading: boolean) => {
    set({ isLoading });
  },

  // Set error
  setError: (error: string | null) => {
    set({ error });
  },

  // Clear messages
  clearMessages: () => {
    set({
      messages: [],
      conversationId: null,
      currentStreamedText: '',
      error: null,
    });
  },

  // Save message to server
  saveMessage: async (text: string, sender: 'user' | 'ai') => {
    const { conversationId } = get();
    if (conversationId) {
      await chatApi.addMessage(conversationId, text, sender);
    }
  },
}));

export default useChatStore;
