#include "suusi_logic.h"

#include <iostream>
#include <string>
#include <regex>
#include <map>
#include <vector>
#include "num2yomi.h"


std::wregex num_p(L"[0-9０-９]+");
std::wregex allnum_p(L"[〇一二三四五六七八九十百千万億兆0-9０-９]+");
std::wregex kannum_p(L"[〇一二三四五六七八九十百千万億兆]+");

std::vector<std::wstring> a_list = {L"ア", L"イ", L"ウ", L"エ", L"オ"};
std::vector<std::wstring> ka_list = {L"カ", L"キ", L"ク", L"ケ", L"コ"};
std::vector<std::wstring> sa_list = {L"サ", L"シ", L"ス", L"セ", L"ソ"};
std::vector<std::wstring> ta_list = {L"タ", L"チ", L"ツ", L"テ", L"ト"};
std::vector<std::wstring> na_list = {L"ナ", L"ニ", L"ヌ", L"ネ", L"ノ"};
std::vector<std::wstring> ha_list = {L"ハ", L"ヒ", L"フ", L"ヘ", L"ホ"};
std::vector<std::wstring> ma_list = {L"マ", L"ミ", L"ム", L"メ", L"モ"};
std::vector<std::wstring> ya_list = {L"ヤ", L"ユ", L"ヨ"};
std::vector<std::wstring> ra_list = {L"ラ", L"リ", L"ル", L"レ", L"ロ"};
std::vector<std::wstring> wa_list = {L"ワ", L"ヲ", L"ン"};
std::vector<std::wstring> ga_list = {L"ガ", L"ギ", L"グ", L"ゲ", L"ゴ"};
std::vector<std::wstring> za_list = {L"ザ", L"ジ", L"ズ", L"ゼ", L"ゾ"};
std::vector<std::wstring> da_list = {L"ダ", L"ジ", L"ズ", L"デ", L"ド"};
std::vector<std::wstring> ba_list = {L"バ", L"ビ", L"ブ", L"ベ", L"ボ"};
std::vector<std::wstring> pa_list = {L"パ", L"ピ", L"プ", L"ペ", L"ポ"};

std::vector<std::wstring> normal_list = {L"ア", L"イ", L"ウ", L"エ", L"オ",
                                        L"ナ", L"ニ", L"ヌ", L"ネ", L"ノ",
                                        L"マ", L"ミ", L"ム", L"メ", L"モ",
                                        L"ヤ", L"ユ", L"ヨ",
                                        L"ラ", L"リ", L"ル", L"レ", L"ロ",
                                        L"ワ", L"ヲ", L"ン",
                                        L"ガ", L"ギ", L"グ", L"ゲ", L"ゴ",
                                        L"ザ", L"ジ", L"ズ", L"ゼ", L"ゾ",
                                        L"ダ", L"ジ", L"ズ", L"デ", L"ド",
                                        L"バ", L"ビ", L"ブ", L"ベ", L"ボ"};

std::map<std::wstring, std::wstring> kanD1 = {
    {L"〇", L"0"},
    {L"一", L"1"},
    {L"二", L"2"},
    {L"三", L"3"},
    {L"四", L"4"},
    {L"五", L"5"},
    {L"六", L"6"},
    {L"七", L"7"},
    {L"八", L"8"},
    {L"九", L"9"},
    {L"十", L"0"},
    {L"百", L"00"},
    {L"千", L"000"},
    {L"万", L"0000"},
    {L"億", L"00000000"},
    {L"兆", L"000000000000"}
};

std::map<std::wstring, std::wstring> kanD2 = {
    {L"十", L"0"},
    {L"百", L"00"},
    {L"千", L"000"},
    {L"万", L"0000"},
    {L"億", L"00000000"},
    {L"兆", L"000000000000"}
};
std::map<std::wstring, std::wstring> kanD2yomi = {
    {L"十", L"ジュウ"},
    {L"百", L"ヒャク"},
    {L"千", L"セン"},
    {L"万", L"マン"},
    {L"億", L"オク"},
    {L"兆", L"チョウ"}
};

std::vector<std::wstring> kanD3 = {L"万", L"億", L"兆"};
std::vector<std::wstring> special_marks = {L".", L","};
std::vector<std::wstring> single_nums = {L"一", L"二", L"三", L"四", L"五", L"六", L"七", L"八", L"九"};

#include <cmath>
#include <algorithm>

