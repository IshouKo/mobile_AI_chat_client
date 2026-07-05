#import "AssetExtractor.h"

static NSString *const kTTSAssetBundleDir = @"tts-assets";
static NSString *const kTTSOutputDir = @"tts";
static NSString *const kVersionFile = @".version";

@implementation AssetExtractor

+ (NSString *)extractAssetsWithError:(NSError **)error {
  NSFileManager *fm = [NSFileManager defaultManager];

  // Output directory: Documents/tts/
  NSString *documentsDir = [NSSearchPathForDirectoriesInDomains(
    NSDocumentDirectory, NSUserDomainMask, YES) firstObject];
  NSString *outputDir = [documentsDir stringByAppendingPathComponent:kTTSOutputDir];

  // Check version marker
  NSString *currentVersion = [self appVersion];
  NSString *versionPath = [outputDir stringByAppendingPathComponent:kVersionFile];
  if ([fm fileExistsAtPath:versionPath]) {
    NSString *existingVersion = [NSString stringWithContentsOfFile:versionPath
                                                          encoding:NSUTF8StringEncoding
                                                             error:nil];
    if ([existingVersion isEqualToString:currentVersion]) {
      NSLog(@"[AssetExtractor] Assets already extracted for version %@", currentVersion);
      return outputDir;
    }
  }

  NSLog(@"[AssetExtractor] Extracting assets to %@", outputDir);

  // Clean previous extraction
  if ([fm fileExistsAtPath:outputDir]) {
    [fm removeItemAtPath:outputDir error:nil];
  }
  [fm createDirectoryAtPath:outputDir withIntermediateDirectories:YES attributes:nil error:nil];

  // Find TTS assets bundle directory
  NSString *bundleTTSDir = [[NSBundle mainBundle] pathForResource:kTTSAssetBundleDir ofType:nil];
  if (!bundleTTSDir) {
    // Fallback: try to find assets directly in the bundle
    bundleTTSDir = [[[NSBundle mainBundle] bundlePath] stringByAppendingPathComponent:kTTSAssetBundleDir];
  }

  if (![fm fileExistsAtPath:bundleTTSDir]) {
    NSLog(@"[AssetExtractor] ERROR: TTS assets not found at %@", bundleTTSDir);
    if (error) {
      *error = [NSError errorWithDomain:@"AssetExtractor"
                                   code:1
                               userInfo:@{NSLocalizedDescriptionKey: @"TTS assets bundle not found"}];
    }
    return nil;
  }

  // Recursively copy all files
  NSDirectoryEnumerator *enumerator = [fm enumeratorAtPath:bundleTTSDir];
  NSString *relativePath;
  int fileCount = 0;

  while ((relativePath = [enumerator nextObject])) {
    NSString *srcPath = [bundleTTSDir stringByAppendingPathComponent:relativePath];
    NSString *dstPath = [outputDir stringByAppendingPathComponent:relativePath];

    BOOL isDir;
    [fm fileExistsAtPath:srcPath isDirectory:&isDir];

    if (isDir) {
      [fm createDirectoryAtPath:dstPath withIntermediateDirectories:YES attributes:nil error:nil];
    } else {
      // Ensure parent directory exists
      NSString *parentDir = [dstPath stringByDeletingLastPathComponent];
      [fm createDirectoryAtPath:parentDir withIntermediateDirectories:YES attributes:nil error:nil];

      NSError *copyError = nil;
      if (![fm copyItemAtPath:srcPath toPath:dstPath error:&copyError]) {
        NSLog(@"[AssetExtractor] Failed to copy %@: %@", relativePath, copyError.localizedDescription);
        if (error) *error = copyError;
        return nil;
      }
      fileCount++;
    }
  }

  // Write version marker
  [currentVersion writeToFile:versionPath atomically:YES encoding:NSUTF8StringEncoding error:nil];

  NSLog(@"[AssetExtractor] Extraction complete: %d files", fileCount);
  return outputDir;
}

+ (NSString *)appVersion {
  NSDictionary *info = [[NSBundle mainBundle] infoDictionary];
  NSString *version = info[@"CFBundleShortVersionString"] ?: @"1.0";
  NSString *build = info[@"CFBundleVersion"] ?: @"1";
  return [NSString stringWithFormat:@"%@-%@", version, build];
}

@end
