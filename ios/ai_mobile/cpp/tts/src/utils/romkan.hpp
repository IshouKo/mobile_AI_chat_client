#pragma once
#include <iostream>
#include <map>
#include <string>
#include <locale>
#include <codecvt>
#include <text_utils.h>

namespace romkan {
    std::string katakanaToRomaji(const std::string& katakana);
    std::string romajiToKatakana(const std::string& romaji);
    std::string to_roma(const std::string& katakana);
    std::string to_katakana(const std::string& romaji);
}