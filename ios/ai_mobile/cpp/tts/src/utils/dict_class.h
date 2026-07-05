#pragma once
#include <iostream>
#include <fstream>
#include <nlohmann/json.hpp>
#include <print.h>
#include <fstream>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>
#include <tuple>
#include <locale>
#include <codecvt>
#include <set>
#include <chrono>
#include <unordered_set>
#include <algorithm>

using json = nlohmann::json;
// Define the object type
using normal_D_type = std::unordered_map<std::wstring, int>;
using total_D_type = std::unordered_map<std::wstring, std::vector<std::tuple<std::wstring, std::string, std::string, int>>>;
using kouho_D_type = std::unordered_map<std::wstring, std::set<std::wstring>>;
using suusi_D_type = std::unordered_map<std::wstring, std::vector<std::tuple<std::wstring, std::wstring>>>;
using weight_D_type = std::unordered_map<std::wstring, float>;

// Forward declaration for process_pre-like functionality
inline std::wstring process_word_for_lookup(const std::wstring& word);

// ヘッダー構造体の定義
struct DictHeader {
    uint32_t version;
    uint32_t entry_count;
};

struct TotalDEntryHeader {
    uint32_t key_length;      // メインキーの長さ
    uint32_t values_count;    // vectorのサイズ
};

struct TotalDValueHeader {
    uint32_t wstr_length;     // 読み仮名の長さ
    uint32_t dict_pitch_length; // アクセント型の長さ
    uint32_t acc_pitch_length;  // アクセント結合の長さ
};

// total_D_type用の変換・読み込み関数
inline void ConvertTotalDictToBinary(const total_D_type& data, const std::string& binPath) {
    std::ofstream file(binPath, std::ios::binary);
    
    DictHeader header{1, static_cast<uint32_t>(data.size())};
    file.write(reinterpret_cast<const char*>(&header), sizeof(header));
    
    for (const auto& [key, values] : data) {
        TotalDEntryHeader entry_header{
            static_cast<uint32_t>(key.length() * sizeof(wchar_t)),
            static_cast<uint32_t>(values.size())
        };
        
        // キー情報の書き込み
        file.write(reinterpret_cast<const char*>(&entry_header), sizeof(entry_header));
        file.write(reinterpret_cast<const char*>(key.data()), entry_header.key_length);
        
        // 値の配列を書き込み
        for (const auto& [reading, dict_pitch, acc_pitch, idx] : values) {
            TotalDValueHeader value_header{
                static_cast<uint32_t>(reading.length() * sizeof(wchar_t)),
                static_cast<uint32_t>(dict_pitch.length()),
                static_cast<uint32_t>(acc_pitch.length())
            };
            
            file.write(reinterpret_cast<const char*>(&value_header), sizeof(value_header));
            file.write(reinterpret_cast<const char*>(reading.data()), value_header.wstr_length);
            file.write(dict_pitch.data(), value_header.dict_pitch_length);
            file.write(acc_pitch.data(), value_header.acc_pitch_length);
            file.write(reinterpret_cast<const char*>(&idx), sizeof(int));
        }
    }
}

inline total_D_type Load_total_D_DataFromBinary(const std::string& filePath) {
    total_D_type data;
    std::ifstream file(filePath, std::ios::binary);
    
    DictHeader header;
    file.read(reinterpret_cast<char*>(&header), sizeof(header));
    
    data.reserve(header.entry_count);  // 予約でメモリ割り当てを最適化
    
    for (uint32_t i = 0; i < header.entry_count; ++i) {
        TotalDEntryHeader entry_header;
        file.read(reinterpret_cast<char*>(&entry_header), sizeof(entry_header));
        
        // キーの読み込み
        std::wstring key(entry_header.key_length / sizeof(wchar_t), L'\0');
        file.read(reinterpret_cast<char*>(key.data()), entry_header.key_length);
        
        // 値の配列を準備
        auto& values = data[key];
        values.reserve(entry_header.values_count);
        
        // 値の読み込み
        for (uint32_t j = 0; j < entry_header.values_count; ++j) {
            TotalDValueHeader value_header;
            file.read(reinterpret_cast<char*>(&value_header), sizeof(value_header));
            
            std::wstring reading(value_header.wstr_length / sizeof(wchar_t), L'\0');
            std::string dict_pitch(value_header.dict_pitch_length, '\0');
            std::string acc_pitch(value_header.acc_pitch_length, '\0');
            int idx;
            
            file.read(reinterpret_cast<char*>(reading.data()), value_header.wstr_length);
            file.read(dict_pitch.data(), value_header.dict_pitch_length);
            file.read(acc_pitch.data(), value_header.acc_pitch_length);
            file.read(reinterpret_cast<char*>(&idx), sizeof(int));
            values.emplace_back(reading, dict_pitch, acc_pitch, idx);
        }
    }
    
    return data;
}

