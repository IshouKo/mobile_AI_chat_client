#include "special_kigou_logic.h"
#include <vector>
#include <string>
#include <cctype>

//std::regex num_p_("[0-9.０-９]+");
std::wregex num_p_(L"[0-9.０-９]+");
std::wregex num_and_mark_p(L"[0-9０-９\\-,ー〜.:+\\/]+");
std::wregex kannum_p_(L"[〇一二三四五六七八九十百千万億兆・]+");

std::unordered_set<std::wstring> MARKS = {
    L"-",
    L"ー",
    L"〜",
    L"~",
    L".",
    L",",
    L":",
    L"+",
    L"/",
};

std::unordered_set<std::wstring> MARKS_KAN = {
    L"ー",
    L"〜",
};

bool judge_suuji(std::wstring word) {
    return std::regex_match(word, num_p_);
}

bool judge_include_suuji(std::wstring word) {
    return std::regex_search(word, num_p_);
}

bool judge_suuji_suusi(std::wstring word, suusi_D_type& suusi_D) {
    std::wsmatch match;
    std::regex_search(word, match, num_p_);
    if (match.size() == 1) {
        std::wstring nums = match[0];
        std::wstring pred_suusi = word.substr(nums.length(),word.size());
        std::string pred_suusi_str = wstr_to_utf8(pred_suusi);
        if (suusi_D.find(pred_suusi) != suusi_D.end() && word.substr(word.size() - pred_suusi.size()) == pred_suusi) {
            return true;
        }
    }
    return false;
}

bool judge_kansuuji(std::wstring word) {
    return std::regex_match(word, kannum_p_);
}

bool judge_include_kansuuji(std::wstring word) {
    return std::regex_search(word, kannum_p_);
}

// 数字かどうかを判定するヘルパー関数
bool is_digit_string(const std::wstring& str) {
    if (str.empty()) return false;
    
    for (wchar_t c : str) {
        if (!std::isdigit(c)) {
            return false;
        }
    }
    return true;
}

// "-"の後の数字を結合する関数（Python版と完全一致）
std::tuple<std::vector<std::wstring>, std::vector<std::wstring>, std::vector<std::wstring>> 
merge_numbers_after_dash(
    const std::vector<std::wstring>& japa_list, 
    const std::vector<std::wstring>& hira_list, 
    const std::vector<std::wstring>& hinshi_list
) {
    std::vector<std::wstring> japa_result;
    std::vector<std::wstring> hira_result;
    std::vector<std::wstring> hinshi_result;
    
    size_t i = 0;
    while (i < japa_list.size()) {
        if (japa_list[i] == L"-" && i + 1 < japa_list.size()) {
            // "-" をそのまま追加
            japa_result.push_back(L"-");
            hira_result.push_back(hira_list[i]);
            hinshi_result.push_back(hinshi_list[i]);
            i++;
            
            // 直後の数字を結合
            std::vector<std::wstring> number_parts;
            std::vector<std::wstring> hira_parts;
            std::vector<std::wstring> hinshi_parts;
            
            // Python版に合わせて、文字列全体が数字かどうかを判定
            while (i < japa_list.size() && is_digit_string(japa_list[i])) {
                number_parts.push_back(japa_list[i]);
                hira_parts.push_back(hira_list[i]);
                hinshi_parts.push_back(hinshi_list[i]);
                i++;
            }
            
            if (!number_parts.empty()) {
                // 数字を結合（Python版と同じロジック）
                std::wstring combined_number;
                for (const auto& part : number_parts) {
                    combined_number += part;
                }
                
                japa_result.push_back(combined_number);
                hira_result.push_back(hira_parts[0]);  // 最初の読みをそのまま使用
                hinshi_result.push_back(hinshi_parts[0]);  // 最初の品詞をそのまま使用
            }
        } else {
            japa_result.push_back(japa_list[i]);
            hira_result.push_back(hira_list[i]);
            hinshi_result.push_back(hinshi_list[i]);
            i++;
        }
    }
    
    return std::make_tuple(japa_result, hira_result, hinshi_result);
}

std::wstring SpecialSuujiKigou::get_hira(std::wstring japa, std::wstring default_value) {
    // Check if the dictionary is not empty
    if (!dicts->total_D.empty()) {
        // Find the entry in the dictionary
        auto it = dicts->total_D.find(japa);
        if (it != dicts->total_D.end()) {
            // Assuming the first element of the tuple is the hiragana reading you want
            if (!it->second.empty()) {
                // Get the first tuple of the vector
                const auto& tup = it->second.front();
                // Return the first element of the tuple, which is assumed to be the hiragana reading
                return std::get<0>(tup);
            }
        }
    }
    // Return default value if no entry is found or if the dictionary is empty
    return default_value;
}

