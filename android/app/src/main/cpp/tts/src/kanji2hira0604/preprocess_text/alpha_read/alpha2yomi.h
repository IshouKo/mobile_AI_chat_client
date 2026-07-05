#ifndef ALPHA_TO_KANA_H
#define ALPHA_TO_KANA_H
#pragma once

#include <regex>
#include <string>
#include <locale>
#include <codecvt>

#include "alkana.hpp"
#include <jaconv.hpp>
#include "english_to_kana.hpp"
#include <text_utils.h>

using namespace std;

class AlphaToYomi {
private:
    wregex alphaReg;
    wregex upperReg;
    EnglishToKana e2k;
    AlkanaConverter alkana;

    bool isupper(wstring s);
    bool isalpha(wstring s);
    wstring alphaWord2kataWord(wstring w_word);

public:
    AlphaToYomi(const std::string& alkana_dict_path, const std::string& e2k_dict_path);
    wstring alpha2kata(wstring w_str);
    wstring alpha2yomi(wstring w_str);
};

#endif // ALPHA_TO_KANA_H