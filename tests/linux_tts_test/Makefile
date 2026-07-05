CXX = g++
CXXFLAGS = -std=c++17 -O2 -DNDEBUG

# Project paths
PROJECT_ROOT ?= ../..
ANDROID_CPP = $(PROJECT_ROOT)/android/app/src/main/cpp/tts
IOS_CPP = $(PROJECT_ROOT)/ios/ai_mobile/cpp/tts
ORT_DIR ?= /path/to/onnxruntime-linux-x64

# Include paths
INCLUDES = \
	-I$(IOS_CPP) \
	-I$(ANDROID_CPP)/src \
	-I$(ANDROID_CPP)/src/utils \
	-I$(ANDROID_CPP)/packages/nlohmann_json \
	-I$(ORT_DIR)/include

# ONNX Runtime library
LDFLAGS = -L$(ORT_DIR)/lib -lonnxruntime -Wl,-rpath,$(ORT_DIR)/lib -lpthread

# Source files
BRIDGE_SRC = $(IOS_CPP)/tts_bridge.cpp

CPP_SRCS = \
	$(ANDROID_CPP)/src/synthesizer_tamura.cpp \
	$(ANDROID_CPP)/src/kanji2hira0604/kei_bert/infer_keibert.cpp \
	$(ANDROID_CPP)/src/kanji2hira0604/kei_bert/KeiBERTSessionHandler.cpp \
	$(ANDROID_CPP)/src/kanji2hira0604/yomi_bert/infer_yomibert.cpp \
	$(ANDROID_CPP)/src/kanji2hira0604/yomi_bert/YomiBERTSessionHandler.cpp \
	$(ANDROID_CPP)/src/kanji2hira0604/keiyomi_bert/infer_keiyomi_bert.cpp \
	$(ANDROID_CPP)/src/kanji2hira0604/keiyomi_bert/KeiYomiBERTSessionHandler.cpp \
	$(ANDROID_CPP)/src/kanji2hira0604/preprocess_text/suuji/suusi_logic.cpp \
	$(ANDROID_CPP)/src/kanji2hira0604/preprocess_text/suuji/special_kigou_logic.cpp \
	$(ANDROID_CPP)/src/kanji2hira0604/preprocess_text/suuji/num2yomi.cpp \
	$(ANDROID_CPP)/src/kanji2hira0604/preprocess_text/alpha_read/alpha2yomi.cpp \
	$(ANDROID_CPP)/src/kanji2hira0604/preprocess_text/alpha_read/english_to_kana.cpp \
	$(ANDROID_CPP)/src/pitch/pitch_trans/infer_pitch_transformer.cpp \
	$(ANDROID_CPP)/src/pitch/pitch_trans/PitchTransSessionHandler.cpp \
	$(ANDROID_CPP)/src/pitch/pitch_energy_dur_trans2/infer_pitch_energy_dur_transformer.cpp \
	$(ANDROID_CPP)/src/pitch/pitch_energy_dur_trans2/PitchEnergyDurTransSessionHandler.cpp \
	$(ANDROID_CPP)/src/pitch/KeiPEDTransformer/infer_kei_ped_transformer.cpp \
	$(ANDROID_CPP)/src/pitch/KeiPEDTransformer/KeiPEDTransformerSessionHandler.cpp \
	$(ANDROID_CPP)/src/tts/MBiSTFT/infer_mb_istft.cpp \
	$(ANDROID_CPP)/src/tts/MBiSTFT/MBiSTFTSessionHandler.cpp \
	$(ANDROID_CPP)/src/process_text/process_text.cpp \
	$(ANDROID_CPP)/src/utils/OrtSessionHandler.cpp \
	$(ANDROID_CPP)/src/utils/romkan.cpp \
	$(ANDROID_CPP)/src/utils/jaconv.cpp

ALL_SRCS = tts_test.cpp $(BRIDGE_SRC) $(CPP_SRCS)

TARGET = tts_test

all: $(TARGET)

$(TARGET): $(ALL_SRCS)
	$(CXX) $(CXXFLAGS) $(INCLUDES) -o $@ $(ALL_SRCS) $(LDFLAGS)

clean:
	rm -f $(TARGET) test_female.wav test_male.wav test_long.wav

.PHONY: all clean