std::tuple<std::vector<std::wstring>, std::vector<std::wstring>, std::vector<std::wstring>> SpecialSuujiKigou::haifun_logic(std::wstring pre_ja, std::wstring ja, std::wstring post_ja,
                std::wstring pre_hi, std::wstring hi, std::wstring post_hi,
                std::wstring pre_hin, std::wstring hin,std::wstring post_hin,
                std::vector<std::wstring> japa_list, std::vector<std::wstring> hira_list, std::vector<std::wstring> hinshi_list,
                int pos) {
    std::vector<std::wstring> res_japas, res_hiras, res_hinshis;
    bool is_pre_include_suuji = judge_include_suuji(pre_ja);
    bool is_post_include_suuji = judge_include_suuji(post_ja);
    // std::cout << "2023-7-4:" << pre_ja << " " << ja << " " << post_ja << " " << is_pre_include_suuji << " " << is_post_include_suuji << " " << pos << std::endl;
    if (is_pre_include_suuji && is_post_include_suuji) {
        bool is_pre_suuji_suusi = judge_suuji_suusi(pre_ja, dicts->suusi_D);
        bool is_post_suuji_suusi = judge_suuji_suusi(post_ja, dicts->suusi_D);
        // std::cout << "2023-6-30:"<<  japa_list[pos+2] << std::endl;
        if (is_pre_suuji_suusi || is_post_suuji_suusi) {
            ////print("AAAAAAAAAAAAAAAAAa");
            if (judge_suuji(pre_ja)) {
                pre_hi = num2yomi(pre_ja);
            }
            ja = L"から";
            hi = L"カラ";
            hin = L"助詞";
            if (judge_suuji(post_ja)) {
                post_hi = num2yomi(post_ja);
            }
        } else if (pos + 3 < japa_list.size() && dicts->suusi_D.find(japa_list[pos+3]) != dicts->suusi_D.end()){     
            //後ろ助数詞
            ////print("BBBBBBBBBBBBBBBBB");
            ja = L"から";
            hi = L"カラ";
            hin = L"助詞";
            if (judge_suuji(pre_ja)) {
                pre_hi = num2yomi(pre_ja);
            }
            if (judge_suuji(post_ja)) {
                post_hi = num2yomi(post_ja);
            }
        } else if (pre_ja.find(L".") == std::wstring::npos && post_ja.find(L".") == std::wstring::npos &&
                    (pre_ja.length() == 3 || pre_ja.length() == 4) && (post_ja.length() == 3 || post_ja.length() == 4)) {
                //それ以外 の　数字＞シンプル読み
                // std::cout << "isejrni"<<std::endl;
                if (judge_suuji(pre_ja)) {
                    // std::cout << "pre_ja" << pre_ja << std::endl;
                    pre_hi = num2yomi(pre_ja,true);
                }
                ja = L"の";
                hi = L"ノ";
                hin = L"助詞";
                if (judge_suuji(post_ja)) {
                    post_hi = num2yomi(post_ja,true);
                }
            } else if (pre_ja == L"0" && post_ja != L"0" && judge_suuji(post_ja)) {
            // 0-BCDE 電話番号
            post_hi = num2yomi(post_ja, true);
            ja = L"の";
            hi = L"ノ";
            hin = L"助詞";
        } else if (pre_ja != L"0" && post_ja == L"0" && judge_suuji(pre_ja)) {
            // ABC-0DEFG 電話番号
            pre_hi = num2yomi(pre_ja, true);
            ja = L"の";
            hi = L"ノ";
            hin = L"助詞";
        } else if (pre_ja != L"0" && post_ja != L"0" && pre_ja.length() == 2 && pre_ja[0] == L'0' && post_ja.length() == 4) {
            // 0A-BCDE-FGHI 電話番号
            if (judge_suuji(pre_ja)) {
                pre_hi = num2yomi(pre_ja, true);
            }
            ja = L"の";
            hi = L"ノ";
            hin = L"助詞";
            if (judge_suuji(post_ja)) {
                post_hi = num2yomi(post_ja, true);
            }
        } else {
            ////print("CCCCCCCCCCCCCCCCCCCCCCCC");
            // それ以外 の　数字＞シンプル読み
            if (judge_suuji(pre_ja)) {
                pre_hi = num2yomi(pre_ja);
            }
            ja = L"の";
            hi = L"ノ";
            hin = L"助詞";
            if (judge_suuji(post_ja)) {
                post_hi = num2yomi(post_ja);
            }
        }
    } else if (is_post_include_suuji) {
        //マイナス読み
        hi = L"マイナス";
    }
    res_japas.push_back(pre_ja);
    res_japas.push_back(ja);
    res_japas.push_back(post_ja);
    res_hiras.push_back(pre_hi);
    res_hiras.push_back(hi);
    res_hiras.push_back(post_hi);
    res_hinshis.push_back(pre_hin);
    res_hinshis.push_back(hin);
    res_hinshis.push_back(post_hin);            
    return std::make_tuple(res_japas, res_hiras, res_hinshis);
}

