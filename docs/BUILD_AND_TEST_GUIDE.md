# Build and Test Guide

## Prerequisites

- Node.js 18+
- npm
- Android Studio / Android SDK for Android builds
- Xcode for iOS builds
- A backend compatible with the API contract in `docs/README_EN.md`

## Install

```bash
npm install
```

## Start Metro

```bash
npm start
```

## Android

```bash
npm run android
```

## iOS

```bash
npm run ios
```

## Notes

The app includes native modules for TTS and lip-sync processing. Use a dev client or native build rather than Expo Go.