// weight_D_type用の変換・読み込み関数
inline void ConvertWeightDictToBinary(const weight_D_type& data, const std::string& binPath) {
    std::ofstream file(binPath, std::ios::binary);
    
    DictHeader header{1, static_cast<uint32_t>(data.size())};
    file.write(reinterpret_cast<const char*>(&header), sizeof(header));
    
    for (const auto& [key, weight] : data) {
        uint32_t key_length = static_cast<uint32_t>(key.length() * sizeof(wchar_t));
        
        file.write(reinterpret_cast<const char*>(&key_length), sizeof(key_length));
        file.write(reinterpret_cast<const char*>(key.data()), key_length);
        file.write(reinterpret_cast<const char*>(&weight), sizeof(float));
    }
}

inline weight_D_type Load_weight_D_DataFromBinary(const std::string& filePath) {
    weight_D_type data;
    std::ifstream file(filePath, std::ios::binary);
    
    DictHeader header;
    file.read(reinterpret_cast<char*>(&header), sizeof(header));
    
    data.reserve(header.entry_count);
    
    for (uint32_t i = 0; i < header.entry_count; ++i) {
        uint32_t key_length;
        file.read(reinterpret_cast<char*>(&key_length), sizeof(key_length));
        
        std::wstring key(key_length / sizeof(wchar_t), L'\0');
        file.read(reinterpret_cast<char*>(key.data()), key_length);
        
        float weight;
        file.read(reinterpret_cast<char*>(&weight), sizeof(float));
        
        data[key] = weight;
    }
    
    return data;
}


inline std::string accessDictStr(json dict, std::string key, std::string pad = "") {
	// print("accessDict called");
	// print("key",key);
	try {
		return dict.at(key).get<std::string>();
	}
	catch (const json::out_of_range& e) {
		if (pad != "") {
			return pad;
		}
		return dict.at("▁").get<std::string>();
	}
};
// inline int accessDictInt(json dict, std::string key, int pad = 0) {
// 	// print("accessDict called");
// 	// print("key",key);
// 	try {
// 		return dict.at(key).get<int>();
// 	}
// 	catch (const json::out_of_range& e) {
// 		if (pad != 0) {
// 			return pad;
// 		}
// 		return dict.at("▁").get<int>();
// 	}
// };
inline int accessDictInt(const normal_D_type& dict, const std::wstring& wkey, int pad = 0) {
    // Convert std::string key to std::wstring

    auto it = dict.find(wkey);
    if (it != dict.end()) {
        // If the key is found, return its associated value
        return it->second;
    } else {
        // If the key is not found, check if padding is specified
        if (pad != 0) {
            return pad;
        }
        // Try to return the value associated with the default key "▁"
        // Convert the special character to std::wstring
        std::wstring defaultKey = L"▁";
        it = dict.find(defaultKey);
        if (it != dict.end()) {
            return it->second;
        } else {
            // If the default key is also not found, this line will adjust based on how you want to handle errors
            // For example, return 0, throw an exception, etc.
            return 0; // Example default return if no padding and default key not found
        }
    }
}

// inline std::wstring accessDict(json dict, const std::wstring& key, const std::wstring& pad = L"") {
//     try {
//         return dict.at(key).get<std::string>();
//     }
//     catch (const std::out_of_range& e) {
//         if (!pad.empty()) {
//             return pad;
//         }
//         return dict.at(L"▁").get<std::wstring>();
//     }
// };


inline json load_dict(std::string path) {
	print("load_dict called", path);
	std::ifstream ifs(path.c_str());
	if (ifs.good()) {
		print("stream ok");
		json j;
		ifs >> j;
		return j;
	}
	else {
		print("stream error");
		return nullptr;
	}
};

