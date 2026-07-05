/**
 * 認証関連の型定義
 * AI Mobile App
 */

// ユーザー情報
export interface User {
  id: number;
  email: string;
  name: string;
  isSuperUser: boolean;
  isBusinessUser: boolean;
  tenantId?: string;
  businessIds?: number[];
}

// ログインリクエスト
export interface LoginRequest {
  email: string;
  password: string;
}

// ログインレスポンス
export interface LoginResponse {
  success: boolean;
  message?: string;
  user?: User;
  sessionId?: string;
}

// セッション情報
export interface Session {
  isLoggedIn: boolean;
  userId?: number;
  userEmail?: string;
  tenantId?: string;
  isSuperUser?: boolean;
  isBusinessUser?: boolean;
  businessIds?: number[];
}

// 認証状態
export interface AuthState {
  isAuthenticated: boolean;
  isLoading: boolean;
  user: User | null;
  error: string | null;
}

// Google OAuth認証
export interface GoogleAuthRequest {
  idToken: string;
  accessToken?: string;
}

// 登録リクエスト
export interface RegisterRequest {
  email: string;
  password: string;
  name: string;
  tenantId?: string;
}
