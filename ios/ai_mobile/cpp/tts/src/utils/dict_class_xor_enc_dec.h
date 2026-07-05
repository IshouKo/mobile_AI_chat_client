#pragma once
#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <unordered_map>
#include <set>
#include <tuple>
#include <nlohmann/json.hpp>
#include <locale>
#include <codecvt>
#include <print.h>

using json = nlohmann::json;
using normal_D_type = std::unordered_map<std::wstring, int>;
using total_D_type = std::unordered_map<std::wstring, std::vector<std::tuple<std::wstring, std::string, std::string, int>>>;
using kouho_D_type = std::unordered_map<std::wstring, std::set<std::wstring>>;
using suusi_D_type = std::unordered_map<std::wstring, std::vector<std::tuple<std::wstring, std::wstring>>>;
using weight_D_type = std::unordered_map<std::wstring, float>;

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
inline std::string WStringToString(const std::wstring& wstr) {
    std::wstring_convert<std::codecvt_utf8<wchar_t>> converter;
    return converter.to_bytes(wstr);
}

// 簡単なXOR暗号化/復号化関数
inline std::string xor_encrypt_decrypt(const std::string& content, const std::string& key) {
    print("xor_encrypt_decrypt called");
    std::string output = content;
    for (size_t i = 0; i < content.size(); ++i) {
        output[i] = content[i] ^ key[i % key.size()];
    }
    print("output size:",output.size());
    return output;
}

inline std::string add_subtract_encrypt(const std::string& content, const std::string& key) {
    std::string output = content;
    for (size_t i = 0; i < content.size(); ++i) {
        // 暗号化/復号化をキーに従って足し引きする
        output[i] = content[i] + key[i % key.size()];
    }
    return output;
}

inline std::string add_subtract_decrypt(const std::string& encrypted, const std::string& key) {
    std::string output = encrypted;
    for (size_t i = 0; i < encrypted.size(); ++i) {
        // 復号化は暗号化時の反対にキーを引く
        output[i] = encrypted[i] - key[i % key.size()];
    }
    return output;
}

// ファイルを暗号化する関数
inline void encrypt_csv(const std::string& filePath, const std::string& key) {
    std::ifstream inFile(filePath, std::ios::binary);
    std::stringstream buffer;
    buffer << inFile.rdbuf();
    std::string content = buffer.str();
    std::string encrypted_content = xor_encrypt_decrypt(content, key);
    
    std::ofstream outFile(filePath + ".enc", std::ios::binary);
    outFile << encrypted_content;
}

// ファイルを復号化する関数
inline std::string decrypt_csv(const std::string& filePath, const std::string& keyFilePath) {
    print("decrypt_csv called");
    // Read the encrypted content from the file
    std::ifstream inFile(filePath, std::ios::binary);
    if (!inFile.is_open()) {
        throw std::runtime_error("Failed to open the encrypted file.");
    }

    std::stringstream buffer;
    buffer << inFile.rdbuf();
    std::string encrypted_content = buffer.str();
    print("encrypted_content size : ",encrypted_content.size());

    // Read the key from the key file
    print("keyFile",keyFilePath);
    std::ifstream keyFile(keyFilePath);
    if (!keyFile.is_open()) {
        throw std::runtime_error("Failed to open the key file.");
    }

    std::stringstream keyBuffer;
    keyBuffer << keyFile.rdbuf();
    std::string key = keyBuffer.str();
    print("key size : ",key.size());

    // Decrypt the content using the key
    return add_subtract_decrypt(encrypted_content, key);
    //return xor_encrypt_decrypt(encrypted_content, key);
}

// ファイルを復号化する関数
// inline std::wstring decrypt_csv(const std::string& filePath, const std::string& keyFilePath) {
//     std::cout << "decrypt_csv called" << std::endl;

//     // Read the encrypted content from the file
//     std::wifstream inFile(filePath, std::ios::binary);
//     if (!inFile.is_open()) {
//         throw std::runtime_error("Failed to open the encrypted file.");
//     }

//     std::wstringstream buffer;
//     buffer << inFile.rdbuf();
//     std::wstring encrypted_content = buffer.str();
//     std::wcout << L"encrypted_content size: " << encrypted_content.size() << std::endl;

//     // Read the key from the key file
//     std::cout << "keyFile: " << keyFilePath << std::endl;
//     std::wifstream keyFile(keyFilePath);
//     if (!keyFile.is_open()) {
//         throw std::runtime_error("Failed to open the key file.");
//     }

//     std::wstringstream keyBuffer;
//     keyBuffer << keyFile.rdbuf();
//     std::wstring key = keyBuffer.str();
//     std::wcout << L"key size: " << key.size() << std::endl;

