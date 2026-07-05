/**
 * 認証ストア（Zustand）
 * AI Mobile App
 */

import { create } from 'zustand';
import { User, AuthState, LoginRequest } from '../types/auth';
import authApi from '../api/auth';

interface AuthStore extends AuthState {
  // Actions
  login: (credentials: LoginRequest) => Promise<boolean>;
  logout: () => Promise<void>;
  checkAuth: () => Promise<void>;
  clearError: () => void;
}

export const useAuthStore = create<AuthStore>((set, get) => ({
  // Initial State
  isAuthenticated: false,
  isLoading: true,
  user: null,
  error: null,

  // ログイン
  login: async (credentials: LoginRequest) => {
    set({ isLoading: true, error: null });

    try {
      const response = await authApi.login(credentials);

      if (response.success && response.user) {
        set({
          isAuthenticated: true,
          user: response.user,
          isLoading: false,
          error: null,
        });
        return true;
      } else {
        set({
          isAuthenticated: false,
          user: null,
          isLoading: false,
          error: response.message || 'ログインに失敗しました',
        });
        return false;
      }
    } catch (error: any) {
      set({
        isAuthenticated: false,
        user: null,
        isLoading: false,
        error: error.message || 'ログインエラーが発生しました',
      });
      return false;
    }
  },

  // ログアウト
  logout: async () => {
    set({ isLoading: true });

    try {
      await authApi.logout();
    } catch (error) {
      console.error('Logout error:', error);
    } finally {
      set({
        isAuthenticated: false,
        user: null,
        isLoading: false,
        error: null,
      });
    }
  },

  // 認証状態チェック
  checkAuth: async () => {
    set({ isLoading: true });

    try {
      const session = await authApi.checkSession();

      if (session && session.isLoggedIn) {
        // セッションが有効な場合、ユーザー情報を構築
        set({
          isAuthenticated: true,
          user: {
            id: session.userId!,
            email: session.userEmail!,
            name: session.userEmail!.split('@')[0], // 仮の名前
            isSuperUser: session.isSuperUser || false,
            isBusinessUser: session.isBusinessUser || false,
            tenantId: session.tenantId,
            businessIds: session.businessIds,
          },
          isLoading: false,
          error: null,
        });
      } else {
        set({
          isAuthenticated: false,
          user: null,
          isLoading: false,
          error: null,
        });
      }
    } catch (error) {
      console.error('Check auth error:', error);
      set({
        isAuthenticated: false,
        user: null,
        isLoading: false,
        error: null,
      });
    }
  },

  // エラークリア
  clearError: () => {
    set({ error: null });
  },
}));

export default useAuthStore;
