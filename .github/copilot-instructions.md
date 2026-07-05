# Copilot / AI Agent Notes

This repository is a React Native / Expo starter for AI avatar conversation apps.

## Start Here

- `README.md` and `docs/README_EN.md` explain the project purpose and backend configuration.
- `App.tsx` is the root component.
- `src/navigation/AppNavigator.tsx` defines auth-gated navigation.
- `src/api/client.ts` is the shared Axios client.
- `src/hooks/useChatStream.ts` handles SSE streaming chat.
- `src/screens/ChatScreen.tsx` orchestrates the main conversation flow.

## Development

```bash
npm install
npm start
npm run android
npm run ios
```

This app uses custom native modules, so Expo Go is not enough for the full app. Use a dev client or native build.

## Configuration

Backend URLs are configured through environment variables:

- `EXPO_PUBLIC_API_BASE_URL`
- `EXPO_PUBLIC_WS_URL`
- `EXPO_PUBLIC_AVATAR_SERVER_URL`
- `EXPO_PUBLIC_TENANT_ID`

Do not commit private backend domains, API keys, credentials, certificates, or machine-specific absolute paths.
