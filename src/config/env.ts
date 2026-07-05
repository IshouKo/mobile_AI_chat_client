/**
 * Environment configuration
 * AI Mobile App
 *
 * Set EXPO_PUBLIC_API_BASE_URL for your backend, for example:
 *   EXPO_PUBLIC_API_BASE_URL=https://api.example.com
 */

type Environment = 'development' | 'staging' | 'production';

const getEnvironment = (): Environment => {
  // @ts-ignore - process.env may not be available in all contexts
  if (typeof process !== 'undefined' && process.env?.APP_ENV === 'staging') {
    return 'staging';
  }
  if (__DEV__) {
    return 'development';
  }
  return 'production';
};

const readEnv = (key: string): string | undefined => {
  // @ts-ignore - process.env may not be available in all contexts
  const value = typeof process !== 'undefined' ? process.env?.[key] : undefined;
  return value && value.trim() ? value.trim() : undefined;
};

const stripTrailingSlash = (url: string): string => url.replace(/\/+$/, '');

const DEFAULT_API_BASE_URL = 'https://api.example.com';
const DEFAULT_WS_URL = 'wss://api.example.com';

export function getApiBaseUrl(): string {
  return stripTrailingSlash(readEnv('EXPO_PUBLIC_API_BASE_URL') || DEFAULT_API_BASE_URL);
}

export function getWsUrl(): string {
  const configured = readEnv('EXPO_PUBLIC_WS_URL');
  if (configured) return stripTrailingSlash(configured);
  return getApiBaseUrl().replace(/^http/, 'ws') || DEFAULT_WS_URL;
}

export function getAvatarServerUrl(): string {
  return stripTrailingSlash(readEnv('EXPO_PUBLIC_AVATAR_SERVER_URL') || getApiBaseUrl());
}

export function getTenantId(): string {
  return readEnv('EXPO_PUBLIC_TENANT_ID') || 'default';
}

export const ENV = {
  get API_BASE_URL() {
    return getApiBaseUrl();
  },
  get WS_URL() {
    return getWsUrl();
  },
  get AVATAR_SERVER_URL() {
    return getAvatarServerUrl();
  },
  get TENANT_ID() {
    return getTenantId();
  },
};

export const ENVIRONMENT = getEnvironment();

export const APP_INFO = {
  name: 'AI Mobile',
  version: '1.0.0',
  buildNumber: '1',
};
