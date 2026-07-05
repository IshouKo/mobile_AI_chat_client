#pragma once
#include <iostream>
#include <string>
#include <locale>
#include <codecvt>

std::u16string utf8_to_utf16(const std::string& utf8_str);
std::string utf16_to_utf8(const std::u16string& utf16_str);

namespace jaconv {
    std::wstring hira2kata(const std::wstring& input);
    std::wstring kata2hira(const std::wstring& input);
    std::wstring alphabet2kana(const std::wstring& input);
}