std::tuple<std::vector<std::wstring>, std::vector<std::wstring>, std::vector<std::wstring>> SpecialSuujiKigou::period_logic(
    std::wstring pre_ja, std::wstring ja, std::wstring post_ja,
    std::wstring pre_hi, std::wstring hi, std::wstring post_hi,
    std::wstring pre_hin, std::wstring hin, std::wstring post_hin,
    std::vector<std::wstring> japa_list, std::vector<std::wstring> hira_list, std::vector<std::wstring> hinshi_list,
    int pos) {

    std::vector<std::wstring> res_japas, res_hiras, res_hinshis;
    bool is_pre_include_suuji = judge_include_suuji(pre_ja);
    bool is_post_include_suuji = judge_include_suuji(post_ja);

    if (is_pre_include_suuji && is_post_include_suuji) {
        if (judge_suuji(pre_ja) && judge_suuji(post_ja)) {
            ja = pre_ja + ja + post_ja;
            hi = num2yomi(ja);
            hin = L"名詞";
            pre_ja = L"";
            post_ja = L"";
            pre_hi = L"";
            post_hi = L"";
            pre_hin = L"";
            post_hin = L"";
        } else if (pos + 3 < japa_list.size() && (japa_list[pos + 3] == L"." || japa_list[pos + 3] == L"。")) {
            ja = L".";
            hi = L"テン";
            hin = L"記号";
            if (judge_suuji(pre_ja)) {
                pre_hi = num2yomi(pre_ja, true);
            }
        } else {
            if (judge_suuji(pre_ja)) {
                pre_hi = num2yomi(pre_ja);
            }
            ja = L".";
            hi = L"テン";
            hin = L"記号";
            if (judge_suuji(post_ja)) {
                post_hi = num2yomi(post_ja, true);
            }
        }
    }

    res_japas.push_back(pre_ja);
    res_japas.push_back(ja);
    res_japas.push_back(post_ja);
    res_hiras.push_back(pre_hi);
    res_hiras.push_back(hi);
    res_hiras.push_back(post_hi);
    res_hinshis.push_back(pre_hin);
    res_hinshis.push_back(hin);
    res_hinshis.push_back(post_hin);

    return std::make_tuple(res_japas, res_hiras, res_hinshis);
}

std::tuple<std::vector<std::wstring>, std::vector<std::wstring>, std::vector<std::wstring>> SpecialSuujiKigou::kaNma_logic(
    std::wstring pre_ja, std::wstring ja, std::wstring post_ja,
    std::wstring pre_hi, std::wstring hi, std::wstring post_hi,
    std::wstring pre_hin, std::wstring hin, std::wstring post_hin,
    std::vector<std::wstring> japa_list, std::vector<std::wstring> hira_list, std::vector<std::wstring> hinshi_list,
    int pos) {

    std::vector<std::wstring> res_japas, res_hiras, res_hinshis;
    bool is_pre_include_suuji = judge_include_suuji(pre_ja);
    bool is_post_include_suuji = judge_include_suuji(post_ja);

    if (is_pre_include_suuji && is_post_include_suuji) {
        // 数字＋数字
        if (judge_suuji(pre_ja) && judge_suuji(post_ja)) {
            ja = pre_ja + ja + post_ja;
            hi = num2yomi(ja);
            hin = L"名詞";
            pre_ja.clear();
            post_ja.clear();
            pre_hi.clear();
            post_hi.clear();
            pre_hin.clear();
            post_hin.clear();
        }
    }

    res_japas.push_back(pre_ja);
    res_japas.push_back(ja);
    res_japas.push_back(post_ja);
    res_hiras.push_back(pre_hi);
    res_hiras.push_back(hi);
    res_hiras.push_back(post_hi);
    res_hinshis.push_back(pre_hin);
    res_hinshis.push_back(hin);
    res_hinshis.push_back(post_hin);

    return {res_japas, res_hiras, res_hinshis};
}

