#import "OnnxTTSModule.h"
#import "AssetExtractor.h"
#import <React/RCTLog.h>

#include "tts_bridge.h"

#include <mutex>

@implementation OnnxTTSModule {
  intptr_t _nativeHandle;
  std::mutex _initMutex;
  dispatch_queue_t _ttsQueue;
}

RCT_EXPORT_MODULE(OnnxTTS);

- (instancetype)init {
  self = [super init];
  if (self) {
    _nativeHandle = 0;
    _ttsQueue = dispatch_queue_create("com.example.ai_mobile.tts", DISPATCH_QUEUE_SERIAL);
  }
  return self;
}

+ (BOOL)requiresMainQueueSetup {
  return NO;
}

- (void)dealloc {
  if (_nativeHandle != 0) {
    tts_destroy(_nativeHandle);
    _nativeHandle = 0;
  }
}

RCT_EXPORT_METHOD(initialize:(NSString *)voice
                  resolve:(RCTPromiseResolveBlock)resolve
                  reject:(RCTPromiseRejectBlock)reject) {
  dispatch_async(_ttsQueue, ^{
    std::lock_guard<std::mutex> lock(self->_initMutex);

    @try {
      // Destroy existing engine if any
      if (self->_nativeHandle != 0) {
        tts_destroy(self->_nativeHandle);
        self->_nativeHandle = 0;
      }

      // Extract assets
      RCTLogInfo(@"[OnnxTTS] Extracting assets...");
      NSError *extractError = nil;
      NSString *assetDir = [AssetExtractor extractAssetsWithError:&extractError];
      if (!assetDir) {
        reject(@"EXTRACT_FAILED", @"Asset extraction failed", extractError);
        return;
      }
      RCTLogInfo(@"[OnnxTTS] Assets extracted to: %@", assetDir);

      // Select hparams file based on voice
      NSString *hparamsFile;
      if ([voice isEqualToString:@"itaman"]) {
        hparamsFile = @"hparams_itaman.json";
      } else {
        hparamsFile = @"hparams.json"; // kiriyama (default)
      }

      RCTLogInfo(@"[OnnxTTS] Initializing with voice=%@, hparams=%@", voice, hparamsFile);

      intptr_t handle = tts_create(
        [assetDir UTF8String],
        [hparamsFile UTF8String]
      );

      if (handle == 0) {
        reject(@"INIT_FAILED", @"Native TTS engine initialization failed", nil);
        return;
      }

      self->_nativeHandle = handle;
      RCTLogInfo(@"[OnnxTTS] TTS engine initialized successfully for voice: %@", voice);
      resolve(@(YES));

    } @catch (NSException *exception) {
      RCTLogError(@"[OnnxTTS] Initialize failed: %@", exception.reason);
      reject(@"INIT_ERROR", exception.reason, nil);
    }
  });
}

RCT_EXPORT_METHOD(synthesizeWavBase64:(NSString *)text
                  resolve:(RCTPromiseResolveBlock)resolve
                  reject:(RCTPromiseRejectBlock)reject) {
  dispatch_async(_ttsQueue, ^{
    @try {
      if (self->_nativeHandle == 0) {
        reject(@"NOT_INITIALIZED", @"TTS engine not initialized", nil);
        return;
      }

      RCTLogInfo(@"[OnnxTTS] Synthesizing: %@", text);

      char *wavBase64 = tts_synthesize_wav_base64(self->_nativeHandle, [text UTF8String]);

      if (wavBase64 == NULL) {
        reject(@"SYNTH_FAILED", @"Synthesis returned null", nil);
        return;
      }

      NSString *result = [NSString stringWithUTF8String:wavBase64];
      tts_free_string(wavBase64);

      RCTLogInfo(@"[OnnxTTS] Synthesis complete: %lu base64 chars", (unsigned long)result.length);
      resolve(result);

    } @catch (NSException *exception) {
      RCTLogError(@"[OnnxTTS] Synthesis failed: %@", exception.reason);
      reject(@"SYNTH_ERROR", exception.reason, nil);
    }
  });
}

RCT_EXPORT_METHOD(switchVoice:(NSString *)voice
                  resolve:(RCTPromiseResolveBlock)resolve
                  reject:(RCTPromiseRejectBlock)reject) {
  dispatch_async(_ttsQueue, ^{
    std::lock_guard<std::mutex> lock(self->_initMutex);

    @try {
      // Destroy current engine
      if (self->_nativeHandle != 0) {
        tts_destroy(self->_nativeHandle);
        self->_nativeHandle = 0;
        RCTLogInfo(@"[OnnxTTS] Previous engine destroyed for voice switch");
      }

      NSError *extractError = nil;
      NSString *assetDir = [AssetExtractor extractAssetsWithError:&extractError];
      if (!assetDir) {
        reject(@"EXTRACT_FAILED", @"Asset extraction failed", extractError);
        return;
      }

      NSString *hparamsFile;
      if ([voice isEqualToString:@"itaman"]) {
        hparamsFile = @"hparams_itaman.json";
      } else {
        hparamsFile = @"hparams.json";
      }

      RCTLogInfo(@"[OnnxTTS] Switching to voice=%@, hparams=%@", voice, hparamsFile);

      intptr_t handle = tts_create(
        [assetDir UTF8String],
        [hparamsFile UTF8String]
      );

      if (handle == 0) {
        reject(@"SWITCH_FAILED",
               [NSString stringWithFormat:@"Failed to initialize voice: %@", voice], nil);
        return;
      }

      self->_nativeHandle = handle;
      RCTLogInfo(@"[OnnxTTS] Voice switched to: %@", voice);
      resolve(@(YES));

    } @catch (NSException *exception) {
      RCTLogError(@"[OnnxTTS] Voice switch failed: %@", exception.reason);
      reject(@"SWITCH_ERROR", exception.reason, nil);
    }
  });
}

RCT_EXPORT_METHOD(destroy:(RCTPromiseResolveBlock)resolve
                  reject:(RCTPromiseRejectBlock)reject) {
  dispatch_async(_ttsQueue, ^{
    @try {
      if (self->_nativeHandle != 0) {
        tts_destroy(self->_nativeHandle);
        self->_nativeHandle = 0;
        RCTLogInfo(@"[OnnxTTS] TTS engine destroyed");
      }
      resolve(@(YES));
    } @catch (NSException *exception) {
      RCTLogError(@"[OnnxTTS] Destroy failed: %@", exception.reason);
      reject(@"DESTROY_ERROR", exception.reason, nil);
    }
  });
}

@end
