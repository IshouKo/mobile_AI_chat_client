#include "romkan.hpp"

std::map<std::string, std::string> kanaToRomaji = {
    {"ア", "a"}, {"イ", "i"}, {"ウ", "u"}, {"エ", "e"}, {"オ", "o"},
    {"カ", "ka"}, {"キ", "ki"}, {"ク", "ku"}, {"ケ", "ke"}, {"コ", "ko"},
    {"サ", "sa"}, {"シ", "shi"}, {"ス", "su"}, {"セ", "se"}, {"ソ", "so"},
    {"タ", "ta"}, {"チ", "chi"}, {"ツ", "tsu"}, {"テ", "te"}, {"ト", "to"},
    {"ナ", "na"}, {"ニ", "ni"}, {"ヌ", "nu"}, {"ネ", "ne"}, {"ノ", "no"},
    {"ハ", "ha"}, {"ヒ", "hi"}, {"フ", "fu"}, {"ヘ", "he"}, {"ホ", "ho"},
    {"マ", "ma"}, {"ミ", "mi"}, {"ム", "mu"}, {"メ", "me"}, {"モ", "mo"},
    {"ヤ", "ya"}, {"ユ", "yu"}, {"ヨ", "yo"},
    {"ラ", "ra"}, {"リ", "ri"}, {"ル", "ru"}, {"レ", "re"}, {"ロ", "ro"},
    {"ワ", "wa"}, {"ヲ", "wo"}, {"ン", "n"},
    {"ガ", "ga"}, {"ギ", "gi"}, {"グ", "gu"}, {"ゲ", "ge"}, {"ゴ", "go"},
    {"ザ", "za"}, {"ジ", "ji"}, {"ズ", "zu"}, {"ゼ", "ze"}, {"ゾ", "zo"},
    {"ダ", "da"}, {"ヂ", "ji"}, {"ヅ", "zu"}, {"デ", "de"}, {"ド", "do"},
    {"バ", "ba"}, {"ビ", "bi"}, {"ブ", "bu"}, {"ベ", "be"}, {"ボ", "bo"},
    {"パ", "pa"}, {"ピ", "pi"}, {"プ", "pu"}, {"ペ", "pe"}, {"ポ", "po"},
    {"ァ", "xa"}, {"ィ", "xi"}, {"ゥ", "xu"}, {"ェ", "xe"}, {"ォ", "xo"},
    {"ャ", "xya"}, {"ュ", "xyu"}, {"ョ", "xyo"},
    {"ッ", "xtsu"}, {"ヴ", "vu"}, {"ヴァ", "va"}, {"ヴィ", "vi"}, {"ヴェ", "ve"}, {"ヴォ", "vo"},
    {"キャ", "kya"}, {"キュ", "kyu"}, {"キョ", "kyo"},
    {"ギャ", "gya"}, {"ギュ", "gyu"}, {"ギョ", "gyo"},
    {"シャ", "sha"}, {"シュ", "shu"}, {"ショ", "sho"}, {"シェ", "she"},
    {"ジャ", "ja"}, {"ジュ", "ju"}, {"ジョ", "jo"}, {"ジェ", "je"},
    {"チャ", "cha"}, {"チュ", "chu"}, {"チョ", "cho"}, {"チェ", "che"},
    {"ヂャ", "dya"}, {"ヂュ", "dyu"}, {"ヂョ", "dyo"},
    {"ニャ", "nya"}, {"ニュ", "nyu"}, {"ニョ", "nyo"},
    {"ヒャ", "hya"}, {"ヒュ", "hyu"}, {"ヒョ", "hyo"},
    {"ビャ", "bya"}, {"ビュ", "byu"}, {"ビョ", "byo"},
    {"ピャ", "pya"}, {"ピュ", "pyu"}, {"ピョ", "pyo"},
    {"ファ", "fa"}, {"フィ", "fi"}, {"フュ", "fu"}, {"フェ", "fe"}, {"フォ", "fo"}, 
    {"ミャ", "mya"}, {"ミュ", "myu"}, {"ミョ", "myo"},
    {"リャ", "rya"}, {"リュ", "ryu"}, {"リョ", "ryo"},
    {"ウィ", "wi"}, {"ヰ", "wi"}, {"ヱ", "we"}, {"ウェ", "we"},
    {"ウォ", "wo"},
    {"フゥ", "fu"},
    {"ディ", "di"},
    {"ティ", "ti"},
    {"ドゥ", "du"},
    {"ン'", "n'"},
    {"ー", "-"}
};

