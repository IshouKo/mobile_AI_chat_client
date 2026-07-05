/**
 * アプリナビゲーション
 * AI Mobile App
 */

import React, { useEffect } from 'react';
import { NavigationContainer, getFocusedRouteNameFromRoute } from '@react-navigation/native';
import { createNativeStackNavigator } from '@react-navigation/native-stack';
import { createBottomTabNavigator } from '@react-navigation/bottom-tabs';
import { ActivityIndicator, View, StyleSheet } from 'react-native';
import { Ionicons } from '@expo/vector-icons';
import type { RouteProp } from '@react-navigation/native';

import { useAuthStore } from '../store/authStore';

// Screens
import LoginScreen from '../screens/LoginScreen';
import RegisterScreen from '../screens/RegisterScreen';
import HomeScreen from '../screens/HomeScreen';
import ChatScreen from '../screens/ChatScreen';
import CreateAvatarScreen from '../screens/CreateAvatarScreen';
import MoreScreen from '../screens/MoreScreen';

// WebView Screens
import WebHomeScreen from '../screens/webview/WebHomeScreen';
import WebDashboardScreen from '../screens/webview/WebDashboardScreen';
import WebTenantAdminScreen from '../screens/webview/WebTenantAdminScreen';
import WebSystemAdminScreen from '../screens/webview/WebSystemAdminScreen';
import WebBusinessManagementScreen from '../screens/webview/WebBusinessManagementScreen';

// --- Type definitions ---

// Root stack wraps Login and MainTabs
export type RootStackParamList = {
  Login: undefined;
  Register: undefined;
  MainTabs: undefined;
};

// Avatar tab stack (existing screens)
export type AvatarStackParamList = {
  AvatarList: undefined;
  Chat: {
    avatarId: number;
    avatarName?: string;
    avatarImageUrl?: string;
    avatarGender?: 'male' | 'female';
    businessId?: string;
    temperature?: number;
    voiceSpeed?: number;
    systemPrompt?: string;
    greeting?: string;
  };
  CreateAvatar: undefined;
};

// More tab stack (admin WebView pages)
export type MoreStackParamList = {
  MoreMenu: undefined;
  WebTenantAdmin: undefined;
  WebSystemAdmin: undefined;
  WebBusinessManagement: undefined;
};

// Tab navigator param list
export type MainTabParamList = {
  AvatarTab: undefined;
  WebHomeTab: undefined;
  DashboardTab: undefined;
  MoreTab: undefined;
};

// --- Navigators ---

const RootStack = createNativeStackNavigator<RootStackParamList>();
const AvatarStack = createNativeStackNavigator<AvatarStackParamList>();
const MoreStack = createNativeStackNavigator<MoreStackParamList>();
const Tab = createBottomTabNavigator<MainTabParamList>();

// Avatar tab stack navigator
const AvatarStackNavigator: React.FC = () => (
  <AvatarStack.Navigator screenOptions={{ headerShown: false }}>
    <AvatarStack.Screen name="AvatarList" component={HomeScreen} />
    <AvatarStack.Screen
      name="Chat"
      component={ChatScreen}
      options={{ animation: 'slide_from_right' }}
    />
    <AvatarStack.Screen
      name="CreateAvatar"
      component={CreateAvatarScreen}
      options={{ animation: 'slide_from_right' }}
    />
  </AvatarStack.Navigator>
);

// More tab stack navigator
const MoreStackNavigator: React.FC = () => (
  <MoreStack.Navigator
    screenOptions={{
      headerShown: true,
      headerBackTitle: '戻る',
      headerTintColor: '#8E44AD',
      headerStyle: { backgroundColor: '#F3F4F6' },
      headerShadowVisible: false,
    }}
  >
    <MoreStack.Screen
      name="MoreMenu"
      component={MoreScreen}
      options={{ headerShown: false }}
    />
    <MoreStack.Screen
      name="WebTenantAdmin"
      component={WebTenantAdminScreen}
      options={{ title: 'テナント管理' }}
    />
    <MoreStack.Screen
      name="WebSystemAdmin"
      component={WebSystemAdminScreen}
      options={{ title: 'システム管理' }}
    />
    <MoreStack.Screen
      name="WebBusinessManagement"
      component={WebBusinessManagementScreen}
      options={{ title: 'ビジネス管理' }}
    />
  </MoreStack.Navigator>
);

