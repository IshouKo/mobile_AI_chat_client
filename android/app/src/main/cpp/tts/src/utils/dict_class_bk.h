#pragma once
#include <iostream>
#include <fstream>
#include <nlohmann/json.hpp>
#include <print.h>

using json = nlohmann::json;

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
inline int accessDictInt(json dict, std::string key, int pad = 0) {
	// print("accessDict called");
	// print("key",key);
	try {
		return dict.at(key).get<int>();
	}
	catch (const json::out_of_range& e) {
		if (pad != 0) {
			return pad;
		}
		return dict.at("▁").get<int>();
	}
};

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

class Dicts {
public:
	Dicts(json hp_dict) {
		print("Dicts init called");
		japa_D_path = hp_dict["japa_dict_path"];
		print("japa_D_path", japa_D_path);
		alpha_yomi_D_path = hp_dict["alpha_yomi_dict_path"];
		yomi_D_path = hp_dict["yomi_dict_path"];
		hinshi_D_path = hp_dict["hinshi_dict_path"];
		total_D_path = hp_dict["total_dict_path"];
		pitch_D_path = hp_dict["pitch_dict_path"];
		kouho_D_path = hp_dict["kouho_dict_path"];
		suusi_D_path = hp_dict["suusi_dict_path"];
		weight_D_path = hp_dict["weight_dict_path"];
		emotion_D_path = hp_dict["emotion_dict_path"];
		//if (hp_dict.contains("user_dict_path"))
		//	user_D_path = hp_dict["user_dict_path"];
		//else
		//	user_D_path = nullptr;
		//if (hp_dict.contains("user_remove_dict_path"))
		//	user_remove_D_path = hp_dict["user_remove_dict_path"];
		//else
		//	user_remove_D_path = nullptr;


		std::cout << "loading dicts...." << std::endl;
		japa_D = load_dict(japa_D_path);
		alpha_yomi_D = load_dict(alpha_yomi_D_path);
		yomi_D = load_dict(yomi_D_path);
		hinshi_D = load_dict(hinshi_D_path);
		total_D = load_dict(total_D_path);
		pitch_D = load_dict(pitch_D_path);
		kouho_D = load_dict(kouho_D_path);
		suusi_D = load_dict(suusi_D_path);
		weight_D = load_dict(weight_D_path);
		emo_D = load_dict(emotion_D_path);
		//if (user_D_path.empty())
		//	user_D = nullptr;
		//else
		//	user_D = make_user_dict_from_csv(user_D_path);
		//if (user_remove_D_path != nullptr) {
		//	std::cout << "remove_from_total_D by user" << std::endl;
		//	remove_from_total_D();
		//}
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


		//user_D_size = (user_D != nullptr) ? user_D.size() : 0;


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

	json japa_D;
	json alpha_yomi_D;
	json yomi_D;
	json hinshi_D;
	json total_D;
	json pitch_D;
	json kouho_D;
	json suusi_D;
	json weight_D;
	json emo_D;

	json user_D;
	json user_remove_D;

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