std::map<std::string, std::string> romajiToKana = {
    {"a", "ア"}, {"i", "イ"}, {"u", "ウ"}, {"e", "エ"}, {"o", "オ"},
    {"ka", "カ"}, {"ki", "キ"}, {"ku", "ク"}, {"ke", "ケ"}, {"ko", "コ"},
    {"sa", "サ"}, {"shi", "シ"}, {"si", "シ"}, {"su", "ス"}, {"se", "セ"}, {"so", "ソ"},
    {"ta", "タ"}, {"chi", "チ"}, {"ti", "チ"}, {"tsu", "ツ"},{"tu", "ツ"}, {"te", "テ"}, {"to", "ト"},
    {"na", "ナ"}, {"ni", "ニ"}, {"nu", "ヌ"}, {"ne", "ネ"}, {"no", "ノ"},
    {"ha", "ハ"}, {"hi", "ヒ"}, {"fu", "フ"}, {"hu", "フ"}, {"he", "ヘ"}, {"ho", "ホ"},
    {"ma", "マ"}, {"mi", "ミ"}, {"mu", "ム"}, {"me", "メ"}, {"mo", "モ"},
    {"ya", "ヤ"}, {"yu", "ユ"}, {"yo", "ヨ"},
    {"ra", "ラ"}, {"ri", "リ"}, {"ru", "ル"}, {"re", "レ"}, {"ro", "ロ"},
    {"wa", "ワ"}, {"wo", "ヲ"}, {"n", "ン"},  {"nn", "ン"},
    {"ga", "ガ"}, {"gi", "ギ"}, {"gu", "グ"}, {"ge", "ゲ"}, {"go", "ゴ"},
    {"za", "ザ"}, {"ji", "ジ"}, {"zi", "ジ"}, {"zu", "ズ"}, {"ze", "ゼ"}, {"zo", "ゾ"},
    {"da", "ダ"}, {"di", "ヂ"}, {"du", "ヅ"}, {"de", "デ"}, {"do", "ド"},
    {"ba", "バ"}, {"bi", "ビ"}, {"bu", "ブ"}, {"be", "ベ"}, {"bo", "ボ"},
    {"pa", "パ"}, {"pi", "ピ"}, {"pu", "プ"}, {"pe", "ペ"}, {"po", "ポ"},
    {"xa", "ァ"}, {"xi", "ィ"}, {"xu", "ゥ"}, {"xe", "ェ"}, {"xo", "ォ"},
    {"xya", "ャ"}, {"xyu", "ュ"}, {"xyo", "ョ"},
    {"xtsu", "ッ"}, {"vu", "ヴ"}, {"va", "ヴァ"}, {"vi", "ヴィ"}, {"ve", "ヴェ"}, {"vo", "ヴォ"},
    {"kya", "キャ"}, {"kyu", "キュ"}, {"kyo", "キョ"},
    {"gya", "ギャ"}, {"gyu", "ギュ"}, {"gyo", "ギョ"},
    {"sha", "シャ"}, {"shu", "シュ"}, {"sho", "ショ"}, {"she", "シェ"},
    {"ja", "ジャ"}, {"ju", "ジュ"}, {"jo", "ジョ"}, {"je", "ジェ"},
    {"cha", "チャ"}, {"chu", "チュ"}, {"cho", "チョ"}, {"che", "チェ"},
    {"tya", "チャ"}, {"tyu", "チュ"}, {"tyo", "チョ"}, {"tye", "チェ"},
    {"dya", "ヂャ"}, {"dyu", "ヂュ"}, {"dyo", "ヂョ"},
    {"nya", "ニャ"}, {"nyu", "ニュ"}, {"nyo", "ニョ"},
    {"hya", "ヒャ"}, {"hyu", "ヒュ"}, {"hyo", "ヒョ"},
    {"bya", "ビャ"}, {"byu", "ビュ"}, {"byo", "ビョ"},
    {"pya", "ピャ"}, {"pyu", "ピュ"}, {"pyo", "ピョ"},
    {"fa", "ファ"}, {"fi", "フィ"}, {"fe", "フェ"}, {"fo", "フォ"}, {"fu", "フュ"},
    {"mya", "ミャ"}, {"myu", "ミュ"}, {"myo", "ミョ"},
    {"rya", "リャ"}, {"ryu", "リュ"}, {"ryo", "リョ"},
    {"wi", "ウィ"}, {"wi", "ヰ"},  {"we", "ウェ"},{"we", "ヱ"},
    {"wo", "ウォ"},
    {"fu", "フゥ"},
    {"dyi", "ディ"},
    {"ti", "ティ"},
    {"du", "ドゥ"},
    {"n'", "ン'"},
    {"-", "ー"},
    {"ltu", "ッ"},
    // {"kka", "ッカ"}, {"kki", "ッキ"}, {"kku", "ック"}, {"kke", "ッケ"}, {"kko", "ッコ"},
    // {"ssa", "ッサ"}, {"sshi", "ッシ"}, {"ssu", "ッス"}, {"sse", "ッセ"}, {"sso", "ッソ"},
    // {"tta", "ッタ"}, {"cchi", "ッチ"}, {"ttsu", "ッツ"}, {"tte", "ッテ"}, {"tto", "ット"},
    // {"yya", "ッヤ"}, {"yyu", "ッユ"}, {"yyo", "ッヨ"},
    // {"rra", "ッラ"}, {"rri", "ッリ"}, {"rru", "ッル"}, {"rre", "ッレ"}, {"rro", "ッロ"},
    
};


