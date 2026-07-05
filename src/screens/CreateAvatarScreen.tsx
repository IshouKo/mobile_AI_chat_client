/**
 * アバター作成画面
 * AI Mobile App
 */

import React, { useEffect, useState } from 'react';
import {
  View,
  Text,
  StyleSheet,
  TouchableOpacity,
  FlatList,
  Image,
  ActivityIndicator,
  RefreshControl,
} from 'react-native';
import { api } from '../api/client';
import { ENV } from '../config/env';

interface Avatar {
  id: number;
  avatarCode: string;
  displayName: string;
  gender: string;
  avatar_image_url?: string;
  avatar_image_url_gcs?: string;
}

interface AvatarResponse {
  success: boolean;
  avatars: Avatar[];
  total: number;
}

interface Props {
  navigation: any;
}

const CreateAvatarScreen: React.FC<Props> = ({ navigation }) => {
  const [avatars, setAvatars] = useState<Avatar[]>([]);
  const [isLoading, setIsLoading] = useState(true);

  const fetchAvatars = async () => {
    setIsLoading(true);
    try {
      const response = await api.get<AvatarResponse>('/api/public/homepage-avatars');
      if (response.success && response.avatars) {
        setAvatars(response.avatars);
      }
    } catch (error) {
      console.error('Failed to fetch avatars:', error);
    } finally {
      setIsLoading(false);
    }
  };

  useEffect(() => {
    fetchAvatars();
  }, []);

  const getImageUrl = (avatar: Avatar) => {
    // Use GCS URL first, then local path with base URL
    if (avatar.avatar_image_url_gcs) {
      return avatar.avatar_image_url_gcs;
    }
    if (avatar.avatar_image_url) {
      // If it's a relative path, prepend the base URL
      if (avatar.avatar_image_url.startsWith('/')) {
        return `${ENV.API_BASE_URL}${avatar.avatar_image_url}`;
      }
      return avatar.avatar_image_url;
    }
    return 'https://via.placeholder.com/150';
  };

  const renderAvatarCard = ({ item }: { item: Avatar }) => (
    <TouchableOpacity
      style={styles.avatarCard}
      activeOpacity={0.8}
      onPress={() => navigation.navigate('Chat', {
        avatarId: item.id,
        avatarName: item.displayName || item.avatarCode,
        avatarImageUrl: getImageUrl(item),
        avatarGender: item.gender,
      })}
    >
      <Image
        source={{ uri: getImageUrl(item) }}
        style={styles.avatarImage}
      />
      <Text style={styles.avatarName}>{item.displayName || item.avatarCode}</Text>
      <Text style={styles.avatarGender}>
        {item.gender === 'female' ? '♀' : '♂'}
      </Text>
    </TouchableOpacity>
  );

  return (
    <View style={styles.container}>
      {/* ヘッダー */}
      <View style={styles.header}>
        <TouchableOpacity onPress={() => navigation.goBack()} style={styles.backButton}>
          <Text style={styles.backText}>← 戻る</Text>
        </TouchableOpacity>
        <Text style={styles.headerTitle}>アバター一覧</Text>
        <View style={styles.placeholder} />
      </View>

      {/* コンテンツ */}
      <View style={styles.content}>
        {isLoading ? (
          <View style={styles.loadingContainer}>
            <ActivityIndicator size="large" color="#8E44AD" />
            <Text style={styles.loadingText}>読み込み中...</Text>
          </View>
        ) : avatars.length === 0 ? (
          <View style={styles.emptyContainer}>
            <Text style={styles.emptyIcon}>🤖</Text>
            <Text style={styles.emptyText}>アバターがありません</Text>
          </View>
        ) : (
          <FlatList
            data={avatars}
            renderItem={renderAvatarCard}
            keyExtractor={(item) => item.id.toString()}
            numColumns={2}
            contentContainerStyle={styles.listContent}
            columnWrapperStyle={styles.row}
            showsVerticalScrollIndicator={false}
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
    paddingBottom: 20,
    paddingHorizontal: 20,
    flexDirection: 'row',
    justifyContent: 'space-between',
    alignItems: 'center',
  },
  backButton: {
    padding: 8,
  },
  backText: {
    color: '#fff',
    fontSize: 16,
  },
  headerTitle: {
    color: '#fff',
    fontSize: 18,
    fontWeight: '600',
  },
  placeholder: {
    width: 60,
  },
  content: {
    flex: 1,
    padding: 16,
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
  emptyContainer: {
    flex: 1,
    justifyContent: 'center',
    alignItems: 'center',
  },
  emptyIcon: {
    fontSize: 64,
    marginBottom: 16,
  },
  emptyText: {
    fontSize: 18,
    color: '#6B7280',
  },
  listContent: {
    paddingBottom: 20,
  },
  row: {
    justifyContent: 'space-between',
  },
  avatarCard: {
    backgroundColor: '#fff',
    borderRadius: 16,
    padding: 16,
    marginBottom: 16,
    width: '48%',
    alignItems: 'center',
    shadowColor: '#000',
    shadowOffset: { width: 0, height: 2 },
    shadowOpacity: 0.05,
    shadowRadius: 8,
    elevation: 2,
  },
  avatarImage: {
    width: 100,
    height: 100,
    borderRadius: 50,
    backgroundColor: '#E5E7EB',
    marginBottom: 12,
  },
  avatarName: {
    fontSize: 16,
    fontWeight: '600',
    color: '#1F2937',
    textAlign: 'center',
  },
  avatarGender: {
    fontSize: 14,
    color: '#8E44AD',
    marginTop: 4,
  },
});

export default CreateAvatarScreen;
