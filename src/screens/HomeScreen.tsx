/**
 * ホーム画面
 * AI Mobile App
 *
 * アバター一覧を表示し、対話画面へ遷移
 */

import React, { useCallback } from 'react';
import {
  View,
  Text,
  StyleSheet,
  FlatList,
  TouchableOpacity,
  Image,
  ActivityIndicator,
  RefreshControl,
} from 'react-native';
import { useFocusEffect } from '@react-navigation/native';
import { useAuthStore } from '../store/authStore';
import { useAvatarStore } from '../store/avatarStore';
import { Avatar } from '../types/avatar';

interface Props {
  navigation: any;
}

const HomeScreen: React.FC<Props> = ({ navigation }) => {
  const { user, logout } = useAuthStore();
  const { avatars, isLoading, fetchAvatars, selectAvatar } = useAvatarStore();

  console.log('[HomeScreen] Rendering, avatars:', avatars?.length, 'isLoading:', isLoading);

  // Re-fetch avatars every time the screen gains focus
  useFocusEffect(
    useCallback(() => {
      console.log('[HomeScreen] Screen focused, fetching avatars');
      fetchAvatars();
    }, [])
  );

  const handleAvatarPress = (avatar: Avatar) => {
    selectAvatar(avatar);
    navigation.navigate('Chat', { avatarId: avatar.id });
  };

  const handleLogout = async () => {
    await logout();
  };

  const renderAvatarCard = ({ item }: { item: Avatar }) => (
    <TouchableOpacity
      style={styles.avatarCard}
      onPress={() => handleAvatarPress(item)}
      activeOpacity={0.8}
    >
      <Image
        source={{ uri: item.avatar_image_url || 'https://via.placeholder.com/100' }}
        style={styles.avatarImage}
      />
      <View style={styles.avatarInfo}>
        <Text style={styles.avatarName}>{item.name}</Text>
        <Text style={styles.avatarDescription} numberOfLines={2}>
          {item.description || 'AIアバターと対話しよう'}
        </Text>
        <View style={styles.statusBadge}>
          <View
            style={[
              styles.statusDot,
              { backgroundColor: item.status === 'completed' ? '#10B981' : '#F59E0B' },
            ]}
          />
          <Text style={styles.statusText}>
            {item.status === 'completed' ? '利用可能' : '準備中'}
          </Text>
        </View>
      </View>
      <Text style={styles.chevron}>›</Text>
    </TouchableOpacity>
  );

  const renderEmptyState = () => (
    <View style={styles.emptyState}>
      <Text style={styles.emptyIcon}>🤖</Text>
      <Text style={styles.emptyTitle}>アバターがありません</Text>
      <Text style={styles.emptyDescription}>
        新しいアバターを作成して、AIとの対話を始めましょう
      </Text>
      <TouchableOpacity
        style={styles.createButton}
        onPress={() => navigation.navigate('CreateAvatar')}
      >
        <Text style={styles.createButtonText}>アバターを作成</Text>
      </TouchableOpacity>

      <TouchableOpacity
        style={styles.createButton}
        onPress={() => navigation.navigate('Chat', { avatarId: 1 })}
      >
        <Text style={styles.createButtonText}>Chatscreen</Text>
      </TouchableOpacity>


    </View>
  );

  return (
    <View style={styles.container}>
      {/* ヘッダー */}
      <View style={styles.header}>
        <View>
          <Text style={styles.greeting}>こんにちは 👋</Text>
          <Text style={styles.userName}>{user?.name || user?.email}</Text>
        </View>
        <TouchableOpacity onPress={handleLogout} style={styles.logoutButton}>
          <Text style={styles.logoutText}>ログアウト</Text>
        </TouchableOpacity>
      </View>

      {/* アバター一覧 */}
      <View style={styles.content}>
        <Text style={styles.sectionTitle}>あなたのアバター</Text>

        {isLoading && avatars.length === 0 ? (
          <View style={styles.loadingContainer}>
            <ActivityIndicator size="large" color="#8E44AD" />
            <Text style={styles.loadingText}>読み込み中...</Text>
          </View>
        ) : (
          <FlatList
            data={avatars}
            renderItem={renderAvatarCard}
            keyExtractor={(item) => item.id.toString()}
            contentContainerStyle={styles.listContent}
            showsVerticalScrollIndicator={false}
            ListEmptyComponent={renderEmptyState}
            refreshControl={
              <RefreshControl
                refreshing={isLoading}
                onRefresh={fetchAvatars}
                tintColor="#8E44AD"
              />
            }
          />
        )}
      </View>

      {/* FAB - アバター作成ボタン */}
      {avatars.length > 0 && (
        <TouchableOpacity
          style={styles.fab}
          onPress={() => navigation.navigate('CreateAvatar')}
        >
          <Text style={styles.fabIcon}>+</Text>
        </TouchableOpacity>
      )}
    </View>
  );
};

