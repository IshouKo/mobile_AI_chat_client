#include <jni.h>
#include <string>
#include <vector>
#include <fstream>
#include <cstdint>
#include <cmath>
#include <algorithm>
#include <codecvt>
#include <locale>
#include <android/log.h>
#include <nlohmann/json.hpp>
#include "src/synthesizer_tamura.h"

#define LOG_TAG "TTS_JNI"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

using json = nlohmann::json;

// ── Base64 encoder ──────────────────────────────────────────────────────────
static const char BASE64_TABLE[] =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

static std::string base64Encode(const uint8_t* data, size_t len) {
    std::string out;
    out.reserve(((len + 2) / 3) * 4);
    for (size_t i = 0; i < len; i += 3) {
        uint32_t n = static_cast<uint32_t>(data[i]) << 16;
        if (i + 1 < len) n |= static_cast<uint32_t>(data[i + 1]) << 8;
        if (i + 2 < len) n |= static_cast<uint32_t>(data[i + 2]);
        out.push_back(BASE64_TABLE[(n >> 18) & 0x3F]);
        out.push_back(BASE64_TABLE[(n >> 12) & 0x3F]);
        out.push_back((i + 1 < len) ? BASE64_TABLE[(n >> 6) & 0x3F] : '=');
        out.push_back((i + 2 < len) ? BASE64_TABLE[n & 0x3F] : '=');
    }
    return out;
}

// ── WAV header writer (22050 Hz, mono, 16-bit PCM) ──────────────────────────
static std::vector<uint8_t> buildWav(const std::vector<int16_t>& pcm) {
    const uint32_t sampleRate = 22050;
    const uint16_t numChannels = 1;
    const uint16_t bitsPerSample = 16;
    const uint32_t byteRate = sampleRate * numChannels * (bitsPerSample / 8);
    const uint16_t blockAlign = numChannels * (bitsPerSample / 8);
    const uint32_t dataSize = static_cast<uint32_t>(pcm.size() * sizeof(int16_t));
    const uint32_t chunkSize = 36 + dataSize;

    std::vector<uint8_t> wav(44 + dataSize);
    auto w16 = [&](size_t off, uint16_t v) {
        wav[off]     = static_cast<uint8_t>(v & 0xFF);
        wav[off + 1] = static_cast<uint8_t>((v >> 8) & 0xFF);
    };
    auto w32 = [&](size_t off, uint32_t v) {
        wav[off]     = static_cast<uint8_t>(v & 0xFF);
        wav[off + 1] = static_cast<uint8_t>((v >> 8) & 0xFF);
        wav[off + 2] = static_cast<uint8_t>((v >> 16) & 0xFF);
        wav[off + 3] = static_cast<uint8_t>((v >> 24) & 0xFF);
    };

    // RIFF header
    wav[0] = 'R'; wav[1] = 'I'; wav[2] = 'F'; wav[3] = 'F';
    w32(4, chunkSize);
    wav[8] = 'W'; wav[9] = 'A'; wav[10] = 'V'; wav[11] = 'E';
    // fmt subchunk
    wav[12] = 'f'; wav[13] = 'm'; wav[14] = 't'; wav[15] = ' ';
    w32(16, 16);          // subchunk1 size
    w16(20, 1);           // PCM format
    w16(22, numChannels);
    w32(24, sampleRate);
    w32(28, byteRate);
    w16(32, blockAlign);
    w16(34, bitsPerSample);
    // data subchunk
    wav[36] = 'd'; wav[37] = 'a'; wav[38] = 't'; wav[39] = 'a';
    w32(40, dataSize);

    // Copy PCM samples (little-endian int16)
    std::memcpy(wav.data() + 44, pcm.data(), dataSize);
    return wav;
}

// Helper: replace all occurrences of a path prefix in JSON string values
static void patchPaths(json& j, const std::string& oldPrefix, const std::string& newPrefix) {
    if (j.is_string()) {
        std::string val = j.get<std::string>();
        size_t pos = val.find(oldPrefix);
        if (pos != std::string::npos) {
            val.replace(pos, oldPrefix.length(), newPrefix);
            j = val;
        }
    } else if (j.is_object()) {
        for (auto& [key, value] : j.items()) {
            patchPaths(value, oldPrefix, newPrefix);
        }
    } else if (j.is_array()) {
        for (auto& elem : j) {
            patchPaths(elem, oldPrefix, newPrefix);
        }
    }
}