std::tuple<std::vector<std::wstring>, std::vector<std::wstring>, std::vector<std::wstring>> SpecialSuujiKigou::coroN_logic(
    std::wstring pre_ja, std::wstring ja, std::wstring post_ja,
    std::wstring pre_hi, std::wstring hi, std::wstring post_hi,
    std::wstring pre_hin, std::wstring hin, std::wstring post_hin,
    std::vector<std::wstring> japa_list, std::vector<std::wstring> hira_list, std::vector<std::wstring> hinshi_list,
    int pos) {
    //print("coroN_logic called");

    std::vector<std::wstring> res_japas, res_hiras, res_hinshis;
    bool is_pre_include_suuji = judge_include_suuji(pre_ja);
    bool is_post_include_suuji = judge_include_suuji(post_ja);
    //print("is_pre_include_suuji",is_pre_include_suuji);
    //print("is_post_include_suuji",is_post_include_suuji);

    if (is_pre_include_suuji && is_post_include_suuji) {
        //print("ロジック発動");
        if (judge_suuji(pre_ja) && judge_suuji(post_ja) && pre_ja.find(L".") == std::wstring::npos && post_ja.find(L".") == std::wstring::npos && (pre_ja.length() == 1 || pre_ja.length() == 2) && post_ja.length() == 2) {
            //print("時刻");
            res_japas.push_back(pre_ja + L"時");
            res_hiras.push_back(get_hira(pre_ja + L"時", L"▁"));
            res_hinshis.push_back(L"名詞");

            if (post_ja == L"00") {
                //print("00判定");
                res_japas.push_back(L"");
                res_hiras.push_back(L"");
                res_hinshis.push_back(L"");
            } else {
                res_japas.push_back(post_ja + L"分");
                res_hiras.push_back(get_hira(post_ja + L"分", L"▁"));
                res_hinshis.push_back(L"名詞");
            }

            res_japas.push_back(L"");
            res_hiras.push_back(L"");
            res_hinshis.push_back(L"");
            return std::make_tuple(res_japas, res_hiras, res_hinshis);
        } else {
            hi = L"タイ";
        }
    }
    res_japas.push_back(pre_ja);
    res_japas.push_back(ja);
    res_japas.push_back(post_ja);
    res_hiras.push_back(pre_hi);
    res_hiras.push_back(hi);
    res_hiras.push_back(post_hi);
    res_hinshis.push_back(pre_hin);
    res_hinshis.push_back(hin);
    res_hinshis.push_back(post_hin);
    return std::make_tuple(res_japas, res_hiras, res_hinshis);
}

std::tuple<std::vector<std::wstring>, std::vector<std::wstring>, std::vector<std::wstring>> SpecialSuujiKigou::slash_logic(
    std::wstring pre_ja, std::wstring ja, std::wstring post_ja,
    std::wstring pre_hi, std::wstring hi, std::wstring post_hi,
    std::wstring pre_hin, std::wstring hin, std::wstring post_hin,
    std::vector<std::wstring> japa_list, std::vector<std::wstring> hira_list, std::vector<std::wstring> hinshi_list,
    int pos) {

    std::vector<std::wstring> res_japas, res_hiras, res_hinshis;
    bool is_pre_include_suuji = judge_include_suuji(pre_ja);
    bool is_post_include_suuji = judge_include_suuji(post_ja);

    if (is_pre_include_suuji && is_post_include_suuji) {
        if (judge_suuji(pre_ja) && judge_suuji(post_ja) && 
            std::find(pre_ja.begin(), pre_ja.end(), L'.') == pre_ja.end() &&
            std::find(post_ja.begin(), post_ja.end(), L'.') == post_ja.end() &&
            stoi(pre_ja) < 13 && stoi(post_ja) < 32 && 
            (pre_ja.size() == 1 || pre_ja.size() == 2) && 
            (post_ja.size() == 1 || post_ja.size() == 2)) {
            // 日付
            res_japas.push_back(pre_ja + L"月");
            res_japas.push_back(post_ja + L"日");
            res_japas.push_back(L"");
            res_hiras.push_back(get_hira(pre_ja + L"月", L"▁"));
            res_hiras.push_back(get_hira(post_ja + L"日", L"▁"));
            res_hiras.push_back(L"");
            res_hinshis.push_back(L"名詞");
            res_hinshis.push_back(L"名詞");
            res_hinshis.push_back(L"");
            
            return std::make_tuple(res_japas, res_hiras, res_hinshis);
        } else if (judge_suuji(pre_ja) && judge_suuji(post_ja)) {
            // 分数
            std::wstring hi = L"ブンノ";
            res_japas.push_back(post_ja);
            res_japas.push_back(ja);
            res_japas.push_back(pre_ja);
            res_hiras.push_back(post_hi);
            res_hiras.push_back(hi);
            res_hiras.push_back(pre_hi);
            res_hinshis.push_back(post_hin);
            res_hinshis.push_back(hin);
            res_hinshis.push_back(pre_hin);
            
            return std::make_tuple(res_japas, res_hiras, res_hinshis);
        }
    }
    
    res_japas.push_back(pre_ja);
    res_japas.push_back(ja);
    res_japas.push_back(post_ja);
    res_hiras.push_back(pre_hi);
    res_hiras.push_back(hi);
    res_hiras.push_back(post_hi);
    res_hinshis.push_back(pre_hin);
    res_hinshis.push_back(hin);
    res_hinshis.push_back(post_hin);
    return std::make_tuple(res_japas, res_hiras, res_hinshis);
}