inline void save_dict(std::string path, json json_obj) {
	std::ofstream ofs(path.c_str());
	if (ofs.good()) {
		ofs << json_obj;
	}
};

// Utility function for converting std::string (UTF-8) to std::wstring
inline std::wstring StringToWString(const std::string& str) {
    std::wstring_convert<std::codecvt_utf8<wchar_t>> converter;
    return converter.from_bytes(str);
}

inline normal_D_type Load_normal_D_DataFromCSV(const std::string& filePath) {
    normal_D_type data;
    std::ifstream file(filePath);
    std::string line;

    while (std::getline(file, line)) {
        std::stringstream linestream(line);
        std::string japa;
        int idx;
        
        std::getline(linestream, japa, '\t');
        linestream >> idx;

        data[StringToWString(japa)] = idx;
    }

    return data;
}

inline weight_D_type Load_weight_D_DataFromCSV(const std::string& filePath) {
    weight_D_type data;
    std::ifstream file(filePath);
    std::string line;

    while (std::getline(file, line)) {
        std::stringstream linestream(line);
        std::string japa;
        float val;
        
        std::getline(linestream, japa, '\t');
        linestream >> val;

        data[StringToWString(japa)] = val;
    }

    return data;
}

inline total_D_type Load_total_D_DataFromCSV(const std::string& filePath) {
    total_D_type data;
    std::ifstream file(filePath);
    std::string line;

    while (std::getline(file, line)) {
        std::stringstream linestream(line);
        std::string japa, hira, dict_pitch, acc_pitch;
        int onkun_idx;
        
        std::getline(linestream, japa, '\t');
        std::getline(linestream, hira, '\t');
        std::getline(linestream, dict_pitch, '\t');
        std::getline(linestream, acc_pitch, '\t');
        linestream >> onkun_idx;

        data[StringToWString(japa)].emplace_back(StringToWString(hira), dict_pitch, acc_pitch, onkun_idx);
    }

    return data;
}


// CSV->バイナリ変換用のヘルパー関数
inline void ConvertCSVToBinary(const std::string& csvPath, const std::string& binPath, bool isTotal = true) {
    if (isTotal) {
        auto data = Load_total_D_DataFromCSV(csvPath);
        ConvertTotalDictToBinary(data, binPath);
    } else {
        auto data = Load_weight_D_DataFromCSV(csvPath);
        ConvertWeightDictToBinary(data, binPath);
    }
}

inline kouho_D_type Load_kouho_D_DataFromCSV(const std::string& filePath) {
    kouho_D_type data;
    std::ifstream file(filePath);
    std::string line;

    while (std::getline(file, line)) {
        std::stringstream linestream(line);
        std::string japa, hira;
        
        std::getline(linestream, japa, '\t');
        linestream >> hira;
        //std::getline(linestream, hira, ',');
        // print("japa",japa);
        // print("hira",hira);
        data[StringToWString(japa)].insert(StringToWString(hira));
    }

    return data;
}