const styles = StyleSheet.create({
  container: {
    flex: 1,
    backgroundColor: '#F3F4F6',
  },
  header: {
    backgroundColor: '#2C3E50',
    paddingTop: 60,
    paddingBottom: 24,
    paddingHorizontal: 20,
    flexDirection: 'row',
    justifyContent: 'space-between',
    alignItems: 'center',
  },
  greeting: {
    fontSize: 16,
    color: '#94A3B8',
  },
  userName: {
    fontSize: 24,
    fontWeight: 'bold',
    color: '#fff',
    marginTop: 4,
  },
  logoutButton: {
    paddingHorizontal: 16,
    paddingVertical: 8,
    backgroundColor: 'rgba(255,255,255,0.1)',
    borderRadius: 8,
  },
  logoutText: {
    color: '#fff',
    fontSize: 14,
  },
  content: {
    flex: 1,
    paddingHorizontal: 20,
    paddingTop: 24,
  },
  sectionTitle: {
    fontSize: 20,
    fontWeight: '700',
    color: '#1F2937',
    marginBottom: 16,
  },
  listContent: {
    paddingBottom: 100,
  },
  avatarCard: {
    backgroundColor: '#fff',
    borderRadius: 16,
    padding: 16,
    marginBottom: 12,
    flexDirection: 'row',
    alignItems: 'center',
    shadowColor: '#000',
    shadowOffset: { width: 0, height: 2 },
    shadowOpacity: 0.05,
    shadowRadius: 8,
    elevation: 2,
  },
  avatarImage: {
    width: 64,
    height: 64,
    borderRadius: 32,
    backgroundColor: '#E5E7EB',
  },
  avatarInfo: {
    flex: 1,
    marginLeft: 16,
  },
  avatarName: {
    fontSize: 18,
    fontWeight: '600',
    color: '#1F2937',
  },
  avatarDescription: {
    fontSize: 14,
    color: '#6B7280',
    marginTop: 4,
  },
  statusBadge: {
    flexDirection: 'row',
    alignItems: 'center',
    marginTop: 8,
  },
  statusDot: {
    width: 8,
    height: 8,
    borderRadius: 4,
    marginRight: 6,
  },
  statusText: {
    fontSize: 12,
    color: '#6B7280',
  },
  chevron: {
    fontSize: 24,
    color: '#9CA3AF',
  },
  loadingContainer: {
    flex: 1,
    justifyContent: 'center',
    alignItems: 'center',
  },
  loadingText: {
    marginTop: 12,
    color: '#6B7280',
    fontSize: 14,
  },
  emptyState: {
    flex: 1,
    justifyContent: 'center',
    alignItems: 'center',
    paddingTop: 60,
  },
  emptyIcon: {
    fontSize: 64,
    marginBottom: 16,
  },
  emptyTitle: {
    fontSize: 20,
    fontWeight: '600',
    color: '#1F2937',
  },
  emptyDescription: {
    fontSize: 14,
    color: '#6B7280',
    textAlign: 'center',
    marginTop: 8,
    paddingHorizontal: 40,
  },
  createButton: {
    backgroundColor: '#8E44AD',
    paddingHorizontal: 24,
    paddingVertical: 14,
    borderRadius: 12,
    marginTop: 24,
  },
  createButtonText: {
    color: '#fff',
    fontSize: 16,
    fontWeight: '600',
  },
  fab: {
    position: 'absolute',
    right: 20,
    bottom: 30,
    width: 60,
    height: 60,
    borderRadius: 30,
    backgroundColor: '#8E44AD',
    justifyContent: 'center',
    alignItems: 'center',
    shadowColor: '#8E44AD',
    shadowOffset: { width: 0, height: 4 },
    shadowOpacity: 0.3,
    shadowRadius: 8,
    elevation: 5,
  },
  fabIcon: {
    fontSize: 32,
    color: '#fff',
    marginTop: -2,
  },
});

export default HomeScreen;