//     // Decrypt the content using the key
//     return xor_encrypt_decrypt(encrypted_content, key);
// }

// // キーファイルを読み込む関数
// inline std::string load_key(const std::string& keyFilePath) {
//     std::ifstream keyFile(keyFilePath);
//     std::string key;
//     std::getline(keyFile, key);
//     return key;
// }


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


// 復号化された内容から辞書をロードする関数
inline normal_D_type Load_normal_D_DataFromDecryptedCSV(const std::string& decrypted_content) {
    normal_D_type data;
    std::stringstream linestream(decrypted_content);
    std::string line;
    
    while (std::getline(linestream, line)) {
        std::stringstream lineStream(line);
        std::string japa;
        int idx;
        
        std::getline(lineStream, japa, ',');
        print("getline done",japa);
        lineStream >> idx;
        print("idx done",idx);

        data[StringToWString(japa)] = idx;
    }

    return data;
}

inline weight_D_type Load_weight_D_DataFromDecryptedCSV(const std::string& decrypted_content) {
    weight_D_type data;
    std::stringstream linestream(decrypted_content);
    std::string line;
    
    while (std::getline(linestream, line)) {
        std::stringstream lineStream(line);
        std::string japa;
        float val;
        
        std::getline(lineStream, japa, ',');
        lineStream >> val;

        data[StringToWString(japa)] = val;
    }

    return data;
}

inline total_D_type Load_total_D_DataFromDecryptedCSV(const std::string& decrypted_content) {
    total_D_type data;
    std::stringstream linestream(decrypted_content);
    std::string line;

    while (std::getline(linestream, line)) {
        std::stringstream lineStream(line);
        std::string japa, hira, dict_pitch, acc_pitch;
        int onkun_idx;

        std::getline(lineStream, japa, ',');
        std::getline(lineStream, hira, ',');
        std::getline(lineStream, dict_pitch, ',');
        std::getline(lineStream, acc_pitch, ',');
        lineStream >> onkun_idx;

        data[StringToWString(japa)].emplace_back(StringToWString(hira), dict_pitch, acc_pitch, onkun_idx);
    }

    return data;
}

inline kouho_D_type Load_kouho_D_DataFromDecryptedCSV(const std::string& decrypted_content) {
    kouho_D_type data;
    std::stringstream linestream(decrypted_content);
    std::string line;

    while (std::getline(linestream, line)) {
        std::stringstream lineStream(line);
        std::string japa, hira;

        std::getline(lineStream, japa, ',');
        lineStream >> hira;
        data[StringToWString(japa)].insert(StringToWString(hira));
    }

    return data;
}

inline suusi_D_type Load_suusi_D_DataFromDecryptedCSV(const std::string& decrypted_content) {
    suusi_D_type data;
    std::stringstream linestream(decrypted_content);
    std::string line;

    while (std::getline(linestream, line)) {
        std::stringstream lineStream(line);
        std::string japa, hira, yomi_type;

        std::getline(lineStream, japa, ',');
        std::getline(lineStream, hira, ',');
        lineStream >> yomi_type;

        data[StringToWString(japa)].emplace_back(StringToWString(hira), StringToWString(yomi_type));
    }
    return data;
}

// inline normal_D_type Load_normal_D_DataFromDecryptedCSV(const std::wstring& decrypted_content) {
//     normal_D_type data;
//     std::wstringstream linestream(decrypted_content);
//     std::wstring line;
    
//     while (std::getline(linestream, line)) {
//         std::wstringstream lineStream(line);
//         std::wstring japa;
//         int idx;
        
//         std::getline(lineStream, japa, L',');
//         std::wcout << L"getline done: " << japa << std::endl;
//         lineStream >> idx;
//         std::wcout << L"idx done: " << idx << std::endl;

//         data[japa] = idx;
//     }

//     return data;
// }

// inline weight_D_type Load_weight_D_DataFromDecryptedCSV(const std::wstring& decrypted_content) {
//     weight_D_type data;
//     std::wstringstream linestream(decrypted_content);
//     std::wstring line;
    
//     while (std::getline(linestream, line)) {
//         std::wstringstream lineStream(line);
//         std::wstring japa;
//         float val;
        
//         std::getline(lineStream, japa, L',');
//         lineStream >> val;

//         data[japa] = val;
//     }

//     return data;
// }

// inline total_D_type Load_total_D_DataFromDecryptedCSV(const std::wstring& decrypted_content) {
//     total_D_type data;
//     std::wstringstream linestream(decrypted_content);
//     std::wstring line;