std::tuple<std::vector<std::wstring>, std::vector<std::wstring>, std::vector<std::wstring>> SpecialSuujiKigou::nyoro_logic(
    std::wstring pre_ja, std::wstring ja, std::wstring post_ja,
    std::wstring pre_hi, std::wstring hi, std::wstring post_hi,
    std::wstring pre_hin, std::wstring hin, std::wstring post_hin,
    std::vector<std::wstring> japa_list, std::vector<std::wstring> hira_list, std::vector<std::wstring> hinshi_list,
    int pos) {
    //print("nyorologic called");

    std::vector<std::wstring> res_japas, res_hiras, res_hinshis;
    bool is_pre_include_suuji = judge_include_suuji(pre_ja);
    bool is_post_include_suuji = judge_include_suuji(post_ja);

    if (is_pre_include_suuji && is_post_include_suuji) {
        hi = L"カラ";
    }

    bool is_pre_include_kansuuji = judge_include_kansuuji(pre_ja);
    bool is_post_include_kansuuji = judge_include_kansuuji(post_ja);
    if (is_pre_include_kansuuji && is_post_include_kansuuji) {
        hi = L"カラ";
    }

    res_japas.push_back(pre_ja);
    res_japas.push_back(ja);
    res_japas.push_back(post_ja);
    res_hiras.push_back(pre_hi);
    res_hiras.push_back(hi);
    res_hiras.push_back(post_hi);
    res_hinshis.push_back(pre_hin);
    res_hinshis.push_back(hin);
    res_hinshis.push_back(post_hin);
    return std::make_tuple(res_japas, res_hiras, res_hinshis);
}

std::tuple<std::vector<std::wstring>, std::vector<std::wstring>, std::vector<std::wstring>> SpecialSuujiKigou::plus_logic(
    std::wstring pre_ja, std::wstring ja, std::wstring post_ja,
    std::wstring pre_hi, std::wstring hi, std::wstring post_hi,
    std::wstring pre_hin, std::wstring hin, std::wstring post_hin,
    std::vector<std::wstring> japa_list, std::vector<std::wstring> hira_list, std::vector<std::wstring> hinshi_list,
    int pos) {

    std::vector<std::wstring> res_japas, res_hiras, res_hinshis;
    bool is_pre_include_suuji = judge_include_suuji(pre_ja);
    bool is_post_include_suuji = judge_include_suuji(post_ja);

    if (is_pre_include_suuji && is_post_include_suuji) {
        hi = L"プラス";
    }

    res_japas.push_back(pre_ja);
    res_japas.push_back(ja);
    res_japas.push_back(post_ja);
    res_hiras.push_back(pre_hi);
    res_hiras.push_back(hi);
    res_hiras.push_back(post_hi);
    res_hinshis.push_back(pre_hin);
    res_hinshis.push_back(hin);
    res_hinshis.push_back(post_hin);
    return std::make_tuple(res_japas, res_hiras, res_hinshis);
}