inline suusi_D_type Load_suusi_D_DataFromCSV(const std::string& filePath) {
    suusi_D_type data;
    std::ifstream file(filePath);
    std::string line;

    while (std::getline(file, line)) {
        std::stringstream linestream(line);
        std::string japa, hira, yomi_type;
        
        std::getline(linestream, japa, '\t');
        std::getline(linestream, hira, '\t');
        // std::getline(linestream, yomi_type, ',');
        linestream >> yomi_type;

        //data[StringToWString(japa)][StringToWString(hira)] = StringToWString(yomi_type);
		data[StringToWString(japa)].emplace_back(StringToWString(hira), StringToWString(yomi_type));
    }

    return data;
}
// Load user_D from CSV, ignoring the first line (header) and applying default values for missing fields
inline total_D_type Load_user_D_DataFromTSV(const std::string& filePath) {
    print("Load_user_D_DataFromTSV called");
    total_D_type data;
    print("filePath",filePath);
    std::ifstream file(filePath);
    std::string line;

    // Skip the first line (header)
    std::getline(file, line);

    // Read the remaining lines
    while (std::getline(file, line)) {
        //print("line",line);
        std::stringstream linestream(line);
        std::string japa, hira, dict_pitch, acc_pitch;
        int onkun_idx = 0;

        // Try to extract japa and hira, continue to the next line if either fails
        if (!std::getline(linestream, japa, '\t') || !std::getline(linestream, hira, '\t')) {
            continue;
        }
        //print("japa",japa);

        // Try to extract dict_pitch, use default if it fails
        if (!std::getline(linestream, dict_pitch, '\t')) {
            dict_pitch = "";  // Use '▁' of length equal to hira
        }

        // Try to extract acc_pitch, use default if it fails
        if (!std::getline(linestream, acc_pitch, '\t')) {
            acc_pitch = "";  // Use '▁' of length equal to hira
        }

        // Try to extract onkun_idx, use 0 if it fails
        if (!(linestream >> onkun_idx)) {
            onkun_idx = 0;
        }

        // 20250307追加 全角＝＞半角filter
        // std::wstring wjapa = hankakuFilter(utf8_to_wstr(japa));
        // japa = wstr_to_utf8(wjapa);
        const std::wstring japa_ori = utf8_to_wstr(japa);
        std::wstring japa_processed = process_word_for_lookup(japa_ori);
        japa = wstr_to_utf8(japa_processed);
        print("japa",japa);
        print("hira",hira);
        // print("dict_pitch",dict_pitch);
        // print("acc_pitch",acc_pitch);

        // Add the extracted or default values to the data
        data[StringToWString(japa)].emplace_back(StringToWString(hira), dict_pitch, acc_pitch, onkun_idx);
    }

    return data;
}
inline total_D_type Load_user_D_DataFromRawDict(const std::vector<std::pair<std::wstring, std::wstring>>& user_dict) {
    // print("Load_user_D_FromRawDict called");
    total_D_type data;

    for (const auto& entry : user_dict) {
        const std::wstring& japa_ori = entry.first;
        // 20250307追加 半角フィルターを通す
        //const std::wstring& japa = hankakuFilter(japa_ori);
        const std::wstring& japa = process_word_for_lookup(japa_ori);
        const std::wstring& hira = entry.second;

        // dict_pitchとacc_pitchはデフォルト値として空文字を使用
        std::string dict_pitch = "";  // '▁'の長さと同じにするために空の値
        std::string acc_pitch = "";   // '▁'の長さと同じにするために空の値
        int onkun_idx = 0;            // デフォルトは0

        // total_D_typeに追加
        data[japa].emplace_back(hira, dict_pitch, acc_pitch, onkun_idx);
    }

    return data;
}


inline total_D_type Load_user_D_DataFromRawDict_acc(const std::vector<std::tuple<std::wstring, std::wstring, std::wstring>>& user_dict) {
    std::wcout << L"Load_user_D_FromRawDict called" << std::endl;
    total_D_type data;

    for (const auto& entry : user_dict) {
        const std::wstring& japa_ori = std::get<0>(entry);
        // const std::wstring& japa = hankakuFilter(japa_ori);
        const std::wstring& japa = process_word_for_lookup(japa_ori);
        const std::wstring& hira = std::get<1>(entry);
        const std::wstring& acc_pitch_wstr = std::get<2>(entry);

        // acc_pitchをstring型に変換
        std::string acc_pitch(acc_pitch_wstr.begin(), acc_pitch_wstr.end());
        print("acc_pitch",acc_pitch);

        // dict_pitchを生成
        std::string dict_pitch = acc_pitch;
        for (char& ch : dict_pitch) {
            if (ch == '0') ch = '3';
            else if (ch == '1') ch = '6';
        }

        // 長さが一致するか確認
        if (japa.length() != hira.length() || japa.length() != dict_pitch.length() || japa.length() != acc_pitch.length()) {
            std::wcerr << L"Warning: Length mismatch for entry: "
                       << L"japa='" << japa << L"', "
                       << L"hira='" << hira << L"', "
                       << L"dict_pitch='" << std::wstring(dict_pitch.begin(), dict_pitch.end()) << L"', "
                       << L"acc_pitch='" << acc_pitch_wstr << L"'" << std::endl;
        }

        // デフォルトのonkun_idxを0に設定
        int onkun_idx = 0;

        // total_D_typeに追加
        data[japa].emplace_back(hira, dict_pitch, acc_pitch, onkun_idx);
    }

    return data;
}

