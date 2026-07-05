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

#include <openssl/aes.h>
#include <openssl/rand.h>

using json = nlohmann::json;
// Define the object type
using normal_D_type = std::unordered_map<std::wstring, int>;
using total_D_type = std::unordered_map<std::wstring, std::vector<std::tuple<std::wstring, std::string, std::string, int>>>;
using kouho_D_type = std::unordered_map<std::wstring, std::set<std::wstring>>;
using suusi_D_type = std::unordered_map<std::wstring, std::vector<std::tuple<std::wstring, std::wstring>>>;
using weight_D_type = std::unordered_map<std::wstring, float>;

inline std::vector<unsigned char> load_file(const std::string& path) {
    std::ifstream file(path, std::ios::binary);
    return std::vector<unsigned char>((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
}

inline std::vector<unsigned char> decrypt_aes(const std::vector<unsigned char>& encrypted_data, const std::vector<unsigned char>& key) {
    std::vector<unsigned char> decrypted_data(encrypted_data.size() - AES_BLOCK_SIZE);
    AES_KEY decryptKey;
    AES_set_decrypt_key(key.data(), 256, &decryptKey);

    AES_cbc_encrypt(encrypted_data.data() + AES_BLOCK_SIZE, decrypted_data.data(),
                    encrypted_data.size() - AES_BLOCK_SIZE, &decryptKey,
                    const_cast<unsigned char*>(encrypted_data.data()), AES_DECRYPT);
    
    return decrypted_data;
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
        
        std::getline(linestream, japa, ',');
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
        
        std::getline(linestream, japa, ',');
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
        
        std::getline(linestream, japa, ',');
        std::getline(linestream, hira, ',');
        std::getline(linestream, dict_pitch, ',');
        std::getline(linestream, acc_pitch, ',');
        linestream >> onkun_idx;

        data[StringToWString(japa)].emplace_back(StringToWString(hira), dict_pitch, acc_pitch, onkun_idx);
    }

    return data;
}

inline kouho_D_type Load_kouho_D_DataFromCSV(const std::string& filePath) {
    kouho_D_type data;
    std::ifstream file(filePath);
    std::string line;

    while (std::getline(file, line)) {
        std::stringstream linestream(line);
        std::string japa, hira;
        
        std::getline(linestream, japa, ',');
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
        
        std::getline(linestream, japa, ',');
        std::getline(linestream, hira, ',');
        // std::getline(linestream, yomi_type, ',');
        linestream >> yomi_type;

        //data[StringToWString(japa)][StringToWString(hira)] = StringToWString(yomi_type);
		data[StringToWString(japa)].emplace_back(StringToWString(hira), StringToWString(yomi_type));
    }

    return data;
}
// Load user_D from CSV, ignoring the first line (header)
// Load user_D from CSV, ignoring the first line (header) and applying default values for missing fields
inline total_D_type Load_user_D_DataFromCSV(const std::string& filePath) {
    print("Load_user_D_DataFromCSV called");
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
        if (!std::getline(linestream, japa, ',') || !std::getline(linestream, hira, ',')) {
            continue;
        }

        // Try to extract dict_pitch, use default if it fails
        if (!std::getline(linestream, dict_pitch, ',')) {
            dict_pitch = "";  // Use '▁' of length equal to hira
        }

        // Try to extract acc_pitch, use default if it fails
        if (!std::getline(linestream, acc_pitch, ',')) {
            acc_pitch = "";  // Use '▁' of length equal to hira
        }

        // Try to extract onkun_idx, use 0 if it fails
        if (!(linestream >> onkun_idx)) {
            onkun_idx = 0;
        }
        print("japa",japa);
        print("hira",hira);
        print("dict_pitch",dict_pitch);
        print("acc_pitch",acc_pitch);

        // Add the extracted or default values to the data
        data[StringToWString(japa)].emplace_back(StringToWString(hira), dict_pitch, acc_pitch, onkun_idx);
    }

    return data;
}
inline total_D_type Load_user_D_DataFromRawDict(const std::vector<std::pair<std::wstring, std::wstring>>& user_dict) {
    print("Load_user_D_FromRawDict called");
    total_D_type data;

    for (const auto& entry : user_dict) {
        const std::wstring& japa = entry.first;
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
        const std::wstring& japa = std::get<0>(entry);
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
        if (!std::getline(linestream, japa, ',') || !std::getline(linestream, hira, ',')) {
            continue;
        }

        // Try to extract dict_pitch, use default if it fails
        if (!std::getline(linestream, dict_pitch, ',')) {
            dict_pitch = "";  // Use '▁' of length equal to hira
        }

        // Try to extract acc_pitch, use default if it fails
        if (!std::getline(linestream, acc_pitch, ',')) {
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
// inline user_D_type Load_user_D_DataFromCSV(const std::string& filePath) {
//     print("Load_user_D_DataFromCSV called");
//     user_D_type data;
//     std::ifstream file(filePath);
//     std::string line;

//     // Skip the first line (header)
//     std::getline(file, line);

//     // Read the remaining lines
//     while (std::getline(file, line)) {
//         std::stringstream linestream(line);
//         std::string key, value;
        
//         std::getline(linestream, key, ',');
//         std::getline(linestream, value, ',');
//         print("key", key);
//         print("value", value);

//         data[StringToWString(key)] = StringToWString(value);
//     }

//     return data;
// }

// // Load user_remove_D from CSV, ignoring the first line (header)
// inline user_D_type Load_user_remove_D_DataFromCSV(const std::string& filePath) {
//     user_D_type data;
//     std::ifstream file(filePath);
//     std::string line;

//     // Skip the first line (header)
//     std::getline(file, line);

//     // Read the remaining lines
//     while (std::getline(file, line)) {
//         std::stringstream linestream(line);
//         std::string key, value;

//         std::getline(linestream, key, ',');
//         std::getline(linestream, value, ',');

//         data[StringToWString(key)] = StringToWString(value);
//     }

//     return data;
// }

// 各辞書型ごとに復号関数を定義
inline normal_D_type Load_normal_D_DataFromEncryptedCSV(const std::string& filePath, const std::string& keyPath) {
    auto encrypted_data = load_file(filePath);
    auto key = load_file(keyPath);

    auto decrypted_data = decrypt_aes(encrypted_data, key);

    normal_D_type data;
    std::string decrypted_str(decrypted_data.begin(), decrypted_data.end());
    std::stringstream ss(decrypted_str);
    std::string line;

    while (std::getline(ss, line)) {
        std::stringstream linestream(line);
        std::string japa;
        int idx;
        
        std::getline(linestream, japa, ',');
        linestream >> idx;

        data[StringToWString(japa)] = idx;
    }

    return data;
}

inline weight_D_type Load_weight_D_DataFromEncryptedCSV(const std::string& filePath, const std::string& keyPath) {
    auto encrypted_data = load_file(filePath);
    auto key = load_file(keyPath);

    auto decrypted_data = decrypt_aes(encrypted_data, key);

    weight_D_type data;
    std::string decrypted_str(decrypted_data.begin(), decrypted_data.end());
    std::stringstream ss(decrypted_str);
    std::string line;

    while (std::getline(ss, line)) {
        std::stringstream linestream(line);
        std::string japa;
        float val;
        
        std::getline(linestream, japa, ',');
        linestream >> val;

        data[StringToWString(japa)] = val;
    }

    return data;
}

inline total_D_type Load_total_D_DataFromEncryptedCSV(const std::string& filePath, const std::string& keyPath) {
    auto encrypted_data = load_file(filePath);
    auto key = load_file(keyPath);

    auto decrypted_data = decrypt_aes(encrypted_data, key);

    total_D_type data;
    std::string decrypted_str(decrypted_data.begin(), decrypted_data.end());
    std::stringstream ss(decrypted_str);
    std::string line;

    while (std::getline(ss, line)) {
        std::stringstream linestream(line);
        std::string japa, hira, dict_pitch, acc_pitch;
        int onkun_idx;
        
        std::getline(linestream, japa, ',');
        std::getline(linestream, hira, ',');
        std::getline(linestream, dict_pitch, ',');
        std::getline(linestream, acc_pitch, ',');
        linestream >> onkun_idx;

        data[StringToWString(japa)].emplace_back(StringToWString(hira), dict_pitch, acc_pitch, onkun_idx);
    }

    return data;
}

inline kouho_D_type Load_kouho_D_DataFromEncryptedCSV(const std::string& filePath, const std::string& keyPath) {
    auto encrypted_data = load_file(filePath);
    auto key = load_file(keyPath);

    auto decrypted_data = decrypt_aes(encrypted_data, key);

    kouho_D_type data;
    std::string decrypted_str(decrypted_data.begin(), decrypted_data.end());
    std::stringstream ss(decrypted_str);
    std::string line;

    while (std::getline(ss, line)) {
        std::stringstream linestream(line);
        std::string japa, hira;
        
        std::getline(linestream, japa, ',');
        linestream >> hira;

        data[StringToWString(japa)].insert(StringToWString(hira));
    }

    return data;
}

inline suusi_D_type Load_suusi_D_DataFromEncryptedCSV(const std::string& filePath, const std::string& keyPath) {
    auto encrypted_data = load_file(filePath);
    auto key = load_file(keyPath);

    auto decrypted_data = decrypt_aes(encrypted_data, key);

    suusi_D_type data;
    std::string decrypted_str(decrypted_data.begin(), decrypted_data.end());
    std::stringstream ss(decrypted_str);
    std::string line;

    while (std::getline(ss, line)) {
        std::stringstream linestream(line);
        std::string japa, hira, yomi_type;
        
        std::getline(linestream, japa, ',');
        std::getline(linestream, hira, ',');
        linestream >> yomi_type;

        data[StringToWString(japa)].emplace_back(StringToWString(hira), StringToWString(yomi_type));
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

class Dicts {
public:
    Dicts(const nlohmann::json& hp_dict) {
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

        if (hp_dict.contains("user_remove_dict_path") && !hp_dict["user_remove_dict_path"].is_null()) {
            print("user_remove_dict_path found");
            user_remove_D_path = hp_dict["user_remove_dict_path"];
        } else {
            print("user_remove_dict_path not found");
            user_remove_D_path = "";  // Use empty string if no path is provided
        }

        std::cout << "loading dicts...." << std::endl;

        // 各辞書を暗号化ファイルから復号してロードする
        japa_D = Load_normal_D_DataFromEncryptedCSV(japa_D_path + ".enc", japa_D_path + ".key");
        alpha_yomi_D = Load_normal_D_DataFromEncryptedCSV(alpha_yomi_D_path + ".enc", alpha_yomi_D_path + ".key");
        yomi_D = Load_normal_D_DataFromEncryptedCSV(yomi_D_path + ".enc", yomi_D_path + ".key");
        hinshi_D = Load_normal_D_DataFromEncryptedCSV(hinshi_D_path + ".enc", hinshi_D_path + ".key");
        total_D = Load_total_D_DataFromEncryptedCSV(total_D_path + ".enc", total_D_path + ".key");
        pitch_D = Load_normal_D_DataFromEncryptedCSV(pitch_D_path + ".enc", pitch_D_path + ".key");
        kouho_D = Load_kouho_D_DataFromEncryptedCSV(kouho_D_path + ".enc", kouho_D_path + ".key");
        suusi_D = Load_suusi_D_DataFromEncryptedCSV(suusi_D_path + ".enc", suusi_D_path + ".key");
        weight_D = Load_weight_D_DataFromEncryptedCSV(weight_D_path + ".enc", weight_D_path + ".key");
        emo_D = Load_normal_D_DataFromEncryptedCSV(emotion_D_path + ".enc", emotion_D_path + ".key");
        // Load user_D if path is provided
        if (!user_D_path.empty()) {
            user_D = Load_user_D_DataFromCSV(user_D_path);
        }

        // Load user_remove_D if path is provided and remove entries from total_D
        if (!user_remove_D_path.empty()) {
            user_remove_D = Load_user_remove_D_DataFromCSV(user_remove_D_path);
            std::cout << "Removing entries from total_D based on user_remove_D..." << std::endl;
            remove_from_total_D(total_D, user_remove_D);
        }
        std::cout << "Done." << std::endl;

        // 各辞書のサイズを計算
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

        // ロードされた辞書のサイズを出力
        print("japa_D_size", japa_D_size);
        print("alpha_yomi_D_size", alpha_yomi_D_size);
        print("yomi_D_size", yomi_D_size);
        print("hinshi_D_size", hinshi_D_size);
        print("total_D_size", total_D_size);
        print("pitch_D_size", pitch_D_size);
        print("kouho_D_size", kouho_D_size);
        print("suusi_D_size", suusi_D_size);
        print("weight_D_size", weight_D_size);
        print("emo_D_size", emo_D_size);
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
            user_D = Load_user_D_DataFromCSV(user_D_path);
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