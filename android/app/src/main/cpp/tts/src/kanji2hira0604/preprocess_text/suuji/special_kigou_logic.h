#ifndef SPECIAL_SUUJI_KIGOU_H
#define SPECIAL_SUUJI_KIGOU_H

#include <regex>
#include <string>
#include <unordered_set>
#include <unordered_map>
#include <iostream>
#include <algorithm>
#include <tuple>
#include <nlohmann/json.hpp>
#include <text_utils.h>
#include <dict_class.h>
#include <print.h>
#include "num2yomi.h"

class SpecialSuujiKigou {
private:
    // std::shared_ptr<json> suusi_D;
    // std::shared_ptr<json> total_D;
    std::shared_ptr<Dicts> dicts;

public:
    SpecialSuujiKigou(std::shared_ptr<Dicts> dicts_)
        : dicts(dicts_) {print("SpecialSuujiKigou constructor called");}

    ~SpecialSuujiKigou(){
        // suusi_D.reset();
        // total_D.reset();
    }

    std::wstring get_hira(std::wstring japa, std::wstring default_value = L"▁");

    std::tuple<std::vector<std::wstring>, std::vector<std::wstring>, std::vector<std::wstring>> haifun_logic(
        std::wstring pre_ja, std::wstring ja, std::wstring post_ja,
        std::wstring pre_hi, std::wstring hi, std::wstring post_hi,
        std::wstring pre_hin, std::wstring hin,std::wstring post_hin,
        std::vector<std::wstring> japa_list, std::vector<std::wstring> hira_list, std::vector<std::wstring> hinshi_list,
        int pos);

    std::tuple<std::vector<std::wstring>, std::vector<std::wstring>, std::vector<std::wstring>> period_logic(
        std::wstring pre_ja, std::wstring ja, std::wstring post_ja,
        std::wstring pre_hi, std::wstring hi, std::wstring post_hi,
        std::wstring pre_hin, std::wstring hin, std::wstring post_hin,
        std::vector<std::wstring> japa_list, std::vector<std::wstring> hira_list, std::vector<std::wstring> hinshi_list,
        int pos);

    std::tuple<std::vector<std::wstring>, std::vector<std::wstring>, std::vector<std::wstring>> kaNma_logic(
        std::wstring pre_ja, std::wstring ja, std::wstring post_ja,
        std::wstring pre_hi, std::wstring hi, std::wstring post_hi,
        std::wstring pre_hin, std::wstring hin, std::wstring post_hin,
        std::vector<std::wstring> japa_list, std::vector<std::wstring> hira_list, std::vector<std::wstring> hinshi_list,
        int pos);

    std::tuple<std::vector<std::wstring>, std::vector<std::wstring>, std::vector<std::wstring>> coroN_logic(
        std::wstring pre_ja, std::wstring ja, std::wstring post_ja,
        std::wstring pre_hi, std::wstring hi, std::wstring post_hi,
        std::wstring pre_hin, std::wstring hin, std::wstring post_hin,
        std::vector<std::wstring> japa_list, std::vector<std::wstring> hira_list, std::vector<std::wstring> hinshi_list,
        int pos);

    std::tuple<std::vector<std::wstring>, std::vector<std::wstring>, std::vector<std::wstring>> slash_logic(
        std::wstring pre_ja, std::wstring ja, std::wstring post_ja,
        std::wstring pre_hi, std::wstring hi, std::wstring post_hi,
        std::wstring pre_hin, std::wstring hin, std::wstring post_hin,
        std::vector<std::wstring> japa_list, std::vector<std::wstring> hira_list, std::vector<std::wstring> hinshi_list,
        int pos);

    std::tuple<std::vector<std::wstring>, std::vector<std::wstring>, std::vector<std::wstring>> nyoro_logic(
        std::wstring pre_ja, std::wstring ja, std::wstring post_ja,
        std::wstring pre_hi, std::wstring hi, std::wstring post_hi,
        std::wstring pre_hin, std::wstring hin, std::wstring post_hin,
        std::vector<std::wstring> japa_list, std::vector<std::wstring> hira_list, std::vector<std::wstring> hinshi_list,
        int pos);

    std::tuple<std::vector<std::wstring>, std::vector<std::wstring>, std::vector<std::wstring>> plus_logic(
        std::wstring pre_ja, std::wstring ja, std::wstring post_ja,
        std::wstring pre_hi, std::wstring hi, std::wstring post_hi,
        std::wstring pre_hin, std::wstring hin, std::wstring post_hin,
        std::vector<std::wstring> japa_list, std::vector<std::wstring> hira_list, std::vector<std::wstring> hinshi_list,
        int pos);

    std::tuple<std::vector<std::wstring>, std::vector<std::wstring>, std::vector<std::wstring>> process(std::vector<std::wstring>& w_japa_list,
                                                   std::vector<std::wstring>& w_hira_list,
                                                   std::vector<std::wstring>& w_hinshi_list);
};

#endif  // SPECIAL_SUUJI_KIGOU_H