std::tuple<std::vector<std::wstring>, std::vector<std::wstring>, std::vector<std::wstring>> SpecialSuujiKigou::process(std::vector<std::wstring>& japa_list,
                std::vector<std::wstring>& hira_list,
                std::vector<std::wstring>& hinshi_list) {
    //print("SpecialSuujiKigou start");
    for (auto elem : japa_list){
        //print("ja:",wstr_to_utf8(elem));
    }

    std::tie(japa_list,hira_list,hinshi_list) = merge_numbers_after_dash(japa_list,hira_list,hinshi_list);
    
    std::vector<std::wstring> out_japa_list;
    std::vector<std::wstring> out_hira_list;
    std::vector<std::wstring> out_hinshi_list;
    // std::cout << "2023-6-30" << std::endl;
    bool is_post_fixed = false;
    int pos = 0;
    while (pos < japa_list.size()) {        
        std::wstring pre_ja = japa_list[pos];
        std::wstring pre_hi = hira_list[pos];
        std::wstring pre_hin = hinshi_list[pos];
        //print("pos11ja:",wstr_to_utf8(japa_list[8]));

        std::wstring ja;
        std::wstring hi;
        std::wstring hin;

        std::wstring post_ja;
        std::wstring post_hi;
        std::wstring post_hin;

        if(pos + 1 < japa_list.size()){
            ja = japa_list[pos+1];
            hi = hira_list[pos+1];
            hin = hinshi_list[pos+1];
        }
        //2023-6-24 ここでコアダンプ----------------------
        if(pos + 2 < japa_list.size()){
            post_ja = japa_list[pos+2];
            post_hi = hira_list[pos+2];
            post_hin = hinshi_list[pos+2];
        }
        //print("pre_ja",wstr_to_utf8(pre_ja));
        //print("ja",wstr_to_utf8(ja));
        //print("post_ja",wstr_to_utf8(post_ja));
        //print("pos",pos);
        //---------------------------------------------------------------
        // std::cout << "pos" << pos << std::endl;
        // std::cout << "pre_ja" << pre_ja << std::endl;
        // std::cout << "ja" << ja << std::endl;
        // std::cout << "post_ja" << post_ja << std::endl;
        if (std::find(MARKS.begin(), MARKS.end(), pre_ja) != MARKS.end()) {
            std::wstring out_japa_last;
            if (!out_japa_list.empty()) {
                out_japa_last = out_japa_list.back();
            }
            std::wstring japa_pos1;
            if (pos + 1 < japa_list.size()) {
                japa_pos1 = japa_list[pos + 1];
            }

            if (judge_include_suuji(out_japa_last)
                    && judge_include_suuji(japa_pos1)) {
                pre_ja = out_japa_list[out_japa_list.size() - 1];
                pre_hi = out_hira_list[out_hira_list.size() - 1];
                pre_hin = out_hinshi_list[out_hinshi_list.size() - 1];
                out_japa_list.pop_back();
                out_hira_list.pop_back();
                out_hinshi_list.pop_back();
                // std::cout << "2023-7-4::" << pos << std::endl;
                pos--;
                // std::cout << "2023-7-4::" << pos << std::endl;

                // std::string ja;
                // std::string hi;
                // std::string hin;

                if (pos + 1 < japa_list.size()) {
                    ja = japa_list[pos + 1];
                }
                if (pos + 1 < hira_list.size()) {
                    hi = hira_list[pos + 1];
                }
                if (pos + 1 < hinshi_list.size()) {
                    hin = hinshi_list[pos + 1];
                }
                // std::cout << "2023-7-4:::" << ja << std::endl;

                // std::string post_ja;
                // std::string post_hi;
                // std::string post_hin;

                if (pos + 2 < japa_list.size()) {
                    post_ja = japa_list[pos + 2];
                }
                if (pos + 2 < hira_list.size()) {
                    post_hi = hira_list[pos + 2];
                }
                if (pos + 2 < hinshi_list.size()) {
                    post_hin = hinshi_list[pos + 2];
                }
            }
        }
        // std::cout << "2023-7-4::" << ja << std::endl;
        if (MARKS.find(ja) != MARKS.end()) {
            // std::cout << "2023-7-4:" << ja << std::endl;
            bool is_pre_include_suuji = judge_include_suuji(pre_ja);
            bool is_post_include_suuji = judge_include_suuji(post_ja);
            // std::cout << "2023-6-30:"<< pre_ja << ":" << post_ja << std::endl;
            if (is_pre_include_suuji && is_post_include_suuji) {
                //cout << "ロジック発動" << endl;
                //ロジック発動
                std::vector<std::wstring> res_japas, res_hiras, res_hinshis;
                if (ja == L"-") {
                    //print("hiafun_logic!!!");
                    // 2023-7-4--------------------------
                    std::tie(res_japas, res_hiras, res_hinshis) = haifun_logic(pre_ja, ja, post_ja,
                                                                        pre_hi, hi, post_hi,
                                                                        pre_hin, hin, post_hin,
                                                                        japa_list, hira_list, hinshi_list,
                                                                        pos);
                    for (auto res_ja:res_japas){
                        //print("res_ja",wstr_to_utf8(res_ja));
                    }
                    for (auto res_hi:res_hiras){
                        //print("res_hi",wstr_to_utf8(res_hi));
                    }

                } else if (ja == L".") { 
                    std::tie(res_japas, res_hiras, res_hinshis) = period_logic(pre_ja, ja, post_ja,
                                                                        pre_hi, hi, post_hi,
                                                                        pre_hin, hin, post_hin,
                                                                        japa_list, hira_list, hinshi_list,
                                                                        pos);
                    
                } else if (ja == L",") {
                    std::tie(res_japas, res_hiras, res_hinshis) = kaNma_logic(pre_ja, ja, post_ja,
                                                                pre_hi, hi, post_hi,
                                                                pre_hin, hin, post_hin,
                                                                japa_list, hira_list, hinshi_list,
                                                                pos);
                } else if (ja == L":") {
                    std::tie(res_japas, res_hiras, res_hinshis) = coroN_logic(pre_ja, ja, post_ja,
                                                                pre_hi, hi, post_hi,
                                                                pre_hin, hin, post_hin,
                                                                japa_list, hira_list, hinshi_list,
                                                                pos);
                } else if (ja == L"/") {
                    std::tie(res_japas, res_hiras, res_hinshis) = slash_logic(pre_ja, ja, post_ja,
                                                                pre_hi, hi, post_hi,
                                                                pre_hin, hin, post_hin,
                                                                japa_list, hira_list, hinshi_list,
                                                                pos);
                } else if (ja == L"〜") {
                    std::tie(res_japas, res_hiras, res_hinshis) = nyoro_logic(pre_ja, ja, post_ja,
                                                                pre_hi, hi, post_hi,
                                                                pre_hin, hin, post_hin,
                                                                japa_list, hira_list, hinshi_list,
                                                                pos);
                } else if (ja == L"ー") {
                    std::tie(res_japas, res_hiras, res_hinshis) = nyoro_logic(pre_ja, ja, post_ja,
                                                                pre_hi, hi, post_hi,
                                                                pre_hin, hin, post_hin,
                                                                japa_list, hira_list, hinshi_list,
                                                                pos);
                } else if (ja == L"~") {
                    std::tie(res_japas, res_hiras, res_hinshis) = nyoro_logic(pre_ja, ja, post_ja,
                                                                pre_hi, hi, post_hi,
                                                                pre_hin, hin, post_hin,
                                                                japa_list, hira_list, hinshi_list,
                                                                pos);
                } else if (ja == L"+") {
                    std::tie(res_japas, res_hiras, res_hinshis) = plus_logic(pre_ja, ja, post_ja,
                                                                pre_hi, hi, post_hi,
                                                                pre_hin, hin, post_hin,
                                                                japa_list, hira_list, hinshi_list,
                                                                pos);
                }
                for (size_t i = 0; i < res_japas.size(); ++i) {
                    //print("res_ja",wstr_to_utf8(res_japas[i]));
                    if (!res_japas[i].empty()) {
                        out_japa_list.push_back(res_japas[i]);
                        out_hira_list.push_back(res_hiras[i]);
                        out_hinshi_list.push_back(res_hinshis[i]);
                    }
                }
                pos += res_japas.size();
                // std::cout << "2023-7-4:(res_japas).size():" << (res_japas).size() << std::endl;
                continue;
            } else if (is_post_include_suuji) {
                //マイナスロジック
                std::vector<std::wstring> res_japas, res_hiras, res_hinshis;
                if (ja == L"-") {
                    //print("minus logic!!");
                    // 2023-7-4-----------------------------
                    std::tie(res_japas, res_hiras, res_hinshis) = haifun_logic(pre_ja, ja, post_ja,
                                                                        pre_hi, hi, post_hi,
                                                                        pre_hin, hin, post_hin,
                                                                        japa_list, hira_list, hinshi_list,
                                                                        pos);
                    // 2023-7-4------------------------------
                    for (auto res_ja:res_japas){
                        //print("res_ja",wstr_to_utf8(res_ja));
                    }
                    for (size_t i = 0; i < res_japas.size(); ++i) {
                        if (!res_japas[i].empty()) {
                            out_japa_list.push_back(res_japas[i]);
                            out_hira_list.push_back(res_hiras[i]);
                            out_hinshi_list.push_back(res_hinshis[i]);
                        }
                    }
                    pos += res_japas.size();
                    continue;
                }
            }
        }
        // 漢数字
        if (MARKS_KAN.find(pre_ja) != MARKS_KAN.end()) {
            // std::cout << "2023-7-4::" << std::endl;
            std::wstring out_japa_last;
            if (!out_japa_list.empty()) {
                out_japa_last = out_japa_list.back();
            }
            std::wstring japa_pos1;
            if (pos + 1 < japa_list.size()) {
                japa_pos1 = japa_list[pos + 1];
            }

            if (judge_include_kansuuji(out_japa_last) 
                && judge_include_kansuuji(japa_pos1)) {
                pre_ja = out_japa_list[out_japa_list.size() - 1];
                pre_hi = out_hira_list[out_hira_list.size() - 1];
                pre_hin = out_hinshi_list[out_hinshi_list.size() - 1];
                out_japa_list.pop_back();
                out_hira_list.pop_back();
                out_hinshi_list.pop_back();
                pos--;

                // std::string ja;
                // std::string hi;
                // std::string hin;

                if (pos + 1 < japa_list.size()) {
                    ja = japa_list[pos + 1];
                }
                if (pos + 1 < hira_list.size()) {
                    hi = hira_list[pos + 1];
                }
                if (pos + 1 < hinshi_list.size()) {
                    hin = hinshi_list[pos + 1];
                }

                // std::string post_ja;
                // std::string post_hi;
                // std::string post_hin;

                if (pos + 2 < japa_list.size()) {
                    post_ja = japa_list[pos + 2];
                }
                if (pos + 2 < hira_list.size()) {
                    post_hi = hira_list[pos + 2];
                }
                if (pos + 2 < hinshi_list.size()) {
                    post_hin = hinshi_list[pos + 2];
                }
            }
        }
        if (std::find(MARKS_KAN.begin(), MARKS_KAN.end(), ja) != MARKS_KAN.end()) {
            bool is_pre_include_kansuuji = judge_include_kansuuji(pre_ja);
            bool is_post_include_kansuuji = judge_include_kansuuji(post_ja);
            if (is_pre_include_kansuuji && is_post_include_kansuuji) {
                if (ja == L"〜" || ja == L"ー") {
                    std::tuple<std::vector<std::wstring>, std::vector<std::wstring>, std::vector<std::wstring>> res_tuple = nyoro_logic(pre_ja, ja, post_ja, pre_hi, hi, post_hi, pre_hin, hin, post_hin, japa_list, hira_list, hinshi_list, pos);

                    std::vector<std::wstring> res_japas = std::get<0>(res_tuple);
                    std::vector<std::wstring> res_hiras = std::get<1>(res_tuple);
                    std::vector<std::wstring> res_hinshis = std::get<2>(res_tuple);

                    for (size_t i = 0; i < res_japas.size(); i++) {
                        //std::cout << "res_ja " << res_japas[i] << std::endl;
                        if (!res_japas[i].empty()) {
                            out_japa_list.push_back(res_japas[i]);
                            out_hira_list.push_back(res_hiras[i]);
                            out_hinshi_list.push_back(res_hinshis[i]);
                        }
                    }
                    pos += res_japas.size();
                    continue;
                }
            }
        }
        // std::cout << pre_ja << std::endl;
        out_japa_list.push_back(pre_ja);
        out_hira_list.push_back(pre_hi);
        out_hinshi_list.push_back(pre_hin);
        pos++;
        //print(" ");
    }

    return std::make_tuple(out_japa_list, out_hira_list, out_hinshi_list);
}