extern "C" {

JNIEXPORT jlong JNICALL
Java_com_example_ai_1mobile_tts_OnnxTTSModule_nativeCreate(
        JNIEnv* env, jobject /* this */, jstring assetDir, jstring hparamsFile) {
    const char* assetDirStr = env->GetStringUTFChars(assetDir, nullptr);
    std::string assetPath(assetDirStr);
    env->ReleaseStringUTFChars(assetDir, assetDirStr);

    const char* hparamsFileStr = env->GetStringUTFChars(hparamsFile, nullptr);
    std::string hparamsName(hparamsFileStr);
    env->ReleaseStringUTFChars(hparamsFile, hparamsFileStr);

    LOGI("nativeCreate: assetDir = %s, hparams = %s", assetPath.c_str(), hparamsName.c_str());

    try {
        // Read hparams from extracted assets
        std::string hparamsPath = assetPath + "/" + hparamsName;
        std::ifstream ifs(hparamsPath);
        if (!ifs.good()) {
            LOGE("Failed to open hparams.json at %s", hparamsPath.c_str());
            return 0;
        }

        json hp;
        ifs >> hp;
        ifs.close();

        // Patch all asset paths: replace the original prefix with the extracted asset directory
        patchPaths(hp, "assets/kiriyama_20260112_PED_small_unified", assetPath);

        LOGI("hparams loaded and paths patched");

        // Create synthesizer
        auto* synth = new Synthesizer(hp, "cpu");
        LOGI("Synthesizer created, loading models...");

        synth->load_model("cpu");
        LOGI("Models loaded successfully");

        // Set default probability parameters
        synth->set_tamura_prob(1, 1.0);
        LOGI("Tamura prob set");

        return reinterpret_cast<jlong>(synth);
    } catch (const std::exception& e) {
        LOGE("nativeCreate exception: %s", e.what());
        return 0;
    }
}

JNIEXPORT jfloatArray JNICALL
Java_com_example_ai_1mobile_tts_OnnxTTSModule_nativeSynthesize(
        JNIEnv* env, jobject /* this */, jlong handle, jstring text) {
    if (handle == 0) {
        LOGE("nativeSynthesize: null handle");
        return nullptr;
    }

    auto* synth = reinterpret_cast<Synthesizer*>(handle);

    const char* textStr = env->GetStringUTFChars(text, nullptr);
    std::string utf8Text(textStr);
    env->ReleaseStringUTFChars(text, textStr);

    LOGI("nativeSynthesize: text = %s", utf8Text.c_str());

    try {
        std::wstring_convert<std::codecvt_utf8<wchar_t>> converter;
        std::wstring wtext = converter.from_bytes(utf8Text);

        std::vector<float> audio = synth->synthesize(wtext);

        LOGI("Synthesis complete: %zu samples", audio.size());

        jfloatArray result = env->NewFloatArray(static_cast<jsize>(audio.size()));
        if (result == nullptr) {
            LOGE("Failed to allocate float array of size %zu", audio.size());
            return nullptr;
        }
        env->SetFloatArrayRegion(result, 0, static_cast<jsize>(audio.size()), audio.data());
        return result;
    } catch (const std::exception& e) {
        LOGE("nativeSynthesize exception: %s", e.what());
        return nullptr;
    }
}

JNIEXPORT jstring JNICALL
Java_com_example_ai_1mobile_tts_OnnxTTSModule_nativeSynthesizeWavBase64(
        JNIEnv* env, jobject /* this */, jlong handle, jstring text) {
    if (handle == 0) {
        LOGE("nativeSynthesizeWavBase64: null handle");
        return nullptr;
    }

    auto* synth = reinterpret_cast<Synthesizer*>(handle);

    const char* textStr = env->GetStringUTFChars(text, nullptr);
    std::string utf8Text(textStr);
    env->ReleaseStringUTFChars(text, textStr);

    LOGI("nativeSynthesizeWavBase64: text = %s", utf8Text.c_str());

    try {
        std::wstring_convert<std::codecvt_utf8<wchar_t>> converter;
        std::wstring wtext = converter.from_bytes(utf8Text);

        std::vector<float> audio = synth->synthesize(wtext);
        LOGI("Synthesis complete: %zu samples", audio.size());

        if (audio.empty()) {
            LOGE("Synthesis returned empty audio");
            return nullptr;
        }

        // Convert float [-1,1] to int16
        std::vector<int16_t> pcm(audio.size());
        for (size_t i = 0; i < audio.size(); ++i) {
            float s = std::max(-1.0f, std::min(1.0f, audio[i]));
            pcm[i] = static_cast<int16_t>(s * 32767.0f);
        }

        // Build WAV (22050 Hz, mono, 16-bit PCM)
        std::vector<uint8_t> wav = buildWav(pcm);

        // Base64 encode
        std::string b64 = base64Encode(wav.data(), wav.size());

        LOGI("WAV base64 encoded: %zu bytes -> %zu chars", wav.size(), b64.size());

        return env->NewStringUTF(b64.c_str());
    } catch (const std::exception& e) {
        LOGE("nativeSynthesizeWavBase64 exception: %s", e.what());
        return nullptr;
    }
}

JNIEXPORT void JNICALL
Java_com_example_ai_1mobile_tts_OnnxTTSModule_nativeDestroy(
        JNIEnv* env, jobject /* this */, jlong handle) {
    if (handle != 0) {
        auto* synth = reinterpret_cast<Synthesizer*>(handle);
        delete synth;
        LOGI("Synthesizer destroyed");
    }
}

} // extern "C"
