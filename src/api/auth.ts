/**
 * 認証API
 * AI Mobile App
 *
 * Authentication API
 */

import { api } from './client';
import {
  LoginRequest,
  LoginResponse,
  User,
  Session,
  RegisterRequest,
} from '../types/auth';

// 認証APIエンドポイント
const AUTH_ENDPOINTS = {
  LOGIN: '/login',
  LOGOUT: '/logout',
  CHECK_SESSION: '/api/auth/check-session',
  IS_LOGGED_IN: '/api/auth/user/is-logged-in',
  USER_PERMISSIONS: '/api/auth/user/permissions',
  REGISTER: '/register',
};

/**
 * ログイン
 */
export const login = async (credentials: LoginRequest): Promise<LoginResponse> => {
  try {
    const response = await api.post<any>(AUTH_ENDPOINTS.LOGIN, credentials);

    // Backend returns { status: 'success' }, transform to expected format
    if (response.status === 'success') {
      // Fetch user info after successful login
      const session = await checkSession();
      if (session && session.isLoggedIn) {
        return {
          success: true,
          user: {
            id: session.userId!,
            email: session.userEmail!,
            name: session.userEmail!.split('@')[0],
            isSuperUser: session.isSuperUser || false,
            isBusinessUser: session.isBusinessUser || false,
          },
          message: response.message,
        };
      }
    }

    return {
      success: false,
      message: response.message || 'ログインに失敗しました',
    };
  } catch (error: any) {
    console.error('[AuthAPI] Login failed:', error);
    return {
      success: false,
      message: error.response?.data?.message || error.response?.data?.error || 'ログインに失敗しました',
    };
  }
};

/**
 * ログアウト
 */
export const logout = async (): Promise<boolean> => {
  try {
    await api.post(AUTH_ENDPOINTS.LOGOUT);
    return true;
  } catch (error) {
    console.error('[AuthAPI] Logout failed:', error);
    return false;
  }
};

/**
 * セッション確認
 */
export const checkSession = async (): Promise<Session | null> => {
  try {
    const response = await api.get<{
      authenticated: boolean;
      user?: User;
    }>(AUTH_ENDPOINTS.CHECK_SESSION);

    if (response.authenticated && response.user) {
      return {
        isLoggedIn: true,
        userId: response.user.id,
        userEmail: response.user.email,
        isSuperUser: response.user.isSuperUser,
        isBusinessUser: response.user.isBusinessUser,
      };
    }
    return { isLoggedIn: false };
  } catch (error: any) {
    // Handle 404 and other errors gracefully - treat as not logged in
    if (error.response?.status === 404) {
      console.warn('[AuthAPI] Check session endpoint not found (404) - treating as not logged in');
      return { isLoggedIn: false };
    }
    console.error('[AuthAPI] Check session failed:', error);
    return { isLoggedIn: false };
  }
};

/**
 * ログイン状態確認
 */
export const isLoggedIn = async (): Promise<boolean> => {
  try {
    const response = await api.get<{ isLoggedIn: boolean }>(AUTH_ENDPOINTS.IS_LOGGED_IN);
    return response.isLoggedIn;
  } catch (error) {
    console.error('[AuthAPI] Is logged in check failed:', error);
    return false;
  }
};

/**
 * ユーザー権限取得
 */
export const getUserPermissions = async (): Promise<any> => {
  try {
    const response = await api.get(AUTH_ENDPOINTS.USER_PERMISSIONS);
    return response;
  } catch (error) {
    console.error('[AuthAPI] Get permissions failed:', error);
    return null;
  }
};

/**
 * ユーザー登録
 */
export const register = async (data: RegisterRequest): Promise<LoginResponse> => {
  try {
    const response = await api.post<any>(AUTH_ENDPOINTS.REGISTER, data);
    // サーバーは { status: 'success', message: '...' } 形式で返す場合がある
    if (response.status === 'success' || response.message?.includes('successfully')) {
      return {
        success: true,
        message: response.message,
      };
    }
    return {
      success: response.success ?? true,
      message: response.message,
    };
  } catch (error: any) {
    const errorMsg = error.response?.data?.message || error.response?.data?.error || '登録に失敗しました';
    // サーバーが例外を投げても成功メッセージの場合がある
    if (errorMsg.includes('successfully')) {
      return { success: true, message: errorMsg };
    }
    console.error('[AuthAPI] Register failed:', error);
    return {
      success: false,
      message: errorMsg,
    };
  }
};

export default {
  login,
  logout,
  checkSession,
  isLoggedIn,
  getUserPermissions,
  register,
};