// Load user_remove_D from CSV, ignoring the first line (header) and applying default values for missing fields
inline total_D_type Load_user_remove_D_DataFromCSV(const std::string& filePath) {
    total_D_type data;
    std::ifstream file(filePath);
    std::string line;

    // Skip the first line (header)
    std::getline(file, line);

    // Read the remaining lines
    while (std::getline(file, line)) {
        std::stringstream linestream(line);
        std::string japa, hira, dict_pitch, acc_pitch;
        int onkun_idx = 0;

        // Try to extract japa and hira, continue to the next line if either fails
        if (!std::getline(linestream, japa, '\t') || !std::getline(linestream, hira, '\t')) {
            continue;
        }

        // Try to extract dict_pitch, use default if it fails
        if (!std::getline(linestream, dict_pitch, '\t')) {
            dict_pitch = "";  // Use '▁' of length equal to hira
        }

        // Try to extract acc_pitch, use default if it fails
        if (!std::getline(linestream, acc_pitch, '\t')) {
            acc_pitch = "";  // Use '▁' of length equal to hira
        }

        // Try to extract onkun_idx, use 0 if it fails
        if (!(linestream >> onkun_idx)) {
            onkun_idx = 0;
        }

        // Add the extracted or default values to the data
        data[StringToWString(japa)].emplace_back(StringToWString(hira), dict_pitch, acc_pitch, onkun_idx);
    }

    return data;
}
// Remove entries from total_D based on user_remove_D
inline void remove_from_total_D(total_D_type &total_D, const total_D_type &user_remove_D) {
    for (const auto &pair : user_remove_D) {
        const std::wstring &key = pair.first;
        if (total_D.find(key) != total_D.end()) {
            total_D.erase(key);  // Remove the entry from total_D
        }
    }
}

inline bool verify_total_dict(const std::string& csv_path, const std::string& bin_path) {
    auto csv_data = Load_total_D_DataFromCSV(csv_path);
    auto bin_data = Load_total_D_DataFromBinary(bin_path);

    if (csv_data.size() != bin_data.size()) {
        std::cout << "Size mismatch: CSV=" << csv_data.size() << ", BIN=" << bin_data.size() << std::endl;
        return false;
    }

    for (const auto& [key, values] : csv_data) {
        // キーの存在チェック
        if (bin_data.find(key) == bin_data.end()) {
            std::cout << "Key missing in binary data: " << wstr_to_utf8(key) << std::endl;
            return false;
        }

        const auto& bin_values = bin_data[key];
        if (values.size() != bin_values.size()) {
            std::cout << "Value count mismatch for key " << wstr_to_utf8(key) 
                      << ": CSV=" << values.size() << ", BIN=" << bin_values.size() << std::endl;
            return false;
        }

        // 値の比較
        for (size_t i = 0; i < values.size(); i++) {
            if (std::get<0>(values[i]) != std::get<0>(bin_values[i]) ||  // hira
                std::get<1>(values[i]) != std::get<1>(bin_values[i]) ||  // dict_pitch
                std::get<2>(values[i]) != std::get<2>(bin_values[i]) ||  // acc_pitch
                std::get<3>(values[i]) != std::get<3>(bin_values[i])) {  // onkun_idx
                std::cout << "Value mismatch for key " << wstr_to_utf8(key) << " at index " << i << std::endl;
                return false;
            }
        }
    }

    return true;
}

inline void benchmark_load() {
    {
        auto start = std::chrono::high_resolution_clock::now();
        auto data = Load_total_D_DataFromCSV("avatars/yui-500k/resources/dicts/total_dict_500k.csv");
        auto end = std::chrono::high_resolution_clock::now();
        auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(end - start);
        std::cout << "CSV loading time: " << ms.count() << "ms\n";
    }
    
    {
        auto start = std::chrono::high_resolution_clock::now();
        auto data = Load_total_D_DataFromBinary("avatars/yui-500k-bin/resources/dicts/total_dict_500k.bin");
        auto end = std::chrono::high_resolution_clock::now();
        auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(end - start);
        std::cout << "Binary loading time: " << ms.count() << "ms\n";
    }
}

