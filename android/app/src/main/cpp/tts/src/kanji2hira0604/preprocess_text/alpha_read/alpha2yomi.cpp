#include "alpha2yomi.h"

AlphaToYomi::AlphaToYomi(const std::string& alkana_dict_path, const std::string& e2k_dict_path)
: alphaReg(L"^[a-zA-Z]+$"), upperReg(L"^[A-Z]+$")
, alkana(alkana_dict_path)
, e2k(e2k_dict_path) 
{
}

bool AlphaToYomi::isupper(wstring s) {
    return regex_match(s, upperReg);
}

bool AlphaToYomi::isalpha(wstring s) {
    return regex_match(s, alphaReg);
}

wstring AlphaToYomi::alphaWord2kataWord(wstring w_word) {
    string word = wstr_to_utf8(w_word);
    if (isupper(w_word)) {
        // assume already in katakana
        return utf8_to_wstr(e2k.convert_naive(word));
    }
    string kana = alkana.get_kana(word);
    if (kana != "") {
        if (isalpha(utf8_to_wstr(kana))) {
            return utf8_to_wstr("");
        } else {
            return utf8_to_wstr(kana);
        }
    } else {
        string kata = e2k.convert(word);
        if (kata != "ERROR 辞書にありません") {
            return utf8_to_wstr(kata);
        } else {
            return utf8_to_wstr("");
        }
    }
}

wstring AlphaToYomi::alpha2kata(wstring w_str) {
    wstring resStr = L"";
    wstring tmpAlpha = L"";
    w_str += L"|";
    for (wchar_t s : w_str) {
        std::wstring s_wstr(1,s);
        if (isalpha(s_wstr)) {
            if (isupper(s_wstr)) {
                if (isupper(tmpAlpha)) {
                    tmpAlpha += s;
                } else {
                    resStr += alphaWord2kataWord(tmpAlpha);
                    tmpAlpha = wstring(1, s);
                }
            } else {
                if (tmpAlpha.length() >= 2 && isupper(tmpAlpha)) {
                    resStr += alphaWord2kataWord(tmpAlpha);
                    tmpAlpha = wstring(1, s);
                } else {
                    tmpAlpha += s;
                }
            }
        } else {
            resStr += alphaWord2kataWord(tmpAlpha);
            tmpAlpha = L"";
            resStr += s;
        }
    }
    return resStr.substr(0, resStr.length() - 1);
}

wstring AlphaToYomi::alpha2yomi(wstring w_str) {
    wstring resStr = L"";
    wstring tmpAlpha = L"";
    w_str += L"|";
    for (wchar_t s : w_str) {
        std::wstring s_wstr(1,s);
        if (isalpha(s_wstr)) {
            if (isupper(s_wstr)) {
                if (isupper(tmpAlpha)) {
                    tmpAlpha += s;
                } else {
                    resStr += alphaWord2kataWord(tmpAlpha);
                    tmpAlpha = wstring(1, s);
                }
            } else {
                if (tmpAlpha.length() >= 2 && isupper(tmpAlpha)) {
                    resStr += alphaWord2kataWord(tmpAlpha);
                    tmpAlpha = wstring(1, s);
                } else {
                    tmpAlpha += s;
                }
            }
        } else {
            resStr += alphaWord2kataWord(tmpAlpha);
            tmpAlpha = L"";
            resStr += s;
        }
    }
    return resStr.substr(0, resStr.length() - 1);
}