// int main() {
//     std::locale::global(std::locale("en_US.utf8")); // ロケールを設定

//     // // テストケース
//     // std::string testCases_01[] = {
//     //     "123",
//     //     "１２３",
//     //     "123.45",
//     //     "１２３．４５",
//     //     "abc",
//     //     "１２３a",
//     //     "12.34.56",
//     //     "１２３．",
//     // };

//     // for (const auto &testCase : testCases_01) {
//     //     if (judge_suuji(testCase)) {
//     //         std::cout << "'" << testCase << "' は数字です。\n";
//     //     } else {
//     //         std::cout << "'" << testCase << "' は数字ではありません。\n";
//     //     }
//     // }
//     // std::string test_cases_02[] = {
//     //     "abc123",
//     //     "test456",
//     //     "0.5",
//     //     "１０００",
//     //     "12,345",
//     //     "abcdef",
//     //     "テスト",
//     //     "",
//     //     "123abc456",
//     //     "abc123def456",
//     //     "12,345,678",
//     //     "12 34",
//     //     "12-34",
//     //     "12.34"
//     // };

//     // for (const auto &word : test_cases_02) {
//     //     if (judge_include_suuji(word)) {
//     //         std::cout << "'" << word << "' は数字を含んでいます。\n";
//     //     } else {
//     //         std::cout << "'" << word << "' は数字を含んでいません。\n";
//     //     }
//     // }

