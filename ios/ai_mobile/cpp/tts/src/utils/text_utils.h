#ifndef TEXT_UTILS_HPP
#define TEXT_UTILS_HPP
#pragma once

#include <vector>
#include <string>
#include <fstream>
#include <iostream>
#include <cstdint>
#include <utility>
#include <locale>
#include <codecvt>
#include <map>
#include <unordered_map>

inline std::wstring hankakuFilter(const std::wstring& text) {
    std::unordered_map<wchar_t, wchar_t> hankaku_map;
    
    // 全角記号・英数字を半角に変換
    for (int i = 0; i < 94; ++i) {
        hankaku_map[static_cast<wchar_t>(0xFF01 + i)] = static_cast<wchar_t>(0x21 + i);
    }

    // 全角スペースを半角スペースに変換
    hankaku_map[static_cast<wchar_t>(0x3000)] = static_cast<wchar_t>(0x20);

    std::wstring result = text;
    for (wchar_t& c : result) {
        auto it = hankaku_map.find(c);
        if (it != hankaku_map.end()) {
            c = it->second;
        }
    }
    return result;
}

inline std::vector<std::wstring> read_text(std::string path){
    /*
    txtから1行ずつ読み込みvectorに追加
    */
    std::vector<std::wstring> lines;  // テキストの行を格納するベクター

    // テキストファイルを開く
    std::wifstream file(path);
    file.imbue(std::locale(""));  // ロケールを設定してワイド文字列として読み込む

    if (!file) {
        std::cerr << "ファイルを開けませんでした。" << std::endl;
        return lines;
    }

    std::wstring line;
    while (std::getline(file, line)) {
        lines.push_back(line);
    }
    return lines;
}

enum class FileMode { Write, Append };

inline void save_text(const std::string& path, const std::vector<std::wstring>& texts_list, FileMode mode = FileMode::Write) {
    /*
    テキストリストを1要素1行でtxtファイルに出力 mode = 新規or追記
    */
    // テキストファイルを開く
    std::wofstream file;
    std::ios_base::openmode fileMode;

    if (mode == FileMode::Append) {
        fileMode = std::ios_base::app;  // Append mode
    } else {
        fileMode = std::ios_base::out;  // Write mode (default)
    }

    file.open(path, fileMode);
    file.imbue(std::locale(""));

    if (!file) {
        std::cerr << "ファイルを開けませんでした。" << std::endl;
        return;
    }

    for (const auto& line : texts_list) {
        file << line << std::endl;
    }
}

inline std::wstring join(const std::vector<std::wstring>& items, const std::wstring& delimiter) {
    /*
    delimiterで文字列リストを連結
    ex)
    input : std::vector<std::wstring>{"今日","の","天気"};
    output = join(input,"*")
    output : "今日*の*天気"
    */
    std::wstring result;

    if (!items.empty()) {
        result = items[0];

        for (size_t i = 1; i < items.size(); ++i) {
            result += delimiter + items[i];
        }
    }

    return result;
}

inline std::vector<std::wstring> split(const std::wstring& text, const std::wstring& delimiter) {
    std::vector<std::wstring> result;
    std::wstring current;

    for (wchar_t ch : text) {
        if (delimiter.find(ch) != std::wstring::npos) {
            result.push_back(current);
            current.clear();
        } else {
            current += ch;
        }
    }

    result.push_back(current);

    return result;
}

//string => wstring
inline std::wstring utf8_to_wstr( const std::string& utf8 ) {
    std::wstring_convert<std::codecvt_utf8_utf16<wchar_t>> wcu8;
    return wcu8.from_bytes( utf8 );
}
//wstring => string
inline std::string wstr_to_utf8( const std::wstring& utf16 ) {
    std::wstring_convert<std::codecvt_utf8_utf16<wchar_t>> wcu8;
    return wcu8.to_bytes( utf16 );
}


inline std::map<std::wstring, std::wstring> hahe_D = {
    {L"からには", L"カラニワ"},
    {L"あるいは", L"アルイワ"},
    {L"おそらくは", L"オソラクワ"},
    {L"さては", L"サテワ"},
    {L"じつは", L"ジツワ"},
    {L"それでは", L"ソレデワ"},
    {L"それはちょっと", L"ソレワチョット"},
    {L"それはひどい", L"ソレワヒドイ"},
    {L"ついては", L"ツイテワ"},
    {L"では", L"デワ"},
    {L"ときには", L"トキニワ"},
    {L"とはいえ", L"トワイエ"},
    {L"ならでは", L"ナラデワ"},
    {L"ひいては", L"ヒイテワ"},
    {L"まずは", L"マズワ"},
    {L"または", L"マタワ"},
    {L"もしくは", L"モシクワ"},
    {L"それは", L"ソレワ"},
    {L"は", L"ワ"},
    {L"へ", L"エ"},
    {L"こんにちは", L"コンニチワ"},
    {L"コンニチハ", L"コンニチワ"},
    {L"こんばんは", L"コンバンワ"},
    {L"コンバンハ", L"コンバンワ"},
    {L"こんにちは。", L"コンニチワ"}
};