inline bool verify_weight_dict(const std::string& csv_path, const std::string& bin_path) {
    auto csv_data = Load_weight_D_DataFromCSV(csv_path);
    auto bin_data = Load_weight_D_DataFromBinary(bin_path);

    if (csv_data.size() != bin_data.size()) {
        std::cout << "Size mismatch: CSV=" << csv_data.size() << ", BIN=" << bin_data.size() << std::endl;
        return false;
    }

    for (const auto& [key, weight] : csv_data) {
        if (bin_data.find(key) == bin_data.end()) {
            std::cout << "Key missing in binary data: " << wstr_to_utf8(key) << std::endl;
            return false;
        }

        // floatの比較は誤差を考慮
        if (std::abs(weight - bin_data[key]) > 1e-6) {
            std::cout << "Weight mismatch for key " << wstr_to_utf8(key) 
                      << ": CSV=" << weight << ", BIN=" << bin_data[key] << std::endl;
            return false;
        }
    }

    return true;
}

// 使用例
inline void verify_dictionaries() {
    bool total_match = verify_total_dict("avatars/yui-500k/resources/dicts/total_dict_500k.csv", "avatars/yui-500k-bin/resources/dicts/total_dict_500k.bin");
    bool weight_match = verify_weight_dict("avatars/yui-500k/resources/dicts/weight_dict_500k.csv", "avatars/yui-500k-bin/resources/dicts/weight_dict_500k.bin");

    std::cout << "Total dictionary match: " << (total_match ? "OK" : "FAIL") << std::endl;
    std::cout << "Weight dictionary match: " << (weight_match ? "OK" : "FAIL") << std::endl;
}


