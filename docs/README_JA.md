# AI Mobile

AI Mobile は、AI アバター会話アプリのための React Native / Expo スターターです。ログイン、ストリーミングチャット、音声認識、TTS、アバター表示、リップシンク処理を、自分のバックエンドに接続できる形でまとめています。

## 技術スタック

| レイヤー | 技術 |
|---|---|
| フレームワーク | React Native + Expo |
| 言語 | TypeScript |
| ナビゲーション | React Navigation |
| 状態管理 | Zustand |
| HTTP | Axios、SSE 用 `expo/fetch` |
| 音声 | expo-av、expo-speech、音声認識 |
| 描画 | React Native Skia |
| Native ML | ONNX / TFLite ネイティブモジュール連携 |

## バックエンド設定

接続先は環境変数で指定します。

```bash
EXPO_PUBLIC_API_BASE_URL=https://api.example.com
EXPO_PUBLIC_WS_URL=wss://api.example.com
EXPO_PUBLIC_AVATAR_SERVER_URL=https://api.example.com
EXPO_PUBLIC_TENANT_ID=default
```

想定している主な API は次の通りです。

- `POST /login`
- `POST /logout`
- `GET /api/auth/check-session`
- `POST /register`
- `POST /api/chatStream`
- `GET /api/public/homepage-avatars`

`/api/chatStream` は OpenAI 風の SSE ストリーミング形式を想定しています。

## 実行方法

```bash
npm install
npm start
npm run android
npm run ios
```

このプロジェクトはカスタムネイティブモジュールを使うため、development build が必要です。Expo Go だけでは全機能は動きません。
