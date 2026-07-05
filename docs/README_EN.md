# AI Mobile

AI Mobile is a React Native / Expo mobile app starter for AI avatar conversations. It includes email/password authentication, streaming chat, speech recognition, text-to-speech hooks, avatar rendering, and lip-sync pipeline code that can be wired to your own backend.

## Tech Stack

| Layer | Technology |
|---|---|
| Framework | React Native + Expo |
| Language | TypeScript |
| Navigation | React Navigation |
| State | Zustand |
| HTTP | Axios and `expo/fetch` for SSE |
| Audio | expo-av, expo-speech, speech recognition |
| Rendering | React Native Skia |
| Native ML | ONNX / TFLite native module integration |

## Backend Configuration

Configure your backend with environment variables:

```bash
EXPO_PUBLIC_API_BASE_URL=https://api.example.com
EXPO_PUBLIC_WS_URL=wss://api.example.com
EXPO_PUBLIC_AVATAR_SERVER_URL=https://api.example.com
EXPO_PUBLIC_TENANT_ID=default
```

The app expects a backend that provides endpoints such as:

- `POST /login`
- `POST /logout`
- `GET /api/auth/check-session`
- `POST /register`
- `POST /api/chatStream`
- `GET /api/public/homepage-avatars`

The chat stream endpoint should return Server-Sent Events compatible with OpenAI-style streaming chunks.

## Run

```bash
npm install
npm start
npm run android
npm run ios
```

This project uses custom native modules, so a development build is required. It will not run fully inside Expo Go.

## Structure

```text
src/api/          Backend API clients
src/components/   Avatar, WebView, TTS, and lip-sync components
src/hooks/        Streaming chat, STT, TTS, model loading, lip-sync
src/navigation/   Auth-gated navigation
src/screens/      Login, home, chat, avatar, and WebView screens
src/store/        Zustand stores
src/utils/        Audio, frame, cache, and TTS utilities
android/          Android native modules
ios/              iOS native modules
```
