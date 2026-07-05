#import <Foundation/Foundation.h>

@interface AssetExtractor : NSObject

/// Extract all TTS assets from the app bundle to Documents/tts/.
/// Returns the absolute path to the extracted directory.
/// Skips extraction if assets are already present for the current app version.
+ (NSString *)extractAssetsWithError:(NSError **)error;

@end
