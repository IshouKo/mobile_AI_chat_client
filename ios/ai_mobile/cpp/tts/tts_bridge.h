#ifndef TTS_BRIDGE_H
#define TTS_BRIDGE_H

#include <string>
#include <cstdint>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Create a TTS synthesizer instance.
 * @param assetDir  Path to the extracted TTS assets directory
 * @param hparamsFile  Name of the hparams JSON file (e.g. "hparams.json" or "hparams_itaman.json")
 * @return Opaque handle (pointer cast to intptr_t), or 0 on failure
 */
intptr_t tts_create(const char* assetDir, const char* hparamsFile);

/**
 * Synthesize text to a base64-encoded WAV (22050 Hz, mono, 16-bit PCM).
 * @param handle  Handle returned by tts_create
 * @param text    UTF-8 encoded text to synthesize
 * @return Base64-encoded WAV string, or empty string on failure.
 *         Caller must free the returned C string with tts_free_string().
 */
char* tts_synthesize_wav_base64(intptr_t handle, const char* text);

/**
 * Free a string returned by tts_synthesize_wav_base64.
 */
void tts_free_string(char* str);

/**
 * Destroy a TTS synthesizer instance and free all resources.
 */
void tts_destroy(intptr_t handle);

#ifdef __cplusplus
}
#endif

#endif // TTS_BRIDGE_H
