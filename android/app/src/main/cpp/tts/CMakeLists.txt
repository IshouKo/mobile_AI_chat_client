cmake_minimum_required(VERSION 3.18)
project(tts_native LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)

# ONNX Runtime (extracted from AAR)
set(ORT_DIR ${CMAKE_SOURCE_DIR}/../../../../libs/onnxruntime)
include_directories(${ORT_DIR}/headers)

# nlohmann/json (header-only)
include_directories(${CMAKE_SOURCE_DIR}/packages/nlohmann_json)

# Project include directories (matching the original build)
include_directories(${CMAKE_SOURCE_DIR}/src/utils)

# Pre-built ONNX Runtime shared library
add_library(onnxruntime SHARED IMPORTED)
set_target_properties(onnxruntime PROPERTIES
    IMPORTED_LOCATION ${ORT_DIR}/jni/${ANDROID_ABI}/libonnxruntime.so
)

# All C++ source files from the synthesizer + JNI bridge
add_library(tts_native SHARED
    tts_jni_rn.cpp

    # Core synthesizer
    src/synthesizer_tamura.cpp

    # Keitaiso (morphological analysis)
    src/kanji2hira0604/kei_bert/infer_keibert.cpp
    src/kanji2hira0604/kei_bert/KeiBERTSessionHandler.cpp
    src/kanji2hira0604/yomi_bert/infer_yomibert.cpp
    src/kanji2hira0604/yomi_bert/YomiBERTSessionHandler.cpp
    src/kanji2hira0604/keiyomi_bert/infer_keiyomi_bert.cpp
    src/kanji2hira0604/keiyomi_bert/KeiYomiBERTSessionHandler.cpp

    # Preprocessing
    src/kanji2hira0604/preprocess_text/suuji/suusi_logic.cpp
    src/kanji2hira0604/preprocess_text/suuji/special_kigou_logic.cpp
    src/kanji2hira0604/preprocess_text/suuji/num2yomi.cpp
    src/kanji2hira0604/preprocess_text/alpha_read/alpha2yomi.cpp
    src/kanji2hira0604/preprocess_text/alpha_read/english_to_kana.cpp

    # Pitch prediction
    src/pitch/pitch_trans/infer_pitch_transformer.cpp
    src/pitch/pitch_trans/PitchTransSessionHandler.cpp
    src/pitch/pitch_energy_dur_trans2/infer_pitch_energy_dur_transformer.cpp
    src/pitch/pitch_energy_dur_trans2/PitchEnergyDurTransSessionHandler.cpp
    src/pitch/KeiPEDTransformer/infer_kei_ped_transformer.cpp
    src/pitch/KeiPEDTransformer/KeiPEDTransformerSessionHandler.cpp

    # TTS (MBiSTFT VITS)
    src/tts/MBiSTFT/infer_mb_istft.cpp
    src/tts/MBiSTFT/MBiSTFTSessionHandler.cpp

    # Text processing
    src/process_text/process_text.cpp

    # Utilities
    src/utils/OrtSessionHandler.cpp
    src/utils/romkan.cpp
    src/utils/jaconv.cpp
)

target_link_libraries(tts_native
    onnxruntime
    log        # Android logging
)