inline std::map<std::wstring, std::wstring> hahe_inv_D = {
    {L"カラニワ", L"からには"},
    {L"アルイワ", L"あるいは"},
    {L"オソラクワ", L"おそらくは"},
    {L"サテワ", L"さては"},
    {L"ジツワ", L"じつは"},
    {L"ソレデワ", L"それでは"},
    {L"ソレワチョット", L"それはちょっと"},
    {L"ソレワヒドイ", L"それはひどい"},
    {L"ツイテワ", L"ついては"},
    {L"デワ", L"では"},
    {L"トキニワ", L"ときには"},
    {L"トワイエ", L"とはいえ"},
    {L"ナラデワ", L"ならでは"},
    {L"ヒイテワ", L"ひいては"},
    {L"マズワ", L"まずは"},
    {L"マタワ", L"または"},
    {L"モシクワ", L"もしくは"},
    {L"ソレワ", L"それは"},
    {L"ワ", L"は"},
    {L"エ", L"へ"},
    {L"こんにちは", L"コンニチワ"},
    {L"コンニチワ", L"コンニチワ"},
    {L"コンバンワ", L"こんばんは"},
    {L"コンバンワ", L"こんばんは"},
    {L"コンニチワ", L"こんにちは"}
};

inline std::map<std::wstring, std::wstring> hahe_D_roma = {
    {L"からには", L"karaniwa"},
    {L"あるいは", L"aruiwa"},
    {L"おそらくは", L"osorakuwa"},
    {L"さては", L"satewa"},
    {L"じつは", L"jitsuwa"},
    {L"それでは", L"soredewa"},
    {L"それはちょっと", L"sorewachoQto"},
    {L"それはひどい", L"sorewahidoi"},
    {L"ついては", L"tsuitewa"},
    {L"では", L"dewa"},
    {L"ときには", L"tokiniwa"},
    {L"とはいえ", L"towaie"},
    {L"ならでは", L"naradewa"},
    {L"ひいては", L"hiitewa"},
    {L"まずは", L"mazuwa"},
    {L"または", L"matawa"},
    {L"もしくは", L"moshikuwa"},
    {L"それは", L"sorewa"},
    {L"は", L"wa"},
    {L"へ", L"e"},
    {L"こんにちは", L"koNnichiwa"},
    {L"コンニチハ", L"koNnichiwa"},
    {L"こんばんは", L"koNbaNwa"},
    {L"コンバンハ", L"koNbaNwa"},
    {L"こんにちは。", L"koNnichiwa"}
};

inline std::map<std::wstring, std::wstring> hahe_inv_D_roma = {
    {L"karaniwa", L"からには"},
    {L"aruiwa", L"あるいは"},
    {L"osorakuwa", L"おそらくは"},
    {L"satewa", L"さては"},
    {L"jitsuwa", L"じつは"},
    {L"soredewa", L"それでは"},
    {L"sorewachoQto", L"それはちょっと"},
    {L"sorewahidoi", L"それはひどい"},
    {L"tsuitewa", L"ついては"},
    {L"dewa", L"では"},
    {L"tokiniwa", L"ときには"},
    {L"towaie", L"とはいえ"},
    {L"naradewa", L"ならでは"},
    {L"hiitewa", L"ひいては"},
    {L"mazuwa", L"まずは"},
    {L"matawa", L"または"},
    {L"moshikuwa", L"もしくは"},
    {L"sorewa", L"それは"},
    {L"wa", L"は"},
    {L"e", L"へ"},
    {L"koNnichiwa", L"こんにちは"},
    {L"koNbaNwa", L"こんばんは"}
};

inline std::vector<std::wstring> make_taco_list(const std::vector<std::wstring>& japa_list, const std::vector<std::wstring>& hira_list) {
    std::vector<std::wstring> out_list;
    for (size_t idx = 0; idx < japa_list.size(); ++idx) {
        if (hahe_D.find(japa_list[idx]) != hahe_D.end()) {
            out_list.push_back(hahe_D[japa_list[idx]]);
        } else {
            out_list.push_back(hira_list[idx]);
        }
    }
    return out_list;
}

inline std::vector<std::wstring> make_taco_list_roma(const std::vector<std::wstring>& japa_list, const std::vector<std::wstring>& roma_list) {
    std::vector<std::wstring> out_list;
    for (size_t idx = 0; idx < japa_list.size(); ++idx) {
        if (hahe_D.find(japa_list[idx]) != hahe_D.end()) {
            out_list.push_back(hahe_D_roma[japa_list[idx]]);
        } else {
            out_list.push_back(roma_list[idx]);
        }
    }
    return out_list;
}

inline std::vector<std::wstring> make_inv_taco_list(const std::vector<std::wstring>& japa_list, const std::vector<std::wstring>& hira_list) {
    std::vector<std::wstring> out_list;
    for (size_t idx = 0; idx < japa_list.size(); ++idx) {
        if (hahe_D.find(japa_list[idx]) != hahe_D.end() && hira_list[idx] == hahe_D[japa_list[idx]]) {
            // Add your jaconv.hira2kata conversion here
            out_list.push_back(japa_list[idx]); // Placeholder, replace with actual conversion
        } else {
            out_list.push_back(hira_list[idx]);
        }
    }
    return out_list;
}

inline std::wstring replace_all(const std::wstring& str, const std::wstring& from, const std::wstring& to) {
    std::wstring result = str; // Create a copy of the input string
    size_t pos = 0;

    while ((pos = result.find(from, pos)) != std::wstring::npos) {
        result.replace(pos, from.length(), to);
        pos += to.length();
    }

    return result;
}
inline std::string replaceSubstring(std::string original, const std::string& target, const std::string& replacement) {
    size_t startPos = original.find(target);
    if (startPos != std::string::npos) {
        original.replace(startPos, target.length(), replacement);
    }
    return original;
}
#endif  // TEXT_UTILS_HPP