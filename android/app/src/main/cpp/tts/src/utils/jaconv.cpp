#include "jaconv.hpp"

std::u16string utf8_to_utf16(const std::string& utf8_str) {
    std::wstring_convert<std::codecvt_utf8_utf16<char16_t>,char16_t> convert;
    return convert.from_bytes(utf8_str);
}

std::string utf16_to_utf8(const std::u16string& utf16_str) {
    std::wstring_convert<std::codecvt_utf8_utf16<char16_t>,char16_t> convert;
    return convert.to_bytes(utf16_str);
}

namespace jaconv {

    std::wstring hira2kata(const std::wstring& input) {
        //std::wstring utf16_input = utf8_to_utf16(input);
        std::wstring utf16_output;
        for (const wchar_t& c : input) {
            if (c >= L'ぁ' && c <= L'ゖ') {
                utf16_output += c + (L'ァ' - L'ぁ');
            } else {
                utf16_output += c;
            }
        }
        return utf16_output;
    }

    std::wstring kata2hira(const std::wstring& input) {
        //std::wstring utf16_input = utf8_to_utf16(input);
        std::wstring utf16_output;
        for (const wchar_t& c : input) {
            if (c >= L'ァ' && c <= L'ヶ') {
                utf16_output += c - (L'ァ' - L'ぁ');
            } else {
                utf16_output += c;
            }
        }
        return utf16_output;
    }

    std::wstring alphabet2kana(const std::wstring& input) {
        std::wstring output;
        for (const wchar_t& c : input) {
            if (c >= L'a' && c <= L'z') {
                output += hira2kata(std::wstring(1, c));
            } else if (c >= L'A' && c <= L'Z') {
                output += kata2hira(std::wstring(1, c));
            } else {
                output += c;
            }
        }
        return output;
    }
}