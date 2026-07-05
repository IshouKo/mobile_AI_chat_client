#include <string>
#include <vector>
#include <tuple>
#include <unordered_map>
#include <regex>
#include <iostream>
#include <codecvt>
#include <locale>
#include "dict_class.h"

inline std::pair<std::wstring, std::vector<std::pair<std::wstring, std::wstring>>>
parse_phonetic_xml(const std::wstring& text) {
    std::wregex pattern(L"<phonetic\\s+reading=\\\"([^\\\"]+)\\\">([^<]+)</phonetic>");
    std::wsmatch match;

    std::wstring result;
    std::vector<std::pair<std::wstring, std::wstring>> replacements;

    auto it = text.begin();
    auto end = text.end();

    while (std::regex_search(it, end, match, pattern)) {
        result.append(it, match[0].first);    // タグ前のテキスト
        result.append(match[2].str());        // 実テキスト
        replacements.emplace_back(match[2].str(), match[1].str());
        it = match[0].second;                 // 次の検索へ
    }

    result.append(it, end); // 残りを追加

    return {result, replacements};
}

struct PhoneticReplacement {
    std::wstring word;
    std::wstring reading;
    size_t start;
    size_t end;
};

inline std::pair<std::wstring, std::vector<PhoneticReplacement>>
parse_phonetic_xml_with_positions(const std::wstring& text) {
    // 正規表現パターン（Pythonと一致させる）
    std::wregex pattern(L"<phonetic\\s+reading=\\\"([^\\\"]+)\\\">([^<]+)</phonetic>");
    std::wsmatch match;

    std::wstring result;
    std::vector<PhoneticReplacement> replacements;

    auto it = text.begin();
    auto end = text.end();

    size_t current_pos = 0;  // 結果テキスト中での現在位置を追跡

    while (std::regex_search(it, end, match, pattern)) {
        // タグの前までを結果に追加
        std::wstring prefix(it, match[0].first);
        result.append(prefix);
        current_pos += prefix.length();

        // タグ内の表示テキスト部分（match[2]）を追加
        const std::wstring& word = match[2].str();
        const std::wstring& reading = match[1].str();
        size_t start = current_pos;
        result.append(word);
        current_pos += word.length();
        size_t end_pos = current_pos;

        replacements.push_back({word, reading, start, end_pos});

        // 次の検索開始位置を更新
        it = match[0].second;
    }

    // 残りの部分を追加
    result.append(it, end);

    return {result, replacements};
}

inline std::wstring parse_phonetic_xml_add_to_user_D(const std::wstring& text, const std::shared_ptr<Dicts> dicts) {
    auto [clean_text, replacements] = parse_phonetic_xml(text);
    for (const auto& [word, yomi] : replacements) {
        dicts->add_to_user_D(word, yomi); // dict_pitchなど省略でOK
    }
    return clean_text;
}