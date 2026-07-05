/**
 * Native Avatar Video Component with ML Lip-Sync
 * AI Mobile App
 *
 * Displays idle MP4 video loop. During speech, overlays ML-generated lip-sync
 * frames rendered via Skia Canvas (replacing broken frame-cycling approach).
 *
 * When `lipSyncFrame` is provided (from useLipSync hook), it renders the
 * RGBA pixel data directly on a Skia canvas overlay. Falls back to the
 * idle video loop frame cycling when no ML frames are available.
 */

import React, { useRef, useEffect, useCallback, useState, useMemo } from 'react';
import { View, StyleSheet, Image, type LayoutChangeEvent } from 'react-native';
import { Video, ResizeMode, AVPlaybackStatus } from 'expo-av';
import { ENV } from '../config/env';

// Conditionally import Skia
let Canvas: any = null;
let SkiaImage: any = null;
let Skia: any = null;
let useCanvasRef: any = null;

try {
  const skiaModule = require('@shopify/react-native-skia');
  Canvas = skiaModule.Canvas;
  SkiaImage = skiaModule.Image;
  Skia = skiaModule.Skia;
  useCanvasRef = skiaModule.useCanvasRef;
} catch {
  console.log('[NativeAvatar] Skia not available, ML lip-sync overlay disabled');
}

const ASSET_SERVER = ENV.API_BASE_URL;
const FRAME_COUNT = 38;
const FRAME_INTERVAL_MS = 100; // 10 FPS

interface NativeAvatarProps {
  gender?: 'male' | 'female';
  avatarAssetPath?: string;
  isSpeaking?: boolean;
  isGenerating?: boolean;             // True while generating frames before audio
  lipSyncFrame?: Uint8Array | null;  // RGBA pixel data from useLipSync
  lipSyncWidth?: number;              // Width of lipSyncFrame
  lipSyncHeight?: number;             // Height of lipSyncFrame
  style?: any;
}

