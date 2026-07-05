#include <iostream>
#include <fstream>
#include <cstring>
#include <string>
#include <vector>
#include <cstdint>
#include "tts_bridge.h"

// Base64 decode for verification
static std::vector<uint8_t> base64Decode(const std::string& b64) {
    static const int T[256] = {
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,62,-1,-1,-1,63,
        52,53,54,55,56,57,58,59,60,61,-1,-1,-1,-1,-1,-1,
        -1, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9,10,11,12,13,14,
        15,16,17,18,19,20,21,22,23,24,25,-1,-1,-1,-1,-1,
        -1,26,27,28,29,30,31,32,33,34,35,36,37,38,39,40,
        41,42,43,44,45,46,47,48,49,50,51,-1,-1,-1,-1,-1,
    };
    std::vector<uint8_t> out;
    int val = 0, bits = -8;
    for (unsigned char c : b64) {
        if (T[c] == -1) break;
        val = (val << 6) + T[c];
        bits += 6;
        if (bits >= 0) {
            out.push_back(static_cast<uint8_t>((val >> bits) & 0xFF));
            bits -= 8;
        }
    }
    return out;
}

static bool verifyWavHeader(const std::vector<uint8_t>& wav) {
    if (wav.size() < 44) return false;
    if (wav[0] != 'R' || wav[1] != 'I' || wav[2] != 'F' || wav[3] != 'F') return false;
    if (wav[8] != 'W' || wav[9] != 'A' || wav[10] != 'V' || wav[11] != 'E') return false;

    uint16_t channels = wav[22] | (wav[23] << 8);
    uint32_t sampleRate = wav[24] | (wav[25] << 8) | (wav[26] << 16) | (wav[27] << 24);
    uint16_t bitsPerSample = wav[34] | (wav[35] << 8);

    std::cout << "  WAV: " << sampleRate << " Hz, " << channels << " ch, " << bitsPerSample << " bit" << std::endl;
    std::cout << "  WAV size: " << wav.size() << " bytes" << std::endl;

    return channels == 1 && sampleRate == 22050 && bitsPerSample == 16;
}

int main(int argc, char* argv[]) {
    std::string assetDir;
    if (argc > 1) {
        assetDir = argv[1];
    } else {
        // Default: Android assets path when run from tests/linux_tts_test.
        assetDir = "../../android/app/src/main/assets/tts";
    }

    std::cout << "========================================" << std::endl;
    std::cout << " TTS Bridge Linux Test" << std::endl;
    std::cout << "========================================" << std::endl;
    std::cout << "Asset directory: " << assetDir << std::endl;

    // Test A-2: Model loading (kiriyama / female)
    std::cout << "\n--- Test A-2: Model load (kiriyama) ---" << std::endl;
    intptr_t handle = tts_create(assetDir.c_str(), "hparams.json");
    if (handle == 0) {
        std::cerr << "FAIL: tts_create returned 0" << std::endl;
        return 1;
    }
    std::cout << "PASS: Model loaded, handle = " << handle << std::endl;

    // Test A-3: Female voice synthesis
    std::cout << "\n--- Test A-3: Female voice synthesis ---" << std::endl;
    {
        const char* text = "こんにちは、元気ですか。";
        char* b64 = tts_synthesize_wav_base64(handle, text);
        if (!b64) {
            std::cerr << "FAIL: synthesis returned null" << std::endl;
            tts_destroy(handle);
            return 1;
        }
        std::string b64str(b64);
        std::cout << "  Base64 length: " << b64str.size() << " chars" << std::endl;

        // Verify WAV header
        auto wav = base64Decode(b64str);
        if (verifyWavHeader(wav)) {
            std::cout << "PASS: Valid WAV header (22050 Hz, mono, 16-bit)" << std::endl;

            // Save to file
            std::ofstream ofs("test_female.wav", std::ios::binary);
            ofs.write(reinterpret_cast<const char*>(wav.data()), wav.size());
            ofs.close();
            std::cout << "  Saved to test_female.wav" << std::endl;
        } else {
            std::cerr << "FAIL: Invalid WAV header" << std::endl;
        }
        tts_free_string(b64);
    }

    // Destroy kiriyama
    tts_destroy(handle);
    std::cout << "  Kiriyama engine destroyed" << std::endl;

    // Test A-4: Male voice synthesis (itaman)
    std::cout << "\n--- Test A-4: Male voice synthesis (itaman) ---" << std::endl;
    handle = tts_create(assetDir.c_str(), "hparams_itaman.json");
    if (handle == 0) {
        std::cerr << "FAIL: tts_create (itaman) returned 0" << std::endl;
        return 1;
    }
    std::cout << "PASS: Itaman model loaded" << std::endl;

    {
        const char* text = "こんにちは、元気ですか。";
        char* b64 = tts_synthesize_wav_base64(handle, text);
        if (!b64) {
            std::cerr << "FAIL: itaman synthesis returned null" << std::endl;
            tts_destroy(handle);
            return 1;
        }
        auto wav = base64Decode(std::string(b64));
        if (verifyWavHeader(wav)) {
            std::cout << "PASS: Valid WAV (itaman)" << std::endl;
            std::ofstream ofs("test_male.wav", std::ios::binary);
            ofs.write(reinterpret_cast<const char*>(wav.data()), wav.size());
            ofs.close();
            std::cout << "  Saved to test_male.wav" << std::endl;
        } else {
            std::cerr << "FAIL: Invalid WAV header (itaman)" << std::endl;
        }
        tts_free_string(b64);
    }

    // Test A-5: Long text
    std::cout << "\n--- Test A-5: Long text synthesis ---" << std::endl;
    {
        const char* longText = "本日はお日柄もよく、皆様にお集まりいただきまして誠にありがとうございます。"
                               "これからの時代、人工知能技術はますます発展していくことでしょう。"
                               "私たちは、技術の力で社会をより良くすることを目指しています。";
        char* b64 = tts_synthesize_wav_base64(handle, longText);
        if (!b64) {
            std::cerr << "FAIL: long text synthesis returned null" << std::endl;
        } else {
            auto wav = base64Decode(std::string(b64));
            if (verifyWavHeader(wav) && wav.size() > 1000) {
                std::cout << "PASS: Long text WAV generated (" << wav.size() << " bytes)" << std::endl;
                std::ofstream ofs("test_long.wav", std::ios::binary);
                ofs.write(reinterpret_cast<const char*>(wav.data()), wav.size());
                ofs.close();
                std::cout << "  Saved to test_long.wav" << std::endl;
            } else {
                std::cerr << "FAIL: Long text WAV too small or invalid" << std::endl;
            }
            tts_free_string(b64);
        }
    }

    // Test A-6: Empty text
    std::cout << "\n--- Test A-6: Empty text ---" << std::endl;
    {
        char* b64 = tts_synthesize_wav_base64(handle, "");
        if (!b64) {
            std::cout << "PASS: Empty text returned null (expected)" << std::endl;
        } else {
            std::cout << "INFO: Empty text returned data (length=" << strlen(b64) << ")" << std::endl;
            tts_free_string(b64);
        }
    }

    // Cleanup
    tts_destroy(handle);

    std::cout << "\n========================================" << std::endl;
    std::cout << " All tests completed" << std::endl;
    std::cout << "========================================" << std::endl;

    return 0;
}
