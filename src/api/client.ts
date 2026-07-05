/**
 * APIクライアント
 * AI Mobile App
 *
 * Backend API client
 */

import axios, { AxiosInstance, AxiosRequestConfig, AxiosResponse } from 'axios';
import { ENV } from '../config/env';

// APIクライアントのインスタンス
const apiClient: AxiosInstance = axios.create({
  baseURL: ENV.API_BASE_URL,
  timeout: __DEV__ ? 10000 : 30000, // 開発時は10秒、本番は30秒
  headers: {
    'Content-Type': 'application/json',
  },
  withCredentials: true, // セッションCookieを送信
});

// リクエストインターセプター
apiClient.interceptors.request.use(
  (config) => {
    // ログ出力（開発時のみ）
    if (__DEV__) {
      console.log(`[API] ${config.method?.toUpperCase()} ${config.url}`);
    }
    return config;
  },
  (error) => {
    console.error('[API] Request Error:', error);
    return Promise.reject(error);
  }
);

// レスポンスインターセプター
apiClient.interceptors.response.use(
  (response: AxiosResponse) => {
    return response;
  },
  (error) => {
    // エラーハンドリング
    if (error.response) {
      const { status, data } = error.response;

      switch (status) {
        case 401:
          // 認証エラー - ログイン画面へリダイレクト
          console.warn('[API] Unauthorized - Session expired');
          // TODO: 認証状態をリセットしてログイン画面へ
          break;
        case 403:
          console.warn('[API] Forbidden');
          break;
        case 404:
          console.warn('[API] Not Found');
          break;
        case 500:
          console.error('[API] Server Error:', data);
          break;
        default:
          console.error('[API] Error:', status, data);
      }
    } else if (error.request) {
      console.error('[API] Network Error - No response received');
    } else {
      console.error('[API] Error:', error.message);
    }

    return Promise.reject(error);
  }
);

// APIリクエストヘルパー
export const api = {
  get: <T>(url: string, config?: AxiosRequestConfig) =>
    apiClient.get<T>(url, config).then((res) => res.data),

  post: <T>(url: string, data?: any, config?: AxiosRequestConfig) =>
    apiClient.post<T>(url, data, config).then((res) => res.data),

  put: <T>(url: string, data?: any, config?: AxiosRequestConfig) =>
    apiClient.put<T>(url, data, config).then((res) => res.data),

  delete: <T>(url: string, config?: AxiosRequestConfig) =>
    apiClient.delete<T>(url, config).then((res) => res.data),

  // FormData用（ファイルアップロード）
  upload: <T>(url: string, formData: FormData, config?: AxiosRequestConfig) =>
    apiClient.post<T>(url, formData, {
      ...config,
      headers: {
        ...config?.headers,
        'Content-Type': 'multipart/form-data',
      },
    }).then((res) => res.data),
};

export default apiClient;
