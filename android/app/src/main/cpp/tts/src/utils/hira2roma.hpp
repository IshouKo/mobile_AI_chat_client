#ifndef CONVERTER_HPP
#define CONVERTER_HPP
#pragma once
#include <string>
#include <vector>
#include <iostream>
#include <memory>
#include <queue>
#include <sys/types.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <sys/stat.h>
#include <algorithm>
#include <stdio.h>
#include <stdlib.h>
#include <iostream>
#include <string>
#include <vector>
#include <unordered_map>
#include <algorithm>
#include <romkan.hpp>
#include <text_utils.h>
// #include "../include/jaconv.hpp"
// #include "../include/text_utils.h"

class Converter {
public:
    Converter() {
        init_romkan_table();
    }

    std::wstring hira2roma(const std::wstring& hira) {
        std::string hira_copy = wstr_to_utf8(hira);
        replace_all(hira_copy, "ん", "N");
        replace_all(hira_copy, "っ", "Q");
        replace_all(hira_copy, "ン", "N");
        replace_all(hira_copy, "ッ", "Q");
        replace_all(hira_copy, "、", ",");
        replace_all(hira_copy, "。", ".");
        replace_all(hira_copy, "「", "[");
        replace_all(hira_copy, "」", "]");
        replace_all(hira_copy, "ヅ", "ズ");
        replace_all(hira_copy, "づ", "ず");
        replace_all(hira_copy, "ヂ", "ジ");
        replace_all(hira_copy, "ぢ", "じ");

        //std::string kata = jaconv::hira2kata(hira_copy);
        std::string roma = romkan::to_roma(hira_copy);

        if (roma.find('-') != std::string::npos) {
            for (size_t idx = 1; idx < roma.size(); ++idx) {
                if (roma[idx] == '-') {
                    char pre = roma[idx - 1];
                    if (is_vowel(pre)) {
                        roma[idx] = pre;
                    } else if (pre == '*') {
                        roma[idx] = roma[idx - 2];
                    }
                }
            }
        }
        return utf8_to_wstr(roma);
    }

    // std::wstring roma2hira(const std::wstring& roma) {
    //     std::string roma_copy = wstr_to_utf8(roma);
    //     replace_all(roma_copy, "N", "ん");
    //     replace_all(roma_copy, "Q", "っ");
    //     replace_all(roma_copy, "N", "ン");
    //     replace_all(roma_copy, "Q", "ッ");
    //     replace_all(roma_copy, ",", "、");
    //     replace_all(roma_copy, ".", "。");
    //     replace_all(roma_copy, "[","「");
    //     replace_all(roma_copy, "]","」");
    //     // replace_all(roma_copy, "ヅ", "ズ");
    //     // replace_all(roma_copy, "づ", "ず");
    //     // replace_all(roma_copy, "ヂ", "ジ");
    //     // replace_all(roma_copy, "ぢ", "じ");
    
    //     std::string kata = romkan::to_katakana(roma_copy);
        
    //     std::string hira = jaconv::kata2hira(kata);

    //     return utf8_to_wstr(hira);
    // }

    // std::wstring roma2kata(const std::string& roma) {
    //     std::string roma_copy = roma;
    //     replace_all(roma_copy, "N", "ん");
    //     replace_all(roma_copy, "Q", "っ");
    //     replace_all(roma_copy, "N", "ン");
    //     replace_all(roma_copy, "Q", "ッ");
    //     replace_all(roma_copy, ",", "、");
    //     replace_all(roma_copy, ".", "。");
    //     replace_all(roma_copy, "[","「");
    //     replace_all(roma_copy, "]","」");
    //     // replace_all(roma_copy, "ヅ", "ズ");
    //     // replace_all(roma_copy, "づ", "ず");
    //     // replace_all(roma_copy, "ヂ", "ジ");
    //     // replace_all(roma_copy, "ぢ", "じ");

    //     std::string kata = romkan::to_katakana(roma_copy);
    //     kata = jaconv::hira2kata(kata);

    //     return utf8_to_wstr(kata);
    // }

private:
    void init_romkan_table() {
        // Add romkan table initialization code here
    }

    void replace_all(std::string& str, const std::string& from, const std::string& to) {
        size_t pos = 0;
        while ((pos = str.find(from, pos)) != std::string::npos) {
            str.replace(pos, from.length(), to);
            pos += to.length();
        }
    }

    bool is_vowel(char c) {
        return c == 'a' || c == 'i' || c == 'u' || c == 'e' || c == 'o';
    }
};


// int main() {
//     Converter converter;

//     std::string hiraInput = "あいうえお こんにちは ん っ　、。「」ヅづヂぢ-あ*-";
//     std::wstring romaHiraInput = L"aiueo koNnichiha,N Q　NQ,.[]";
//     std::string romaInput = "aiueo koNnichiha,N Q　NQ,.[]";

//     std::string romaOutput = converter.hira2roma(hiraInput);
//     std::wstring hiraOutput = converter.roma2hira(romaHiraInput);
//     std::wstring kataOutput = converter.roma2kata(romaInput);

//     std::cout << "hira2roma: " << romaOutput << std::endl;
//     std::wcout << L"roma2hira: " << hiraOutput << std::endl;
//     std::wcout << L"roma2kata: " << kataOutput << std::endl;


//     return 0;
// }

#endif // CONVERTER_H




