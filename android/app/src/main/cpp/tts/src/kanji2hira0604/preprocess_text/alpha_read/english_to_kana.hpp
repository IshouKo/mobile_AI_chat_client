#ifndef ENGLISH_TO_KANA_HPP
#define ENGLISH_TO_KANA_HPP

#include <unordered_map>
#include <string>
#include <iostream>
#include <fstream>
#include <vector>
#include <algorithm>

using namespace std;

class EnglishToKana {

public:
    EnglishToKana(const string& path_to_cmu, bool log=false);
    char find_vowel(string text, int pos, int length);
    string convert(string word);
    string convert_naive(string english);

private:
    unordered_map<string, string> vowels;
    unordered_map<string, unordered_map<string, string>> kana_dic;
    unordered_map<string, string> baseKata_dict;
    unordered_map<string, vector<string>> eng_kana_dic_;

};

#endif /* ENGLISH_TO_KANA_HPP */
