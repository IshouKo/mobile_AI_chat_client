/**
 * Chat API
 * AI Mobile App
 */

import { api } from './client';

export interface Message {
  id?: number;
  text: string;
  sender: 'user' | 'ai';
  timestamp?: string;
}

export interface Conversation {
  id: string;
  avatarId: number;
  createdAt: string;
  messages: Message[];
}

export interface CreateConversationResponse {
  success: boolean;
  conversationId: string;
  message?: string;
}

export interface AddMessageResponse {
  success: boolean;
  messageId: number;
  message?: string;
}

export interface ConversationHistoryResponse {
  success: boolean;
  messages: Array<{
    id: number;
    message: string;
    sender: string;
    created_at: string;
  }>;
}

/**
 * Create a new conversation
 */
export const createConversation = async (
  avatarId: number,
  businessId?: string
): Promise<CreateConversationResponse> => {
  try {
    const response = await api.post<CreateConversationResponse>(
      '/create-business-conversation',
      {
        avatar_id: avatarId,
        business_id: businessId,
      }
    );
    return response;
  } catch (error: any) {
    console.error('[ChatAPI] Create conversation failed:', error);
    return {
      success: false,
      conversationId: '',
      message: error.message || 'Failed to create conversation',
    };
  }
};

/**
 * Add a message to conversation
 */
export const addMessage = async (
  conversationId: string,
  message: string,
  sender: 'user' | 'ai',
  businessId?: string
): Promise<AddMessageResponse> => {
  try {
    const response = await api.post<AddMessageResponse>(
      '/add-business-message',
      {
        conversation_id: conversationId,
        message,
        sender,
        business_id: businessId,
      }
    );
    return response;
  } catch (error: any) {
    console.error('[ChatAPI] Add message failed:', error);
    return {
      success: false,
      messageId: 0,
      message: error.message || 'Failed to add message',
    };
  }
};

/**
 * Get conversation history
 */
export const getConversationHistory = async (
  conversationId: string
): Promise<Message[]> => {
  try {
    const response = await api.get<ConversationHistoryResponse>(
      `/get-business-conversation/${conversationId}`
    );

    if (response.success && response.messages) {
      return response.messages.map((msg) => ({
        id: msg.id,
        text: msg.message,
        sender: msg.sender as 'user' | 'ai',
        timestamp: msg.created_at,
      }));
    }
    return [];
  } catch (error: any) {
    console.error('[ChatAPI] Get conversation history failed:', error);
    return [];
  }
};

/**
 * Get AI settings for avatar
 */
export const getAISettings = async (businessId: string): Promise<any> => {
  try {
    const response = await api.get(`/list-ai-settings/?businessId=${businessId}`);
    return response;
  } catch (error: any) {
    console.error('[ChatAPI] Get AI settings failed:', error);
    return null;
  }
};

export default {
  createConversation,
  addMessage,
  getConversationHistory,
  getAISettings,
};