long long kanji2int(const std::wstring& kanjis, const std::string& error = "raise", const std::string& style = "auto") {
    if (error != "raise" && error != "warn" && error != "ignore") {
        throw std::invalid_argument("unexpected value for argument error");
    }

    std::map<wchar_t, int> number = {{L'〇', 0}, {L'一', 1}, {L'二', 2}, {L'三', 3}, {L'四', 4}, {L'五', 5},
                                     {L'六', 6}, {L'七', 7}, {L'八', 8}, {L'九', 9}};
    std::map<wchar_t, int> little_digit = {{L'十', 1}, {L'百', 2}, {L'千', 3}};
    std::map<std::wstring, int> digit = {{L"万", 4}, {L"億", 8}, {L"兆", 12}, {L"京", 16}, {L"垓", 20},
                                         {L"𥝱", 24}, {L"穣", 28}, {L"溝", 32}, {L"澗", 36}, {L"正", 40},
                                         {L"載", 44}, {L"極", 48}, {L"恒河沙", 52}, {L"阿僧祇", 56},
                                         {L"那由多", 60}, {L"不可思議", 64}, {L"無量大数", 68}};

    if (style != "all" && style != "mixed" && style != "auto") {
        throw std::invalid_argument("unexpected value for argument style");
    }

    long long num = 0;

    // Detecting style if auto
    bool isMixed = (style == "mixed" || (style == "auto" && std::any_of(kanjis.begin(), kanjis.end(), [](wchar_t ch) { return L'0' <= ch && ch <= L'9'; })));

    if (isMixed) {
        std::wregex regex(L"([0-9]*千)?([0-9]*百)?([0-9]*十)?([0-9]*)(" + std::wstring(L"万|億|兆|京|垓|𥝱|穣|溝|澗|正|載|極|恒河沙|阿僧祇|那由多|不可思議|無量大数") + L")?");
        auto words_begin = std::wsregex_iterator(kanjis.begin(), kanjis.end(), regex);
        auto words_end = std::wsregex_iterator();

        for (auto i = words_begin; i != words_end; ++i) {
            std::wsmatch match = *i;
            long long c_num = 0;
            for (int j = 1; j <= 4; ++j) {
                if (match[j].matched && !match[j].str().empty()) {
                    int factor = (j == 1) ? 1000 : (j == 2) ? 100 : (j == 3) ? 10 : 1;
                    c_num += factor * (match[j].str().empty() ? 1 : std::stoi(match[j].str()));
                }
            }
            if (match[5].matched) {
                c_num *= std::pow(10, digit[match[5].str()]);
            }
            num += c_num;
        }
    } else {
        long long current_mini_num = 0, current_num = 0;
        for (wchar_t ch : kanjis) {
            if (number.find(ch) != number.end()) {
                current_mini_num = number[ch];
            } else if (little_digit.find(ch) != little_digit.end()) {
                current_num += (current_mini_num == 0 ? 1 : current_mini_num) * std::pow(10, little_digit[ch]);
                current_mini_num = 0;
            } else {
                auto it = digit.find(std::wstring(1, ch));
                if (it != digit.end()) {
                    num += (current_num + current_mini_num) * std::pow(10, it->second);
                    current_num = current_mini_num = 0;
                } else if (error == "raise") {
                    throw std::invalid_argument("unexpected letter in kanji string");
                } else if (error == "warn") {
                    // Implement warning logic here, C++ does not have a direct warning system like Python.
                    // Could log to console or handle according to application's logging system.
                }
                // No action on "ignore" as it simply skips unknown characters.
            }
        }
        num += current_num + current_mini_num;
    }

    return num;
}
// long long kanji2int(const std::wstring& kanjis, const std::string& error = "raise", const std::string& style = "auto") {
//     if (error != "raise" && error != "warn" && error != "ignore") {
//         throw std::invalid_argument("unexpected value for argument error");
//     }
//     std::map<wchar_t, int> number = {{L'一', 1}, {L'二', 2}, {L'三', 3}, {L'四', 4}, {L'五', 5},
//                                      {L'六', 6}, {L'七', 7}, {L'八', 8}, {L'九', 9}};
//     std::map<wchar_t, int> little_digit = {{L'十', 1}, {L'百', 2}, {L'千', 3}};
//     std::map<std::wstring, int> digit = {{L"万", 4}, {L"億", 8}, {L"兆", 12}, {L"京", 16}, {L"垓", 20},
//                                          {L"𥝱", 24}, {L"穣", 28}, {L"溝", 32}, {L"澗", 36}, {L"正", 40},
//                                          {L"載", 44}, {L"極", 48}, {L"恒河沙", 52}, {L"阿僧祇", 56},
//                                          {L"那由多", 60}, {L"不可思議", 64}, {L"無量大数", 68}};

//     if (style != "all" && style != "mixed" && style != "auto") {
//         throw std::invalid_argument("unexpected value for argument style");
//     }

//     long long num = 0;

//     // Detecting style if auto
//     bool isMixed = style == "mixed";
//     if (style == "auto") {
//         isMixed = std::any_of(kanjis.begin(), kanjis.end(), [](wchar_t ch) { return L'0' <= ch && ch <= L'9'; });
//     }

//     if (isMixed) {
//         std::wregex regex(L"([0-9]*千)?([0-9]*百)?([0-9]*十)?([0-9]*)(万|億|兆|京|垓|𥝱|穣|溝|澗|正|載|極|恒河沙|阿僧祇|那由多|不可思議|無量大数)?");
//         auto words_begin = std::wsregex_iterator(kanjis.begin(), kanjis.end(), regex);
//         auto words_end = std::wsregex_iterator();

