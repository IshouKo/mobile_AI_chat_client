/**
 * その他メニュー画面
 * 管理ページへのリンクを表示
 */

import React from 'react';
import {
  View,
  Text,
  StyleSheet,
  TouchableOpacity,
} from 'react-native';
import { SafeAreaView } from 'react-native-safe-area-context';
import type { NativeStackNavigationProp } from '@react-navigation/native-stack';
import type { MoreStackParamList } from '../navigation/AppNavigator';

interface Props {
  navigation: NativeStackNavigationProp<MoreStackParamList, 'MoreMenu'>;
}

const menuItems = [
  {
    label: 'テナント管理',
    screen: 'WebTenantAdmin' as const,
    icon: '\u{1F3E2}', // 🏢
  },
  {
    label: 'システム管理',
    screen: 'WebSystemAdmin' as const,
    icon: '\u{2699}\u{FE0F}', // ⚙️
  },
  {
    label: 'ビジネス管理',
    screen: 'WebBusinessManagement' as const,
    icon: '\u{1F4BC}', // 💼
  },
];

const MoreScreen: React.FC<Props> = ({ navigation }) => {
  return (
    <SafeAreaView style={styles.container}>
      <Text style={styles.title}>その他</Text>
      <View style={styles.list}>
        {menuItems.map((item) => (
          <TouchableOpacity
            key={item.screen}
            style={styles.menuItem}
            onPress={() => navigation.navigate(item.screen)}
            activeOpacity={0.7}
          >
            <Text style={styles.menuIcon}>{item.icon}</Text>
            <Text style={styles.menuLabel}>{item.label}</Text>
            <Text style={styles.chevron}>{'\u{203A}'}</Text>
          </TouchableOpacity>
        ))}
      </View>
    </SafeAreaView>
  );
};

const styles = StyleSheet.create({
  container: {
    flex: 1,
    backgroundColor: '#F3F4F6',
  },
  title: {
    fontSize: 28,
    fontWeight: '700',
    color: '#1F2937',
    paddingHorizontal: 20,
    paddingTop: 16,
    paddingBottom: 12,
  },
  list: {
    paddingHorizontal: 16,
  },
  menuItem: {
    flexDirection: 'row',
    alignItems: 'center',
    backgroundColor: '#FFFFFF',
    paddingVertical: 16,
    paddingHorizontal: 16,
    borderRadius: 12,
    marginBottom: 8,
    shadowColor: '#000',
    shadowOffset: { width: 0, height: 1 },
    shadowOpacity: 0.05,
    shadowRadius: 2,
    elevation: 1,
  },
  menuIcon: {
    fontSize: 24,
    marginRight: 12,
  },
  menuLabel: {
    flex: 1,
    fontSize: 16,
    fontWeight: '500',
    color: '#1F2937',
  },
  chevron: {
    fontSize: 24,
    color: '#9CA3AF',
  },
});

export default MoreScreen;
