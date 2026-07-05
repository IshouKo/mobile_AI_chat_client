/**
 * WebView画面コンポーネント
 * Webアプリのページをネイティブアプリ内に表示する再利用可能なコンポーネント
 */

import React, { useRef, useCallback, useState } from 'react';
import {
  View,
  StyleSheet,
  ActivityIndicator,
  BackHandler,
  Platform,
} from 'react-native';
import { WebView, type WebViewNavigation } from 'react-native-webview';
import { useFocusEffect, useNavigation } from '@react-navigation/native';
import { ENV } from '../config/env';
import { useAuthStore } from '../store/authStore';
import { fetchBusinessChatSettings } from '../api/business';

interface WebViewScreenProps {
  path: string;
}

/**
 * Parse chatroom URL params from /v2/room/?business-id=xxx&avatar-id=yyy
 */
function parseChatroomParams(url: string): {
  businessId: string;
  avatarId: string;
  businessName?: string;
} | null {
  try {
    const parsed = new URL(url);
    const pathname = parsed.pathname;
    if (!pathname.includes('/v2/room')) return null;

    const businessId = parsed.searchParams.get('business-id');
    const avatarId = parsed.searchParams.get('avatar-id');
    if (!businessId) return null;

    return {
      businessId,
      avatarId: avatarId || '',
      businessName: parsed.searchParams.get('business-name') || undefined,
    };
  } catch {
    return null;
  }
}

const WebViewScreen: React.FC<WebViewScreenProps> = ({ path }) => {
  const webViewRef = useRef<WebView>(null);
  const [canGoBack, setCanGoBack] = useState(false);
  const [isLoading, setIsLoading] = useState(true);
  const logout = useAuthStore((s) => s.logout);
  const navigation = useNavigation<any>();

  const baseUrl = ENV.API_BASE_URL;
  const fullUrl = `${baseUrl}${path}`;

  // Navigate to native ChatScreen with business settings
  const openNativeChatroom = useCallback(
    async (businessId: string, avatarIdParam: string) => {
      console.log(
        '[WebViewScreen] Opening native chatroom:',
        businessId,
        avatarIdParam,
      );

      // Fetch all business chat settings (avatar, prompts, voice settings)
      const settings = await fetchBusinessChatSettings(
        businessId,
        avatarIdParam,
      );

      console.log('[WebViewScreen] Business settings loaded:', {
        avatarName: settings.avatarName,
        gender: settings.avatarGender,
        temperature: settings.temperature,
        voiceSpeed: settings.voiceSpeed,
        hasSystemPrompt: !!settings.systemPrompt,
        hasGreeting: !!settings.greeting,
      });

      // Navigate to the native ChatScreen via the AvatarTab stack
      navigation.navigate('AvatarTab', {
        screen: 'Chat',
        params: {
          avatarId: -1,
          avatarName: settings.avatarName,
          avatarImageUrl: settings.avatarImageUrl,
          avatarGender: settings.avatarGender,
          businessId: settings.businessId,
          temperature: settings.temperature,
          voiceSpeed: settings.voiceSpeed,
          systemPrompt: settings.systemPrompt,
          greeting: settings.greeting,
        },
      });
    },
    [navigation],
  );

  // Check if a URL is a chatroom link and handle it natively
  const handleChatroomUrl = useCallback(
    (url: string): boolean => {
      const params = parseChatroomParams(url);
      if (params) {
        openNativeChatroom(params.businessId, params.avatarId);
        return true; // Handled
      }
      return false; // Not a chatroom URL
    },
    [openNativeChatroom],
  );

  // Android hardware back button navigates within WebView history
  useFocusEffect(
    useCallback(() => {
      if (Platform.OS !== 'android') return;

      const onBackPress = () => {
        if (canGoBack && webViewRef.current) {
          webViewRef.current.goBack();
          return true;
        }
        return false;
      };

      const subscription = BackHandler.addEventListener(
        'hardwareBackPress',
        onBackPress,
      );

      return () => subscription.remove();
    }, [canGoBack]),
  );

  // Block navigation to external domains and detect login redirect
  const handleNavigationStateChange = useCallback(
    (navState: WebViewNavigation) => {
      setCanGoBack(navState.canGoBack);

      if (navState.url.includes('/login')) {
        console.log(
          '[WebViewScreen] Detected redirect to /login — session expired',
        );
        logout();
      }
    },
    [logout],
  );

  // Block requests to external domains; intercept chatroom URLs
  const handleShouldStartLoadWithRequest = useCallback(
    (request: { url: string }) => {
      const url = request.url;

      // Intercept chatroom URLs → open native ChatScreen
      if (url.includes('/v2/room')) {
        if (handleChatroomUrl(url)) {
          return false; // Block WebView navigation
        }
      }

      // Allow the base domain
      if (url.startsWith(baseUrl)) {
        return true;
      }

      // Allow about:blank, data: URIs, etc.
      if (
        url.startsWith('about:') ||
        url.startsWith('data:') ||
        url.startsWith('blob:')
      ) {
        return true;
      }

      console.log('[WebViewScreen] Blocked external navigation:', url);
      return false;
    },
    [baseUrl, handleChatroomUrl],
  );

  // Intercept target="_blank" links — check for chatroom, else load in-place
  const handleOpenWindow = useCallback(
    (event: { nativeEvent: { targetUrl: string } }) => {
      const targetUrl = event.nativeEvent.targetUrl;

      // Check if it's a chatroom link
      if (handleChatroomUrl(targetUrl)) {
        return; // Handled natively
      }

      // Otherwise load in the same WebView
      if (targetUrl.startsWith(baseUrl)) {
        webViewRef.current?.injectJavaScript(
          `window.location.href = ${JSON.stringify(targetUrl)}; true;`,
        );
      }
    },
    [baseUrl, handleChatroomUrl],
  );

  return (
    <View style={styles.container}>
      <WebView
        ref={webViewRef}
        source={{ uri: fullUrl }}
        style={styles.webview}
        sharedCookiesEnabled={true}
        thirdPartyCookiesEnabled={true}
        pullToRefreshEnabled={true}
        setSupportMultipleWindows={true}
        onOpenWindow={handleOpenWindow}
        onNavigationStateChange={handleNavigationStateChange}
        onShouldStartLoadWithRequest={handleShouldStartLoadWithRequest}
        onLoadStart={() => setIsLoading(true)}
        onLoadEnd={() => setIsLoading(false)}
        javaScriptEnabled={true}
        domStorageEnabled={true}
        startInLoadingState={false}
        allowsBackForwardNavigationGestures={true}
      />
      {isLoading && (
        <View style={styles.loadingOverlay}>
          <ActivityIndicator size="large" color="#8E44AD" />
        </View>
      )}
    </View>
  );
};

const styles = StyleSheet.create({
  container: {
    flex: 1,
  },
  webview: {
    flex: 1,
  },
  loadingOverlay: {
    ...StyleSheet.absoluteFillObject,
    justifyContent: 'center',
    alignItems: 'center',
    backgroundColor: 'rgba(255, 255, 255, 0.8)',
  },
});

export default WebViewScreen;