//         for (auto i = words_begin; i != words_end; ++i) {
//             long long c_num = 0;
//             std::wsmatch match = *i;
//             for (int j = 1; j <= 4; ++j) {
//                 if (match[j].matched) {
//                     int factor = (j == 1) ? 1000 : (j == 2) ? 100 : (j == 3) ? 10 : 1;
//                     c_num += factor * (match[j].str().empty() ? 1 : std::stoi(match[j]));
//                 }
//             }
//             if (match[5].matched) {
//                 c_num *= std::pow(10, digit[match[5]]);
//             }
//             num += c_num;
//         }
//     } else {
//         long long current_mini_num = 0, current_num = 0;
//         for (wchar_t ch : kanjis) {
//             if (number.find(ch) != number.end()) {
//                 current_mini_num = number[ch];
//             } else if (little_digit.find(ch) != little_digit.end()) {
//                 current_num += (current_mini_num == 0 ? 1 : current_mini_num) * std::pow(10, little_digit[ch]);
//                 current_mini_num = 0;
//             } else {
//                 auto it = std::find_if(digit.begin(), digit.end(), [&](const std::pair<std::wstring, int>& pair) {
//                     return pair.first.find(ch) != std::wstring::npos;
//                 });
//                 if (it != digit.end()) {
//                     num += (current_num + current_mini_num) * std::pow(10, it->second);
//                     current_num = current_mini_num = 0;
//                 } else if (error == "raise") {
//                     throw std::invalid_argument("unexpected letter in kanji string");
//                 }
//             }
//         }
//         num += current_num + current_mini_num;
//     }

//     return num;
// }

bool suuji_special_judge(const std::wstring& suuji, const std::vector<std::wstring>& specials, bool k = false) {
    bool judge = false;
    if (suuji.size() > 1) {
        if (suuji.back() == L'0') {
            if (suuji.find(L".") == std::wstring::npos) {
                if (suuji.substr(suuji.size() - 2) != L"00") {
                    judge = true;
                } else {
                    if (k && suuji.substr(suuji.size() - 3) != L"000") {
                        judge = true;
                    }
                }
            }
        } else {
            judge = std::find(specials.begin(), specials.end(), std::wstring(1, suuji.back())) != specials.end() && suuji.find(L".") == std::wstring::npos;
        }
    } else {
        judge = std::find(specials.begin(), specials.end(), suuji) != specials.end();
    }
    return judge;
}

std::pair<std::wstring,bool> yamato_replace(const std::wstring& suuji, std::wstring suuji_yomi) {
    bool change = false;
    if (suuji == L"1") {
        suuji_yomi = L"ヒト";
        change = true;
    } else if (suuji == L"2") {
        suuji_yomi = L"フタ";
        change = true;
    }
    return std::make_pair(suuji_yomi, change);
}

std::pair<std::wstring, std::vector<std::wstring>> judge_jikaN_neNkan_special(const std::wstring& josuushi, const std::wstring& suuji, const std::vector<std::wstring>& tani_yomi) {
    std::wstring suuji_yomi = num2yomi(suuji);

    if (josuushi == L"時間" || josuushi == L"時") {
        if (suuji.back() == L'9') {
            if (suuji_yomi.size() >= 3 && suuji_yomi.substr(suuji_yomi.size() - 3) == L"キュウ") {
                suuji_yomi = suuji_yomi.substr(0, suuji_yomi.size() - 3) + L"ク";
                return {suuji_yomi, tani_yomi};
            }
        } else if (suuji.back() == L'4') {
            if (suuji_yomi.size() >= 2 && suuji_yomi.substr(suuji_yomi.size() - 2) == L"ヨン") {
                suuji_yomi = suuji_yomi.substr(0, suuji_yomi.size() - 2) + L"ヨ";
                return {suuji_yomi, tani_yomi};
            }
        }
    } else if (josuushi == L"年間") {
        if (suuji.back() == L'4') {
            if (suuji_yomi.size() >= 2 && suuji_yomi.substr(suuji_yomi.size() - 2) == L"ヨン") {
                suuji_yomi = suuji_yomi.substr(0, suuji_yomi.size() - 2) + L"ヨ";
                return {suuji_yomi, tani_yomi};
            }
        }
    }

    return {L"", tani_yomi}; // Return the original tani_yomi if no condition matches
}

