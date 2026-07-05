#pragma once

#include <iostream>
#include <vector>
#include <string>
#include <unordered_map>
// #include <print.h>
#include <print.h>
#include <text_utils.h>
// #include <torch/torch.h>
#include <dict_class.h>
#include <phonetic_xml_parser.h>
#include "../kanji2hira0604/kanji2hira_keiyomi.h"
#include "../kanji2hira0604/kanji2hira_keibert.h"
#include "../kanji2hira0604/kanji2hira_base.h"
// #include <hira2roma/hira2roma.cpp>
#include <hira2roma.hpp>
#include "../pitch/pitch_trans/data_utils.h"
//#include "process_text_utils.h"

class ProcessText {
private:
    std::shared_ptr<Dicts> dicts;
    json hp;
    int japa_vocab_size;
    int alpha_yomi_vocab_size;
    int yomi_vocab_size;
    int hinshi_vocab_size;
    int pitch_vocab_size;
    std::string keitaiso_mode;


public:
    std::shared_ptr<Kanji2hiraerBase> kanji2hiraer;
    Converter conv;

    ProcessText(const std::shared_ptr<Dicts> dicts_, const json hp_);

    std::tuple<CustomTensor<int64_t>, CustomTensor<int64_t>, CustomTensor<int64_t>,
    CustomTensor<int64_t>, CustomTensor<int64_t>, CustomTensor<int64_t>,
    CustomTensor<int64_t>, std::vector<std::wstring>, std::vector<std::wstring>, std::vector<std::wstring>,
    std::vector<std::wstring>> prepare_input(std::wstring& text,
                                            const std::wstring& emotion = L"",
                                            bool return_info = false);

    std::wstring process_pre(const std::wstring& text);
    //std::wstring remove_emoji(const std::wstring& text);
    std::tuple<std::vector<std::wstring>, std::vector<std::wstring>, std::vector<std::wstring>> word_checker(
                                                                 std::vector<std::wstring>& japa_list, 
                                                                 std::vector<std::wstring>& hira_list, 
                                                                 std::vector<std::wstring>& hinshi_list);
};