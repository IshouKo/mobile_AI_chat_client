# AI Mobile

AI Mobile is a React Native / Expo starter for AI avatar conversation apps. It includes authentication screens, streaming chat, speech recognition, text-to-speech hooks, avatar rendering, and lip-sync/native ML integration points.

The app is backend-agnostic. Configure your own API server with environment variables:

```bash
EXPO_PUBLIC_API_BASE_URL=https://api.example.com
EXPO_PUBLIC_WS_URL=wss://api.example.com
EXPO_PUBLIC_AVATAR_SERVER_URL=https://api.example.com
EXPO_PUBLIC_TENANT_ID=default
```

## Run

```bash
npm install
npm start
npm run android
npm run ios
```

Because the project includes custom native modules, use a dev client or native build rather than Expo Go.

More details are in `docs/README_EN.md` and `docs/README_JA.md`.