class Dicts {
public:
	Dicts(json hp_dict) {
		print("Dicts init called");
		japa_D_path = hp_dict["japa_dict_path"];
		alpha_yomi_D_path = hp_dict["alpha_yomi_dict_path"];
		yomi_D_path = hp_dict["yomi_dict_path"];
		hinshi_D_path = hp_dict["hinshi_dict_path"];
		total_D_path = hp_dict["total_dict_path"];
		pitch_D_path = hp_dict["pitch_dict_path"];
		kouho_D_path = hp_dict["kouho_dict_path"];
		suusi_D_path = hp_dict["suusi_dict_path"];
		weight_D_path = hp_dict["weight_dict_path"];
		emotion_D_path = hp_dict["emotion_dict_path"];
        // Check for optional user dictionary paths
        if (hp_dict.contains("user_dict_path") && !hp_dict["user_dict_path"].is_null())  {
            print("user_D_path found");
            user_D_path = hp_dict["user_dict_path"];
        } else {
            print("user_D_path not found");
            user_D_path = "";  // Use empty string if no path is provided
        }

        if (hp_dict.contains("name_dict_path") && !hp_dict["name_dict_path"].is_null())  {
            print("name_dict_path found");
            name_D_path = hp_dict["name_dict_path"];
        } else {
            print("name_dict_path not found");
            name_D_path = "";  // Use empty string if no path is provided
        }

        if (hp_dict.contains("user_remove_dict_path") && !hp_dict["user_remove_dict_path"].is_null()) {
            print("user_remove_dict_path found");
            user_remove_D_path = hp_dict["user_remove_dict_path"];
        } else {
            print("user_remove_dict_path not found");
            user_remove_D_path = "";  // Use empty string if no path is provided
        }

		std::cout << "loading dicts...." << std::endl;
		japa_D = Load_normal_D_DataFromCSV(japa_D_path);
		alpha_yomi_D = Load_normal_D_DataFromCSV(alpha_yomi_D_path);
		yomi_D = Load_normal_D_DataFromCSV(yomi_D_path);
		hinshi_D = Load_normal_D_DataFromCSV(hinshi_D_path);
		pitch_D = Load_normal_D_DataFromCSV(pitch_D_path);
		kouho_D = Load_kouho_D_DataFromCSV(kouho_D_path);
		suusi_D = Load_suusi_D_DataFromCSV(suusi_D_path);


        // バイナリバージョンかどうかを確認
        if (hp_dict.contains("use_binary_dicts") && hp_dict["use_binary_dicts"].get<bool>()) {
            std::cout << "Loading binary dictionaries..." << std::endl;
            total_D = Load_total_D_DataFromBinary(total_D_path);
            weight_D = Load_weight_D_DataFromBinary(weight_D_path);
        } else {
            total_D = Load_total_D_DataFromCSV(total_D_path);
            weight_D = Load_weight_D_DataFromCSV(weight_D_path);
        }


		// total_D = Load_total_D_DataFromCSV(total_D_path);
		// weight_D = Load_weight_D_DataFromCSV(weight_D_path);
        // ConvertCSVToBinary(total_D_path, total_D_path + ".bin", true);
        // ConvertCSVToBinary(weight_D_path, weight_D_path + ".bin", false);


        // total_D = Load_total_D_DataFromBinary(total_D_path);
        // weight_D = Load_weight_D_DataFromBinary(weight_D_path);


        // 辞書のcsvバージョンとbinバージョンの比較
        // 速度比較
        // benchmark_load();
        // バイナリファイルの検証
        // verify_dictionaries();

		emo_D = Load_normal_D_DataFromCSV(emotion_D_path);
        // Load user_D if path is provided
        if (!user_D_path.empty()) {
            user_D = Load_user_D_DataFromTSV(user_D_path);
        }

        if (!name_D_path.empty()) {
            name_D = Load_user_D_DataFromTSV(name_D_path);
        }



        // Load user_remove_D if path is provided and remove entries from total_D
        if (!user_remove_D_path.empty()) {
            user_remove_D = Load_user_remove_D_DataFromCSV(user_remove_D_path);
            std::cout << "Removing entries from total_D based on user_remove_D..." << std::endl;
            remove_from_total_D(total_D, user_remove_D);
        }

		std::cout << "Done." << std::endl;

        japa_D_size = japa_D.size();
        alpha_yomi_D_size = alpha_yomi_D.size();
        yomi_D_size = yomi_D.size();
        hinshi_D_size = hinshi_D.size();
        total_D_size = total_D.size();
        pitch_D_size = pitch_D.size();
        kouho_D_size = kouho_D.size();
        suusi_D_size = suusi_D.size();
        weight_D_size = weight_D.size();
        emo_D_size = emo_D.size();
		user_D_size = user_D.size();
		user_remove_D_size = user_remove_D.size();

		print("japa_D_size", japa_D_size);
		print("alpha_yomi_D_size", alpha_yomi_D_size);
		print("yomi_D_size", yomi_D_size);
		print("hinshi_D_size", hinshi_D_size);
		print("total_D_size", total_D_size);
		print("pitch_D_size", pitch_D_size);
		print("kouho_D_size", kouho_D_size);
		print("suusi_D_size", suusi_D_size);
		print("weight_D_size", weight_D_size);

	}
    inline void update_user_D(const nlohmann::json& hp_dict) {
        print("update_user_D called");
        
        // Check for optional user dictionary paths
        if (hp_dict.contains("user_dict_path") && !hp_dict["user_dict_path"].is_null())  {
            print("user_D_path found");
            user_D_path = hp_dict["user_dict_path"];
        } else {
            print("user_D_path not found");
            user_D_path = "";  // Use empty string if no path is provided
        }

        if (hp_dict.contains("user_remove_dict_path") && !hp_dict["user_remove_dict_path"].is_null()) {
            print("user_remove_dict_path found");
            user_remove_D_path = hp_dict["user_remove_dict_path"];
        } else {
            print("user_remove_dict_path not found");
            user_remove_D_path = "";  // Use empty string if no path is provided
        }

        // Load user_D if path is provided
        if (!user_D_path.empty()) {
            user_D = Load_user_D_DataFromTSV(user_D_path);
        }

        // Load user_remove_D if path is provided and remove entries from total_D
        if (!user_remove_D_path.empty()) {
            user_remove_D = Load_user_remove_D_DataFromCSV(user_remove_D_path);
            std::cout << "Removing entries from total_D based on user_remove_D..." << std::endl;
            remove_from_total_D(total_D, user_remove_D);
        }

        // Update dictionary sizes
        user_D_size = user_D.size();
        user_remove_D_size = user_remove_D.size();

        // Log the updated dictionary sizes
        print("user_D_size", user_D_size);
        print("user_remove_D_size", user_remove_D_size);
    }

    inline void update_user_D_from_raw_dict(const std::vector<std::pair<std::wstring, std::wstring>>& user_dict) {
        print("update_user_D_from_raw_dict called");
        user_D = Load_user_D_DataFromRawDict(user_dict);
        user_D_size = user_D.size();
    }

