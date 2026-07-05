#ifndef SUUSIYOMI_H
#define SUUSIYOMI_H

#include <regex>
#include <string>
#include <vector>
#include <nlohmann/json.hpp>
#include <text_utils.h>
#include <print.h>
#include <dict_class.h>

class SuusiYomi {
public:
    SuusiYomi(const suusi_D_type& suusi_D);
    bool judge_suusi(const std::wstring& kei);
    bool judge_suuji(const std::wstring& kei);
    bool judge_suuji_and_mark(const std::wstring& kei);
    bool judge_suuji_include(const std::wstring& kei);
    std::tuple<std::vector<std::wstring>,
            std::vector<std::wstring>,
            std::vector<std::wstring>> 
            process(std::vector<std::wstring> japa_list, 
                                std::vector<std::wstring> hira_list, 
                                std::vector<std::wstring> hinshi_list);

private:
    suusi_D_type suusi_D;
    // std::wregex allnum_p;
    // std::wregex num_p;
    // std::wregex kannum_p;

    // std::map<std::wstring, std::wstring> kanD1;
    // std::map<std::wstring, std::wstring> kanD2;
    // std::vector<std::wstring> kanD3;
    // std::vector<std::wstring> special_marks;
    // std::vector<std::wstring> single_nums;

};

#endif // SUUSIYOMI_H