const NativeAvatar: React.FC<NativeAvatarProps> = ({
  gender = 'female',
  avatarAssetPath,
  isSpeaking = false,
  isGenerating = false,
  lipSyncFrame = null,
  lipSyncWidth = 180,
  lipSyncHeight = 240,
  style,
}) => {
  // All useState hooks first (consistent order)
  const [isVideoLoaded, setIsVideoLoaded] = useState(false);
  const [framesPreloaded, setFramesPreloaded] = useState(false);
  const [currentFrame, setCurrentFrame] = useState(0);
  const [skiaImage, setSkiaImage] = useState<any>(null);
  const [containerSize, setContainerSize] = useState({ width: 180, height: 240 });

  // All useRef hooks
  const videoRef = useRef<Video>(null);
  const frameIndexRef = useRef(0);
  const directionRef = useRef<1 | -1>(1);
  const intervalRef = useRef<NodeJS.Timeout | null>(null);

  // Build avatar base path
  const avatarBasePath = avatarAssetPath || (gender === 'male'
    ? '/assets/common/avatars/male-default'
    : '/assets/common/avatars/female-default');

  // Idle video URL
  const videoUrl = `${ASSET_SERVER}${avatarBasePath}/face/full_body_video_10fps.mp4`;

  // Build array of 38 frame URLs (for fallback mode)
  const frameUrls = useMemo(() => {
    const urls: string[] = [];
    for (let i = 0; i < FRAME_COUNT; i++) {
      urls.push(`${ASSET_SERVER}${avatarBasePath}/face/full_body_img_10fps/${i}.jpg`);
    }
    return urls;
  }, [avatarBasePath]);

  // Whether we have ML lip-sync frames available
  const hasMLFrame = lipSyncFrame !== null && Skia !== null;

  // Whether to show fallback frame overlay (no ML frames, but speaking or generating)
  const showFallbackOverlay = (isSpeaking || isGenerating) && !hasMLFrame && framesPreloaded;

  // Convert RGBA pixel data to Skia image when lipSyncFrame changes
  useEffect(() => {
    if (!lipSyncFrame || !Skia) {
      setSkiaImage(null);
      return;
    }

    try {
      // Create Skia image from RGBA pixel data
      const data = Skia.Data.fromBytes(lipSyncFrame);
      const imageInfo = {
        width: lipSyncWidth,
        height: lipSyncHeight,
        colorType: 4, // RGBA_8888
        alphaType: 1, // Premul
      };
      const image = Skia.Image.MakeImage(imageInfo, data, lipSyncWidth * 4);
      setSkiaImage(image);
    } catch (e: any) {
      console.warn('[NativeAvatar] Failed to create Skia image:', e.message);
      setSkiaImage(null);
    }
  }, [lipSyncFrame, lipSyncWidth, lipSyncHeight]);

  // Preload fallback frame images on mount
  useEffect(() => {
    let cancelled = false;

    const preloadFrames = async () => {
      try {
        console.log('[NativeAvatar] Preloading', FRAME_COUNT, 'fallback frame images...');
        const promises = frameUrls.map(url => Image.prefetch(url));
        await Promise.all(promises);
        if (!cancelled) {
          setFramesPreloaded(true);
          console.log('[NativeAvatar] All fallback frame images preloaded');
        }
      } catch (error) {
        console.warn('[NativeAvatar] Frame preload error:', error);
        if (!cancelled) {
          setFramesPreloaded(true);
        }
      }
    };

    preloadFrames();
    return () => { cancelled = true; };
  }, [frameUrls]);

  // Start/stop fallback frame cycling based on isSpeaking/isGenerating (only when no ML frames)
  useEffect(() => {
    if ((isSpeaking || isGenerating) && framesPreloaded && !hasMLFrame) {
      console.log('[NativeAvatar] Speaking/generating started — cycling fallback frames');
      frameIndexRef.current = 0;
      directionRef.current = 1;
      setCurrentFrame(0);

      intervalRef.current = setInterval(() => {
        let nextIndex = frameIndexRef.current + directionRef.current;

        if (nextIndex >= FRAME_COUNT) {
          directionRef.current = -1;
          nextIndex = FRAME_COUNT - 2;
        } else if (nextIndex < 0) {
          directionRef.current = 1;
          nextIndex = 1;
        }

        frameIndexRef.current = nextIndex;
        setCurrentFrame(nextIndex);
      }, FRAME_INTERVAL_MS);
    }

    return () => {
      if (intervalRef.current) {
        clearInterval(intervalRef.current);
        intervalRef.current = null;
      }
    };
  }, [isSpeaking, isGenerating, framesPreloaded, hasMLFrame]);

  // Explicitly resume video when speech ends (shouldPlay prop alone may not resume)
  useEffect(() => {
    if (!isSpeaking && !isGenerating && videoRef.current) {
      videoRef.current.playAsync().catch(() => {});
    }
  }, [isSpeaking, isGenerating]);

  // Cleanup on unmount
  useEffect(() => {
    return () => {
      videoRef.current?.unloadAsync().catch(() => {});
    };
  }, []);

  const handlePlaybackStatusUpdate = useCallback((status: AVPlaybackStatus) => {
    if (status.isLoaded && !isVideoLoaded) {
      setIsVideoLoaded(true);
      console.log('[NativeAvatar] Video loaded:', videoUrl);
    }
  }, [isVideoLoaded, videoUrl]);

  const handleLayout = useCallback((event: LayoutChangeEvent) => {
    const { width, height } = event.nativeEvent.layout;
    if (width > 0 && height > 0) {
      setContainerSize({ width, height });
    }
  }, []);

  return (
    <View style={[styles.container, style]} onLayout={handleLayout}>
      {/* Idle video — paused during lip-sync so the still-based overlay aligns */}
      <Video
        ref={videoRef}
        source={{ uri: videoUrl }}
        style={styles.video}
        resizeMode={ResizeMode.COVER}
        isLooping
        shouldPlay={!isSpeaking && !isGenerating}
        isMuted
        onPlaybackStatusUpdate={handlePlaybackStatusUpdate}
      />

      {/* ML lip-sync frame overlay via Skia Canvas */}
      {hasMLFrame && skiaImage && Canvas && SkiaImage && (
        <Canvas style={styles.frameOverlay}>
          <SkiaImage
            image={skiaImage}
            fit="cover"
            x={0}
            y={0}
            width={containerSize.width}
            height={containerSize.height}
          />
        </Canvas>
      )}

      {/* Fallback: cycling frame images when ML is not available */}
      {showFallbackOverlay && (
        <Image
          source={{ uri: frameUrls[currentFrame] }}
          style={styles.frameOverlay}
          resizeMode="cover"
        />
      )}
    </View>
  );
};

const styles = StyleSheet.create({
  container: {
    width: '100%',
    height: '100%',
    overflow: 'hidden',
  },
  video: {
    width: '100%',
    height: '100%',
  },
  frameOverlay: {
    ...StyleSheet.absoluteFillObject,
  },
});

export default NativeAvatar;