std::pair<std::wstring, std::wstring> do_suusi_yomi(const std::wstring& suuji, std::wstring tani_yomi_str, bool yamato = false,
                                                   bool is_eigo = false, bool onekanji = false, std::wstring josuushi = L"") {
    print("do_suusi_yomi called");
    std::vector<std::wstring> tani_yomi;
    for (wchar_t c : tani_yomi_str) {
        tani_yomi.push_back(std::wstring(1, c));
    }
    print("suuji : ",suuji);
    print("stani_yomiuuji : ",tani_yomi_str);
    print("yamato",yamato);
    print("is_eigo",is_eigo);
    print("onekanji",onekanji);

    std::wstring suuji_yomi;
    bool yamato_change = false;

    if (!josuushi.empty()) {
        print("josuushi : ",josuushi);
        auto result = judge_jikaN_neNkan_special(josuushi, suuji, tani_yomi);
        if (!result.first.empty()) {
            suuji_yomi = result.first;
            tani_yomi = result.second;
            tani_yomi_str = join(tani_yomi,L"");
            return std::make_pair(suuji_yomi, tani_yomi_str);
        }
    }

    if (std::find(normal_list.begin(), normal_list.end(), tani_yomi[0]) != normal_list.end()) {
        print("normal_list");
        print("onekanji",onekanji);
        suuji_yomi = num2yomi(suuji, false, false, false, onekanji);
        print("suuji_yomi",suuji_yomi);
        if (yamato) {
            auto yamato_result = yamato_replace(suuji, suuji_yomi);
            suuji_yomi = std::get<0>(yamato_result);
            yamato_change = std::get<1>(yamato_result);
        }
        tani_yomi_str = join(tani_yomi,L"");
    } else if (std::find(ka_list.begin(), ka_list.end(), tani_yomi[0]) != ka_list.end()) {
        print("ka_list");
        std::vector<std::wstring> specials = is_eigo ? std::vector<std::wstring>{L"6", L"8", L"10"}
                                                     : std::vector<std::wstring>{L"1", L"6", L"8", L"10"};
        suuji_yomi = num2yomi(suuji, false, false, false, onekanji);
        if (yamato) {
            auto yamato_result = yamato_replace(suuji, suuji_yomi);
            suuji_yomi = std::get<0>(yamato_result);
            yamato_change = std::get<1>(yamato_result);
        }
        bool is_special = suuji_special_judge(suuji, specials, true);
        print("is_special",is_special);
        if (is_special && !yamato_change) {
            suuji_yomi[suuji_yomi.size() - 1] = L'ッ';
        }
        tani_yomi_str = join(tani_yomi,L"");
    } else if (std::find(sa_list.begin(), sa_list.end(), tani_yomi[0]) != sa_list.end() || std::find(ta_list.begin(), ta_list.end(), tani_yomi[0]) != ta_list.end()) {
        print("sa_list ta_list");
        std::vector<std::wstring> specials = {L"1", L"8", L"10"};
        suuji_yomi = num2yomi(suuji, false, false, false, onekanji);
        if (yamato) {
            auto yamato_result = yamato_replace(suuji, suuji_yomi);
            suuji_yomi = std::get<0>(yamato_result);
            yamato_change = std::get<1>(yamato_result);
        }
        bool is_special = suuji_special_judge(suuji, specials);
        print("is_special",is_special);
        if (is_special && !yamato_change) {
            suuji_yomi[suuji_yomi.size() - 1] = L'ッ';
        }
        tani_yomi_str = join(tani_yomi,L"");
    } else if (std::find(pa_list.begin(), pa_list.end(), tani_yomi[0]) != pa_list.end()) {
        print("pa_list");
        std::vector<std::wstring> specials = {L"10"};
        std::wcout << L"suuji:" << suuji << std::endl;
        std::wcout << L"onekanji:" << onekanji << std::endl;
        suuji_yomi = num2yomi(suuji, false, false, false, onekanji);
        std::wcout << L"suuji_yomi" << suuji_yomi << std::endl;
        if (yamato) {
            auto yamato_result = yamato_replace(suuji, suuji_yomi);
            suuji_yomi = std::get<0>(yamato_result);
            yamato_change = std::get<1>(yamato_result);
        }
        bool is_special = suuji_special_judge(suuji, specials);
        print("is_special",is_special);
        if (is_special && !yamato_change) {
            suuji_yomi[suuji_yomi.size() - 1] = L'ッ';
        }
        tani_yomi_str = join(tani_yomi,L"");
        std::wcout << L"suuji_yomi2" << suuji_yomi << std::endl;
    } else if (std::find(ha_list.begin(), ha_list.end(), tani_yomi[0]) != ha_list.end()) {
        print("ha_list");
        std::wcout << L"単位:ha" << std::endl;
        std::vector<std::wstring> specials = is_eigo ? std::vector<std::wstring>{L"1", L"6", L"8", L"10"}
                                                     : std::vector<std::wstring>{L"1", L"6", L"8", L"10"};
        std::vector<std::wstring> specials2 = {L"3"};
        std::vector<std::wstring> special_B = {L"本", L"杯", L"匹", L"本立て", L"疋"};
        std::vector<std::wstring> special_H = {L"平方キロメートル", L"品目", L"平方キロ", L"部屋", L"平方メートル", L"平方ミリメートル",
                                                L"平方センチメートル", L"平方", L"平米", L"柱"};
        suuji_yomi = num2yomi(suuji, false, false, false, onekanji);
        if (is_eigo) {
            // Implement logic for English case
            tani_yomi_str = join(tani_yomi,L"");
        } else if (std::find(special_H.begin(), special_H.end(), josuushi) != special_H.end()) {
            // Implement logic for special_H case
            tani_yomi_str = join(tani_yomi,L"");
        } else {
            if (yamato) {
                auto yamato_result = yamato_replace(suuji, suuji_yomi);
                suuji_yomi = std::get<0>(yamato_result);
                yamato_change = std::get<1>(yamato_result);
                specials = {L"10"};
            }
            bool is_special = suuji_special_judge(suuji, specials);
            if (is_special && !yamato_change) {
                suuji_yomi[suuji_yomi.size() - 1] = L'ッ';
                if (tani_yomi[0] == L"ハ") {
                    tani_yomi[0] = L"パ";
                } else if (tani_yomi[0] == L"ヒ") {
                    tani_yomi[0] = L"ピ";
                } else if (tani_yomi[0] == L"フ") {
                    tani_yomi[0] = L"プ";
                } else if (tani_yomi[0] == L"ヘ") {
                    tani_yomi[0] = L"ペ";
                } else if (tani_yomi[0] == L"ホ") {
                    tani_yomi[0] = L"ポ";
                }
            }
            bool is_special2 = suuji_special_judge(suuji, specials2);
            //is_special2 = is_special2 || num2yomi(suuji).substr(num2yomi(suuji).size() - 1) == L"ン";
            if (is_special2 && !yamato_change) {
                if (std::find(special_B.begin(), special_B.end(), josuushi) != special_B.end()) {
                    // std::wcout << L"specialB" << std::endl;
                    // std::wcout << L"tani_yomi:" << tani_yomi_str << std::endl;
                    // Implement logic for special_B case
                    if (tani_yomi[0] == L"ハ") {
                        tani_yomi[0] = L"バ";
                    } else if (tani_yomi[0] == L"ヒ") {
                        tani_yomi[0] = L"ビ";
                    } else if (tani_yomi[0] == L"フ") {
                        tani_yomi[0] = L"ブ";
                    } else if (tani_yomi[0] == L"ヘ") {
                        tani_yomi[0] = L"ベ";
                    } else if (tani_yomi[0] == L"ホ") {
                        tani_yomi[0] = L"ボ";
                    }
                }
                else if (!yamato){
                    if (tani_yomi[0] == L"ハ") {
                        tani_yomi[0] = L"パ";
                    } else if (tani_yomi[0] == L"ヒ") {
                        tani_yomi[0] = L"ピ";
                    } else if (tani_yomi[0] == L"フ") {
                        tani_yomi[0] = L"プ";
                    } else if (tani_yomi[0] == L"ヘ") {
                        tani_yomi[0] = L"ペ";
                    } else if (tani_yomi[0] == L"ホ") {
                        tani_yomi[0] = L"ポ";
                    }
                }
            }
            tani_yomi_str = join(tani_yomi,L"");
        }
    } else {
        print("単位分類不明");
        suuji_yomi = num2yomi(suuji, false, false, false, onekanji);
        tani_yomi_str = join(tani_yomi,L"");
    }
    print("do_suusi_yomi done");
    print("suuji_yomi",wstr_to_utf8(suuji_yomi));
    print("tani_yomi",wstr_to_utf8(tani_yomi_str));
    return std::make_pair(suuji_yomi, tani_yomi_str);
}

