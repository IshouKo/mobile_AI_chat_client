#pragma once
#include <iostream>
#include <fstream>
#include <string>
#include <unordered_map>
#include <algorithm>

class AlkanaConverter {
public:
    AlkanaConverter(const std::string& filePath) {
        load_dictionary(filePath);
    }

    std::string get_kana(const std::string& input) const {
        std::string lowercase_input = to_lowercase(input);
        auto it = data.find(lowercase_input);
        return (it != data.end()) ? it->second : "";
    }

private:
    std::unordered_map<std::string, std::string> data;

    void load_dictionary(const std::string& filePath) {
        std::ifstream file(filePath);
        if (!file.is_open()) {
            std::cerr << "ファイルを開けませんでした: " << filePath << std::endl;
            return;
        }
        
        std::string line;
        while (std::getline(file, line)) {
            std::size_t pos = line.find(',');
            if (pos != std::string::npos) {
                std::string key = line.substr(0, pos);
                std::string value = line.substr(pos + 1);
                data[key] = value;
            }
        }
        file.close();
    }

    std::string to_lowercase(const std::string& str) const {
        std::string result;
        result.reserve(str.size());
        for (char c : str) {
            result += std::tolower(c);
        }
        return result;
    }
};