//     while (std::getline(linestream, line)) {
//         std::wstringstream lineStream(line);
//         std::wstring japa, hira, dict_pitch, acc_pitch;
//         int onkun_idx;

//         std::getline(lineStream, japa, L',');
//         std::getline(lineStream, hira, L',');
//         std::getline(lineStream, dict_pitch, L',');
//         std::getline(lineStream, acc_pitch, L',');
//         lineStream >> onkun_idx;

//         data[japa].emplace_back(hira, WStringToString(dict_pitch), WStringToString(acc_pitch), onkun_idx);
//     }

//     return data;
// }

// inline kouho_D_type Load_kouho_D_DataFromDecryptedCSV(const std::wstring& decrypted_content) {
//     kouho_D_type data;
//     std::wstringstream linestream(decrypted_content);
//     std::wstring line;

//     while (std::getline(linestream, line)) {
//         std::wstringstream lineStream(line);
//         std::wstring japa, hira;

//         std::getline(lineStream, japa, L',');
//         std::getline(lineStream, hira);
//         data[japa].insert(hira);
//     }

//     return data;
// }

// inline suusi_D_type Load_suusi_D_DataFromDecryptedCSV(const std::wstring& decrypted_content) {
//     suusi_D_type data;
//     std::wstringstream linestream(decrypted_content);
//     std::wstring line;

//     while (std::getline(linestream, line)) {
//         std::wstringstream lineStream(line);
//         std::wstring japa, hira, yomi_type;

//         std::getline(lineStream, japa, L',');
//         std::getline(lineStream, hira, L',');
//         std::getline(lineStream, yomi_type);
        
//         data[japa].emplace_back(hira, yomi_type);
//     }
//     return data;
// }

// Dictsクラスのコンストラクタ
class Dicts {
public:
    Dicts(json hp_dict) {
        print("Dicts init called");

        std::vector<std::string> paths = {
            hp_dict["japa_dict_path"],
            hp_dict["alpha_yomi_dict_path"],
            hp_dict["yomi_dict_path"],
            hp_dict["hinshi_dict_path"],
            hp_dict["total_dict_path"],
            hp_dict["pitch_dict_path"],
            hp_dict["kouho_dict_path"],
            hp_dict["suusi_dict_path"],
            hp_dict["weight_dict_path"],
            hp_dict["emotion_dict_path"]
        };

		std::cout << "loading dicts...." << std::endl;

		// 各ファイルを復号化して辞書にロード
		for (const auto& path : paths) {
			// .encファイルのパスから.keyファイルのパスを取得
			std::string key_path = path;
			key_path.replace(key_path.find(".enc"), 4, ".key");

			//std::string key = load_key(key_path);
            //print("key",key);
			std::string decrypted_content = decrypt_csv(path, key_path);
            //print("decrypted_content",decrypted_content);

			// 辞書の種類に応じてロード関数を呼び出す
			if (path == hp_dict["japa_dict_path"]) {
				japa_D = Load_normal_D_DataFromDecryptedCSV(decrypted_content);
            }
			// } else if (path == hp_dict["alpha_yomi_dict_path"]) {
			// 	alpha_yomi_D = Load_normal_D_DataFromDecryptedCSV(decrypted_content);
			// } else if (path == hp_dict["yomi_dict_path"]) {
			// 	yomi_D = Load_normal_D_DataFromDecryptedCSV(decrypted_content);
			// } else if (path == hp_dict["hinshi_dict_path"]) {
			// 	hinshi_D = Load_normal_D_DataFromDecryptedCSV(decrypted_content);
			// } else if (path == hp_dict["total_dict_path"]) {
			// 	total_D = Load_total_D_DataFromDecryptedCSV(decrypted_content);
			// } else if (path == hp_dict["pitch_dict_path"]) {
			// 	pitch_D = Load_normal_D_DataFromDecryptedCSV(decrypted_content);
			// } else if (path == hp_dict["kouho_dict_path"]) {
			// 	kouho_D = Load_kouho_D_DataFromDecryptedCSV(decrypted_content);
			// } else if (path == hp_dict["suusi_dict_path"]) {
			// 	suusi_D = Load_suusi_D_DataFromDecryptedCSV(decrypted_content);
			// } else if (path == hp_dict["weight_dict_path"]) {
			// 	weight_D = Load_weight_D_DataFromDecryptedCSV(decrypted_content);
			// } else if (path == hp_dict["emotion_dict_path"]) {
			// 	emo_D = Load_normal_D_DataFromDecryptedCSV(decrypted_content);
			// }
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
};