std::wstring add_top_one(const std::wstring& japa) {
    std::vector<wchar_t> list_(japa.begin(), japa.end());
    std::wstring prev_elem = L"";
    std::wstring out_list;
    
    for (wchar_t elem : list_) {
        std::wstring elem_w = std::wstring(1,elem);
        if (prev_elem != L"" && kanD2.find(prev_elem) != kanD2.end() && kanD2.find(std::wstring(1,elem)) != kanD2.end()) {
            elem_w = L"一" + elem_w;
        }
        out_list += elem;
        prev_elem = elem;
    }
    return out_list;
}

// std::wstring kanji2num_cell(const std::wstring& japa) {
//     std::wstring output = L"";
//     for (wchar_t ja : japa) {
//         std::wstring jaStr(1, ja);  // Convert wchar_t to std::wstring
//         if (kanD1.find(jaStr) != kanD1.end()) {
//             output += kanD1[jaStr];
//         } else if (std::regex_match(jaStr, num_p)) {
//             output += ja;
//         } else if (ja == L'.') {
//             output += ja;
//         }
//     }

//     if (output.substr(0, 1) == L"0" && output.size() > 1) {
//         if (japa.substr(0, 1) != L"〇" || japa == L"十") {
//             output = L"1" + output.substr(1);
//         }
//     }

//     return output;
// }


// std::wstring _kanji2num(const std::wstring& japa) {
//     std::wstring tmp = L"";
//     std::vector<std::wstring> tmp_list;
//     for (wchar_t ja : japa) {
//         if (kanD2.find(std::wstring(1, ja)) != kanD2.end()) {
//             tmp += ja;
//             tmp_list.push_back(tmp);
//             tmp = L"";
//         } else {
//             tmp += ja;
//         }
//     }
//     if (tmp.size() > 0) {
//         tmp_list.push_back(tmp);
//     }

//     std::wstring output = L"";
//     std::wstring prev_out = L"";
//     for (const std::wstring& kan : tmp_list) {
//         std::wstring out = kanji2num_cell(kan);
//         std::wstring out2;
//         if (!output.empty() && out.size() > prev_out.size()) {
//             if (kan.size() == 1) {
//                 out2 = prev_out + out.substr(1);
//             } else {
//                 out2 = prev_out.substr(0, prev_out.size() - 1) + out;
//             }
//         } else {
//             out2 = prev_out.substr(0, prev_out.size() - out.size()) + out;
//         }
//         prev_out = out;
//         output = output.substr(0, output.size() - out.size()) + out2;
//     }
//     return output;
// }