std::wstring_convert<std::codecvt_utf8_utf16<wchar_t>> converter;

namespace romkan {

    std::string katakanaToRomaji(const std::string& katakana) {
        std::wstring w_katakana = converter.from_bytes(katakana);
        std::wstring w_result;
        for (std::size_t i = 0; i < w_katakana.size(); ++i) {
            std::string kana1 = converter.to_bytes(std::wstring(1, w_katakana[i]));
            if (i + 1 < w_katakana.size()) {
                std::string kana2 = converter.to_bytes(std::wstring(1, w_katakana[i + 1]));
                std::string kana12 = kana1 + kana2;
                if (kanaToRomaji.find(kana12) != kanaToRomaji.end()) {
                    w_result += converter.from_bytes(kanaToRomaji[kana12]);
                    ++i; // 次の文字をスキップ
                    continue;
                }
            }
            if (kanaToRomaji.find(kana1) != kanaToRomaji.end()) {
                w_result += converter.from_bytes(kanaToRomaji[kana1]);
            } else if (kana1 == "ー") { // 全角のハイフン
                w_result += '-';
            } else {
                w_result += w_katakana[i];
            }
        }
        return converter.to_bytes(w_result);
    }

    std::string romajiToKatakana(const std::string& romaji) {
        // if (romajiToKana.empty()) {
        //     for (const auto& pair : kanaToRomaji) {
        //         romajiToKana[pair.second] = pair.first;
        //     }
        // }
        std::wstring w_romaji = utf8_to_wstr(romaji);
        std::string result;
        size_t i = 0;
        while (i < w_romaji.length()) {
            if (w_romaji[i] == L'-') {
                result += "ー";
                i++;
            } else {
                std::string key = wstr_to_utf8(w_romaji.substr(i, 4));
                    // auto it = romajiToKana.find(key);
                if (romajiToKana.find(key) != romajiToKana.end()) {
                        result += romajiToKana[key];
                        i += 4;
                }else{
                    std::string key = wstr_to_utf8(w_romaji.substr(i, 3));
                    // auto it = romajiToKana.find(key);
                    if (romajiToKana.find(key) != romajiToKana.end()) {
                        result += romajiToKana[key];
                        i += 3;
                    } else {
                        key = wstr_to_utf8(w_romaji.substr(i, 2));
                        if (romajiToKana.find(key) != romajiToKana.end()) {
                            result += romajiToKana[key];
                            i += 2;
                        }else if(wstr_to_utf8(w_romaji.substr(i, 1)) == wstr_to_utf8(w_romaji.substr(i+1, 1)) && wstr_to_utf8(w_romaji.substr(i, 1)) != "m" && wstr_to_utf8(w_romaji.substr(i, 1)) != "w" && wstr_to_utf8(w_romaji.substr(i, 1)) != "a"&& wstr_to_utf8(w_romaji.substr(i, 1)) != "i"&& wstr_to_utf8(w_romaji.substr(i, 1)) != "u"&& wstr_to_utf8(w_romaji.substr(i, 1)) != "e"&& wstr_to_utf8(w_romaji.substr(i, 1)) != "o"){
                            result += romajiToKana["ltu"];
                            i ++;
                        } else {
                            key = wstr_to_utf8(w_romaji.substr(i, 1));
                            if (romajiToKana.find(key) != romajiToKana.end()) {
                                result += romajiToKana[key];
                                i++;
                            } else {
                                result += key;
                                i++;
                            }
                        }
                    }
                }
            }
        }
        return result;
    }

    std::string to_roma(const std::string& katakana) {
        return katakanaToRomaji(katakana);
    }

    std::string to_katakana(const std::string& katakana) {
        return romajiToKatakana(katakana);
    }
}