    inline void update_user_D_from_raw_dict_acc(const std::vector<std::tuple<std::wstring, std::wstring, std::wstring>>& user_dict) {
        print("update_user_D_from_raw_dict called");
        user_D = Load_user_D_DataFromRawDict_acc(user_dict);
        user_D_size = user_D.size();
    }
    inline void add_to_user_D(const std::wstring& word, const std::wstring& yomi, 
                             const std::string& dict_pitch = "", 
                             const std::string& acc_pitch = "", 
                             int onkun_idx = 0) {
        // user_Dが空の場合は初期化
        if (user_D.empty()) {
            user_D = total_D_type();
        }
        
        // 指定された単語がすでに存在するかチェック
        if (user_D.find(word) == user_D.end()) {
            user_D[word] = std::vector<std::tuple<std::wstring, std::string, std::string, int>>();
        }
        
        // 新しい読み方を追加
        user_D[word].emplace_back(yomi, dict_pitch, acc_pitch, onkun_idx);
        
        // サイズを更新
        user_D_size = user_D.size();
        
        // ログ出力
        std::wcout << L"user_Dに" << word << L" : " << yomi << L"を追加しました" << std::endl;
    }


    std::string japa_D_path;
    std::string alpha_yomi_D_path;
    std::string yomi_D_path;
    std::string hinshi_D_path;
    std::string total_D_path;
    std::string pitch_D_path;
    std::string kouho_D_path;
    std::string suusi_D_path;
    std::string weight_D_path;
    std::string emotion_D_path;
    std::string user_D_path;
    std::string name_D_path;
    std::string user_remove_D_path;

    normal_D_type japa_D;
    normal_D_type alpha_yomi_D;
    normal_D_type yomi_D;
    normal_D_type hinshi_D;
    total_D_type total_D;
    normal_D_type pitch_D;
    kouho_D_type kouho_D;
    suusi_D_type suusi_D;
    weight_D_type weight_D;
    normal_D_type emo_D;

    total_D_type user_D;
    total_D_type name_D;
	total_D_type user_remove_D;

    size_t japa_D_size;
    size_t alpha_yomi_D_size;
    size_t yomi_D_size;
    size_t hinshi_D_size;
    size_t total_D_size;
    size_t pitch_D_size;
    size_t kouho_D_size;
    size_t suusi_D_size;
    size_t weight_D_size;
    size_t emo_D_size;

	size_t user_D_size;
	size_t user_remove_D_size;
};

// Implementation of process_word_for_lookup
// This replicates the logic from ProcessText::process_pre
inline std::wstring process_word_for_lookup(const std::wstring& word) {
    size_t original_length = word.length();
    
    // 改行を削除
    std::wstring cleaned_text = word;
    cleaned_text.erase(std::remove_if(cleaned_text.begin(), cleaned_text.end(),
        [](wchar_t c) { return c == L'\n' || c == L'\r'; }), cleaned_text.end());

    // Apply hankaku filter (this function is already available from text_utils.h)
    std::wstring processed_text = hankakuFilter(cleaned_text);
    
    // Replace certain characters to space
    static const std::unordered_set<wchar_t> replace_chars = {
        L'[', L'{', L'<', L'(', L'「', L'｛', L'【', L'『', L'（', L'［', L'〈', L'《', L'〔', L'«', L'‹', L'〘', L'〚', L'・', L'|', L' ',
        L']', L'}', L'>', L')', L'」', L'｝', L'】', L'』', L'）', L'］', L'〉', L'》', L'〕', L'»', L'›', L'〙', L'〛'
    };
    
    for (wchar_t& c : processed_text) {
        if (replace_chars.count(c)) {
            c = L'、';
        }
    }

    if (!processed_text.empty() && processed_text[0] == L'、') {
        processed_text = processed_text.substr(1);
    }

    if (!processed_text.empty() && processed_text.back() != L'。' &&
        processed_text.back() != L'?' && processed_text.back() != L'、') {
        processed_text += L'。';
    }

    // Resize back to original length as requested
    if (processed_text.length() > original_length) {
        processed_text.resize(original_length);
    }

    return processed_text;
}