std::pair<std::wstring, bool> kanji2num(const std::wstring& japa) {
    print("kanji2num called ",wstr_to_utf8(japa));
    bool onekanji = kanD2.find(japa) != kanD2.end();
    std::wstring japa_replaced = replace_all(japa,L",",L"");

    std::wregex pattern(L"^([0-9]+\\.[0-9]+)(万|億|兆)");
    std::wsmatch match;

    if (std::regex_search(japa_replaced, match, pattern)) {
        // Extract number part and kanji unit part
        std::wstring num_part = match[1].str();
        std::wstring kanji_unit = match[2].str();
        
        print("Found pattern - num_part:", wstr_to_utf8(num_part), " kanji_unit:", wstr_to_utf8(kanji_unit));
        
        // Get reading for number part using num2yomi
        std::wstring num_reading = num2yomi(num_part, false, false, false, false);
        print("num2yomi res:",wstr_to_utf8(num_reading));
        
        // Get katakana reading for kanji unit from dictionary
        std::wstring kanji_reading = L"";
        if (kanD2yomi.find(kanji_unit) != kanD2yomi.end()) {
            kanji_reading = kanD2yomi[kanji_unit];
        }
        
        // Combine readings
        std::wstring combined_reading = num_reading + kanji_reading;
        print("Combined reading:", wstr_to_utf8(combined_reading));
        
        return {combined_reading, onekanji};
    }

    long long kanji_num = kanji2int(japa_replaced);
    //print("kanji2int done ",kanji_num);
    // Convert the integer result to std::wstring
    std::wstring kanji_num_str = std::to_wstring(kanji_num);
    print("kanji_num_str",wstr_to_utf8(kanji_num_str));
    return {kanji_num_str, onekanji};
}

// std::wstring kanji2num(const std::wstring& japa, bool& onekanji) {
//     print("kanji2num called",wstr_to_utf8(japa));
//     bool isKanD2 = kanD2.find(japa) != kanD2.end();
//     onekanji = isKanD2;

//     std::wstring tmp = L"";
//     std::vector<std::wstring> tmp_list;
//     for (wchar_t ja : japa) {
//         if (std::find(kanD3.begin(), kanD3.end(), std::wstring(1, ja)) != kanD3.end()) {
//             if (!tmp.empty()) {
//                 tmp_list.push_back(tmp);
//             }
//             tmp = L"";
//             if (tmp_list.empty()) {
//                 tmp_list.push_back(L"一");
//             } else {
//                 tmp_list.back() = add_top_one(tmp_list.back());
//             }
//             tmp_list.push_back(std::wstring(1, ja));
//         } else {
//             tmp += ja;
//         }
//     }
//     if (!tmp.empty()) {
//         tmp_list.push_back(tmp);
//     }
//     if (!tmp_list.empty() && std::find(kanD3.begin(), kanD3.end(), tmp_list.back()) == kanD3.end()) {
//         tmp_list.back() = add_top_one(tmp_list.back());
//     }

//     std::wstring tmp_out = L"";
//     std::vector<std::wstring> outputs;
//     bool prev_key = false;
//     for (const std::wstring& tmp : tmp_list) {
//         std::wstring out = _kanji2num(tmp);
//         if (prev_key) {
//             outputs.push_back(tmp_out);
//             tmp_out = L"";
//         }
//         prev_key = false;
//         if (std::find(kanD3.begin(), kanD3.end(), tmp) != kanD3.end()) {
//             prev_key = true;
//         }
//         tmp_out += out;
//     }
//     if (!tmp_out.empty()) {
//         outputs.push_back(tmp_out);
//     }

//     std::wstring output = L"";
//     for (const std::wstring& out : outputs) {
//         if (output.size() > out.size()) {
//             output = output.substr(0, output.size() - out.size()) + out;
//         } else {
//             output += out;
//         }
//     }

//     return output;
// }

SuusiYomi::SuusiYomi(const suusi_D_type& suusi_D)
    : suusi_D(suusi_D) 
{
}

bool SuusiYomi::judge_suusi(const std::wstring& kei) {
    return suusi_D.find(kei) != suusi_D.end();
}

bool SuusiYomi::judge_suuji(const std::wstring& kei) {
    return std::regex_match(kei, allnum_p);
}

bool SuusiYomi::judge_suuji_and_mark(const std::wstring& kei) {
    if (std::regex_search(kei.substr(0, 1), num_p) && std::regex_search(kei.substr(kei.size() - 1), num_p)) {
        if (kei.find(L",") != std::wstring::npos || kei.find(L".") != std::wstring::npos) {
            return true;
        }
    }
    return false;
}

bool SuusiYomi::judge_suuji_include(const std::wstring& kei) {
    return std::regex_search(kei, allnum_p);
}