// Bottom tab navigator
const MainTabNavigator: React.FC = () => (
  <Tab.Navigator
    screenOptions={{
      headerShown: false,
      tabBarActiveTintColor: '#8E44AD',
      tabBarInactiveTintColor: '#9CA3AF',
      tabBarStyle: {
        backgroundColor: '#FFFFFF',
        borderTopColor: '#E5E7EB',
      },
    }}
  >
    <Tab.Screen
      name="AvatarTab"
      component={AvatarStackNavigator}
      options={({ route }: { route: RouteProp<MainTabParamList, 'AvatarTab'> }) => {
        const focusedRoute = getFocusedRouteNameFromRoute(route);
        const hideTabBar = focusedRoute === 'Chat';
        return {
          tabBarLabel: 'アバター',
          tabBarIcon: ({ color, size }: { color: string; size: number }) => (
            <Ionicons name="chatbubbles-outline" size={size} color={color} />
          ),
          tabBarStyle: hideTabBar
            ? { display: 'none' as const }
            : { backgroundColor: '#FFFFFF', borderTopColor: '#E5E7EB' },
        };
      }}
    />
    <Tab.Screen
      name="WebHomeTab"
      component={WebHomeScreen}
      options={{
        tabBarLabel: 'ホーム',
        tabBarIcon: ({ color, size }) => (
          <Ionicons name="home-outline" size={size} color={color} />
        ),
      }}
    />
    <Tab.Screen
      name="DashboardTab"
      component={WebDashboardScreen}
      options={{
        tabBarLabel: 'ダッシュボード',
        tabBarIcon: ({ color, size }) => (
          <Ionicons name="bar-chart-outline" size={size} color={color} />
        ),
      }}
    />
    <Tab.Screen
      name="MoreTab"
      component={MoreStackNavigator}
      options={{
        tabBarLabel: 'その他',
        tabBarIcon: ({ color, size }) => (
          <Ionicons name="ellipsis-horizontal" size={size} color={color} />
        ),
      }}
    />
  </Tab.Navigator>
);

// ローディング画面
const LoadingScreen: React.FC = () => (
  <View style={styles.loadingContainer}>
    <ActivityIndicator size="large" color="#8E44AD" />
  </View>
);

// メインナビゲーター
const AppNavigator: React.FC = () => {
  const { isAuthenticated, isLoading, checkAuth } = useAuthStore();

  useEffect(() => {
    // アプリ起動時に認証状態をチェック
    checkAuth();
  }, []);

  // ローディング中
  if (isLoading) {
    return <LoadingScreen />;
  }

  return (
    <NavigationContainer>
      <RootStack.Navigator
        screenOptions={{
          headerShown: false,
          contentStyle: { backgroundColor: '#F3F4F6' },
        }}
      >
        {isAuthenticated ? (
          <RootStack.Screen name="MainTabs" component={MainTabNavigator} />
        ) : (
          <>
            <RootStack.Screen
              name="Login"
              component={LoginScreen}
              options={{
                animationTypeForReplace: 'pop',
              }}
            />
            <RootStack.Screen
              name="Register"
              component={RegisterScreen}
              options={{
                animation: 'slide_from_right',
              }}
            />
          </>
        )}
      </RootStack.Navigator>
    </NavigationContainer>
  );
};

const styles = StyleSheet.create({
  loadingContainer: {
    flex: 1,
    justifyContent: 'center',
    alignItems: 'center',
    backgroundColor: '#2C3E50',
  },
});

export default AppNavigator;