//     //special_kigou_logicテスト
    

//     // //judge_kannsuujiをテスト
//     // std::string test_cases_03[] = {
//     //     "〇",
//     //     "一",
//     //     "三",
//     //     "十",
//     //     "百",
//     //     "千",
//     //     "万",
//     //     "億",
//     //     "兆",
//     //     "二十三",
//     //     "五百",
//     //     "千二百",
//     //     "万三千",
//     //     "億四万",
//     //     "兆五億",
//     //     "一二三",
//     //     "1",
//     //     "123",
//     //     "abc",
//     //     "三千abc"
//     // };

//     // for (const auto &word : test_cases_03) {
//     //     if (judge_kansuuji(word)) {
//     //         std::cout << "'" << word << "' は漢数字の形式です。\n";
//     //     } else {
//     //         std::cout << "'" << word << "' は漢数字の形式ではありません。\n";
//     //     }
//     // }



//     //haifun_logicをテスト
//     // テストデータを用意する
//     std::string pre_ja = "1";
//     std::string ja = "から";
//     std::string post_ja = "3";
//     std::string pre_hi = "いち";
//     std::string hi = "から";
//     std::string post_hi = "さん";
//     std::string pre_hin = "数詞";
//     std::string hin = "助詞";
//     std::string post_hin = "数詞";
//     std::vector<std::string> japa_list = {"1", "から", "3"};
//     std::vector<std::string> hira_list = {"いち", "から", "さん"};
//     std::vector<std::string> hinshi_list = {"数詞", "助詞", "数詞"};
//     int pos = 0;

//     // SpecialSuujiKigou クラスのインスタンスを作成
//     SpecialSuujiKigou special_suuji;

//     // haifun_logic 関数を呼び出して結果を取得
//     auto result = special_suuji.haifun_logic(pre_ja, ja, post_ja, pre_hi, hi, post_hi, pre_hin, hin, post_hin, japa_list, hira_list, hinshi_list, pos);

//     // 結果を表示
//     std::cout << "res_japas: ";
//     for (const auto& value : std::get<0>(result)) {
//         std::cout << value << " ";
//     }
//     std::cout << std::endl;

//     std::cout << "res_hiras: ";
//     for (const auto& value : std::get<1>(result)) {
//         std::cout << value << " ";
//     }
//     std::cout << std::endl;

//     std::cout << "res_hinshis: ";
//     for (const auto& value : std::get<2>(result)) {
//         std::cout << value << " ";
//     }
//     std::cout << std::endl;
    
    

//     return 0;
// }