std::tuple<std::vector<std::wstring>,
            std::vector<std::wstring>,
            std::vector<std::wstring>> 
            SuusiYomi::process(std::vector<std::wstring> japa_list, 
                                std::vector<std::wstring> hira_list, 
                                std::vector<std::wstring> hinshi_list) {
        print("SuusiYomi process called");
        std::vector<size_t> remove_ids;
        std::vector<std::wstring> tmp_ja;
        bool is_prev = false;
        bool onekanji = false;

        for (size_t idx = 0; idx < japa_list.size(); ++idx) {
            onekanji = false;
            std::wstring japa = japa_list[idx];
            std::wstring hira = hira_list[idx];
            std::wstring hin = hinshi_list[idx];
            // print("ja", wstr_to_utf8(japa));
            // print("hi", wstr_to_utf8(hira));
            // print("hin", wstr_to_utf8(hin));

            bool is_suuji = judge_suuji(japa) || judge_suuji_and_mark(japa);
            bool is_include_suuji = judge_suuji_include(japa);

            if (is_suuji){
                print("is_suuji");
                // 漢数字を数字に変換
                std::wstring japa_su;
                if (std::regex_search(japa, kannum_p)) {
                    std::tie(japa_su, onekanji) = kanji2num(japa);
                    //std::wcout << L"kanji: " << japa << L" japa_su: " << japa_su << L" onekanji: " << onekanji << std::endl;
                } else {
                    japa_su = japa;
                }
                print("japa_su",japa_su);

                // 数字と単位が別形態素のときの処理
                std::wstring next_japa;
                if (idx + 1 < japa_list.size()) {
                    next_japa = japa_list[idx + 1];
                    print("next_japa", wstr_to_utf8(next_japa));
                } else {
                    std::wcout << L"数字の次のインデックス無し" << std::endl;
                    std::wstring suuji_yomi = num2yomi(japa_su, false, false, false, onekanji);
                    print("suuji_yomi", wstr_to_utf8(suuji_yomi));
                    if (hira.find(L"▁") != std::wstring::npos || hira.empty()) {
                        std::wcout << L"hira無し" << std::endl;
                        hira_list[idx] = suuji_yomi;
                        tmp_ja.clear();
                    }
                    continue;
                }

                // is_suusi logic
                bool is_suusi = judge_suusi(next_japa);
                if (is_suusi){
                    print("next_japa is_suusi");
                    // try {
                        bool is_yamato = false;
                        bool is_eigo = false;
                        std::wstring yomi;
                        std::wstring info;
                        std::wstring tani_japa;
                        std::string next_japa_str = wstr_to_utf8(next_japa);

                        if (suusi_D.find(next_japa) != suusi_D.end()) {
                            auto& value = suusi_D[next_japa];
                            if (!value.empty()) {
                                yomi = std::get<0>(value[0]);
                                info = std::get<1>(value[0]);
                                print("数詞あり",wstr_to_utf8(japa),wstr_to_utf8(next_japa));
                                print("yomi",wstr_to_utf8(yomi),wstr_to_utf8(info));
                                tani_japa = next_japa;
                            }
                        }
                        //次の次も含めて助数詞じゃないかチェック
                        if(idx + 2 < japa_list.size()){
                            std::wstring next_next_japa = japa_list[idx + 2];
                            std::wstring trg_japa = next_japa + next_next_japa;
                            std::string trg_japa_str = wstr_to_utf8(trg_japa);
                            if (suusi_D.find(trg_japa) != suusi_D.end()) {
                                auto& value = suusi_D[trg_japa];
                                if (!value.empty()) {
                                    yomi = std::get<0>(value[0]);
                                    info = std::get<1>(value[0]);
                                    tani_japa = trg_japa;
                                    remove_ids.push_back(idx + 2);
                                }
                            }
                            // else {throw "not suusi";}
                        }
                        if (info == L"和") {
                            print("is_yamato");
                            is_yamato = true;
                        } else if (info == L"英") {
                            print("is_eigo");
                            is_eigo = true;
                        }
                        if (tmp_ja.size() > 0) {
                            japa = join(tmp_ja,L"") + japa;
                            print("spefvbsdtjhdrtg",wstr_to_utf8(japa));
                            if (std::regex_search(japa, kannum_p)) {
                                std::tie(japa_su, onekanji) = kanji2num(japa);
                            } else {
                                japa_su = japa;
                            }
                            for (int k = 0; k < tmp_ja.size(); k++) {
                                remove_ids.push_back(idx - (k + 1));
                            }
                            tmp_ja.clear();
                        }
                        std::wstring suuji_yomi, tani_yomi;
                        if (std::count(japa.begin(), japa.end(), L'.') == 1 && std::regex_search(japa.substr(japa.rfind(L".") + 1), kannum_p)) {
                            std::wstring pre_num = japa_su.substr(0, japa_su.rfind(L".") + 1);
                            std::wstring post_num = japa_su.substr(japa_su.rfind(L".") + 1);
                            print("pre_num",wstr_to_utf8(pre_num));
                            print("post_num",wstr_to_utf8(post_num));
                            suuji_yomi = num2yomi(pre_num);
                            std::wstring suuji_yomi_;
                            std::tie(suuji_yomi_, tani_yomi) = do_suusi_yomi(post_num, yomi, is_yamato, is_eigo, onekanji, tani_japa);

                            suuji_yomi += suuji_yomi_;

                            std::wregex katakana_pattern(L"^[\\u30A0-\\u30FF]+$");
                            
                            if (std::regex_match(japa_su, katakana_pattern)) {
                                suuji_yomi = japa_su; // japa_su がカタカナのみの場合：すでに読みを特定しているため強制的にjapa_suを読みとして採用
                            }

                            print("tani_yomitani_yomitani_yomi",tani_yomi);
                        } else {
                            std::tie(suuji_yomi, tani_yomi) = do_suusi_yomi(japa_su, yomi, is_yamato, is_eigo, onekanji, tani_japa);
                            print("tani_yomitani_yomitani_yomiaaaa",tani_yomi);
                        }

                        hira_list[idx] = suuji_yomi;
                        japa_list[idx] = japa;
                        hira_list[idx + 1] = tani_yomi;
                        japa_list[idx + 1] = tani_japa;

                    // } catch (...) {
                    //     //数字だけとりあえず読み登録
                    //     print("数字だけとりあえず読み登録");
                    //     std::wstring suuji_yomi = num2yomi(japa_su, onekanji);
                    //     print("suuji_yomi ",wstr_to_utf8(suuji_yomi));
                    //     hira_list[idx] = suuji_yomi;
                    //     tmp_ja.push_back(japa);
                    //     is_prev = true;
                    //     continue;
                    // }
                } else {
                    // 20230316追加 電話番号処理
                    bool simple_ = false;
                    if (japa_su.substr(0, 4) == L"0120" || japa_su.substr(0, 4) == L"0570") {
                        simple_ = true;
                    }
                    std::wstring suuji_yomi = num2yomi(japa_su, simple_, false, false, onekanji);
                    print("suuji_yomi 矯正:",suuji_yomi);

                    // 辞書参照で読みが取得できている場合は、辞書の読みを優先する
                    if (hira.find(L"▁") != std::wstring::npos || hira.empty()) {
                        print("force set yomi");
                        hira_list[idx] = suuji_yomi;
                    }

                    // tmp に追加
                    tmp_ja.push_back(japa);
                    // tmp_ja_su.push_back(japa_su);
                    is_prev = true;
                    continue;
                }
            } 
            else if (is_include_suuji) {
                std::wstring estim_su, estim_suusi, yomi, info, suuji_yomi, tani_yomi, keitaiso;
                size_t res_len;
                std::wsmatch res;
                if (regex_search(japa, res, allnum_p)) {
                    if (hira_list[idx].find(L"▁") != std::wstring::npos) {
                        std::wstring estim_ja = res[0].str();
                        res_len = estim_ja.length();
                        if (estim_ja == japa.substr(0, res_len)) {
                            if (regex_search(estim_su, kannum_p)) {
                                std::tie(estim_su,onekanji) = kanji2num(estim_ja);
                            }
                            else{
                                estim_su = estim_ja;
                            }
                            estim_suusi = japa.substr(res_len);
                            if (judge_suuji(estim_suusi)){
                                print("合体数詞");
                                //try {
                                    bool is_yamato = false;
                                    bool is_eigo = false;

                                    if (suusi_D.find(estim_suusi) != suusi_D.end()) {
                                        auto& value = suusi_D[estim_suusi];
                                        if (!value.empty()) {
                                            yomi = std::get<0>(value[0]);
                                            info = std::get<1>(value[0]);
                                        }
                                    }
                                    else {
                                        //数字だけとりあえず読み登録
                                        suuji_yomi = num2yomi(estim_su,false,false,false,onekanji);
                                        hira_list[idx] = suuji_yomi;
                                        tmp_ja.clear();
                                        continue;
                                    }
                                    // auto suusi_d_item = suusi_D[estim_suusi].items().begin();
                                    // yomi = suusi_d_item.value();
                                    // info = suusi_d_item.key();
                                    print("数詞あり");
                                    if (info == L"和") {
                                        is_yamato = true;
                                    } else if (info == L"英") {
                                        is_eigo = true;
                                    }
                                    if (tmp_ja.size() > 0) {
                                        print("len(tmp_ja) > 0");
                                        //estim_ja = accumulate(tmp_ja.begin(), tmp_ja.end(), estim_ja);
                                        estim_ja = join(tmp_ja,L"") + estim_ja;
                                        if (regex_search(estim_ja, kannum_p)) {
                                            std::tie(estim_su,onekanji) = kanji2num(estim_ja);
                                        } else {
                                            estim_su = estim_ja;
                                        }
                                        for (size_t k = 0; k < tmp_ja.size(); ++k) {
                                            remove_ids.push_back(idx - static_cast<int>(k + 1));
                                        }
                                        tmp_ja.clear();
                                    }
                                    tie(suuji_yomi, tani_yomi) = do_suusi_yomi(estim_su, yomi, is_yamato, is_eigo, onekanji, estim_suusi);
                                    print("tani_yomitani_yomitani_yomihrhrhrhrhr",tani_yomi);
                                    yomi = suuji_yomi + tani_yomi;
                                    keitaiso = estim_ja + estim_suusi;
                                    hira_list[idx] = yomi;
                                    japa_list[idx] = keitaiso;
                                // } catch (...) {
                                //     //数字だけとりあえず読み登録
                                //     suuji_yomi = num2yomi(estim_su,onekanji);
                                //     hira_list[idx] = suuji_yomi;
                                //     tmp_ja.clear();
                                //     continue;
                                // }
                            }
                        }
                    }
                }
            }
            else{
                if (find(special_marks.begin(), special_marks.end(), japa) != special_marks.end()) {
                    if (!tmp_ja.empty()) {
                        tmp_ja.push_back(japa);
                        continue;
                    }
                }
                tmp_ja.clear();
            }
        }

        // Remove elements at specified indices
        if (remove_ids.size() > 0) {
            std::vector<std::wstring> new_japa_list;
            std::vector<std::wstring> new_hira_list;
            std::vector<std::wstring> new_hinshi_list;

            for (size_t i = 0; i < japa_list.size(); ++i) {
                if (std::find(remove_ids.begin(), remove_ids.end(), i) == remove_ids.end()) {
                    new_japa_list.push_back(japa_list[i]);
                    new_hira_list.push_back(hira_list[i]);
                    new_hinshi_list.push_back(hinshi_list[i]);
                }
            }

            japa_list = new_japa_list;
            hira_list = new_hira_list;
            hinshi_list = new_hinshi_list;
        }
        // Return the processed lists
        return std::make_tuple(japa_list, hira_list, hinshi_list);
    }