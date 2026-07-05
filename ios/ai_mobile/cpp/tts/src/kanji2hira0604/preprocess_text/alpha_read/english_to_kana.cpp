#include "./english_to_kana.hpp"

using namespace std;

EnglishToKana::EnglishToKana(const string& path_to_cmu, bool log) {

        vowels = {
            {"AA", ""},
            {"AH", ""},
            {"AE", "a"},
            {"AO", "o"},
            {"AW", "a"},
            {"AY", "a"},
            {"EH", "e"},
            {"ER", "a"},
            {"EY", "e"},
            {"IH", "i"},
            {"IY", "i"},
            {"OW", "o"},
            {"OY", "o"},
            {"UH", "u"},
            {"UW", "u"}
        };
        kana_dic = {
            {"B", {{"a", "バ"}, {"i", "ビ"}, {"u", "ブ"}, {"e", "ベ"}, {"o", "ボ"}, {"", "ブ"}, {"@i", "ビ"}}},
            {"CH", {{"a", "チャ"}, {"i", "チ"}, {"u", "チュ"}, {"e", "チェ"}, {"o", "チョ"}, {"", "チ"}, {"@i", "チ"}}},
            {"D", {{"a", "ダ"}, {"i", "ディ"}, {"u", "ドゥ"}, {"e", "デ"}, {"o", "ド"}, {"", "ド"}, {"@i", "デ"}}},
            {"DH", {{"a", "ザ"}, {"i", "ジ"}, {"u", "ズ"}, {"e", "ゼ"}, {"o", "ゾ"}, {"", "ズ"}, {"@i", "ジ"}}},
            {"F", {{"a", "ファ"}, {"i", "フィ"}, {"u", "フ"}, {"e", "フェ"}, {"o", "フォ"}, {"", "フ"}, {"@i", "ツィ"}}},
            {"G", {{"a", "ガ"}, {"i", "ギ"}, {"u", "グ"}, {"e", "ゲ"}, {"o", "ゴ"}, {"", "グ"}, {"@i", "フ"}}},
            {"HH", {{"a", "ハ"}, {"i", "ヒ"}, {"u", "フ"}, {"e", "ヘ"}, {"o", "ホ"}, {"", "フ"}, {"@i", "ヒ"}}},
            {"JH", {{"a", "ジャ"}, {"i", "ジ"}, {"u", "ジュ"}, {"e", "ジェ"}, {"o", "ジョ"}, {"", "ジ"}, {"@i", "ジ"}}},
            {"K", {{"a", "カ"}, {"i", "キ"}, {"u", "ク"}, {"e", "ケ"}, {"o", "コ"}, {"", "ク"}, {"@i", "キ"}}},
            {"L", {{"a", "ラ"}, {"i", "リ"}, {"u", "ル"}, {"e", "レ"}, {"o", "ロ"}, {"", "ル"}, {"@i", "リ"}}},
            {"M", {{"a", "マ"}, {"i", "ミ"}, {"u", "ム"}, {"e", "メ"}, {"o", "モ"}, {"", "ム"}, {"@i", "ミ"}}},
            {"N", {{"a", "ナ"}, {"i", "ニ"}, {"u", "ヌ"}, {"e", "ネ"}, {"o", "ノ"}, {"", "ン"}, {"@i", "二"}}},
            {"NG", {{"a", "ンガ"}, {"i", "ンギ"}, {"u", "ング"}, {"e", "ンゲ"}, {"o", "ンゴ"}, {"", "ング"},{"@", "ン"}, {"@i", "ン"}}},
            {"P", {{"a", "パ"}, {"i", "ピ"}, {"u", "プ"}, {"e", "ペ"}, {"o", "ポ"}, {"", "プ"}, {"@i", "ピ"}}},
            {"R", {{"a", "ラ"}, {"i", "リ"}, {"u", "ル"}, {"e", "レ"}, {"o", "ロ"}, {"", "ー"}, {"@i", "リ"}}},
            {"S", {{"a", "サ"}, {"i", "シ"}, {"u", "ス"}, {"e", "セ"}, {"o", "ソ"}, {"", "ス"}, {"@i", "シ"}}},
            {"SH", {{"a", "シャ"}, {"i", "シ"}, {"u", "シュ"}, {"e", "シェ"}, {"o", "ショ"}, {"", "シュ"}, {"@i", "シ"}}},
            {"T", {{"a", "タ"}, {"i", "ティ"}, {"u", "チュ"}, {"e", "テ"}, {"o", "ト"}, {"", "ト"}, {"@i", "テ"}}},
            {"TH", {{"a", "サ"}, {"i", "シ"}, {"u", "シュ"}, {"e", "セ"}, {"o", "ソ"}, {"", "ス"}, {"@i", "シ"}}},
            {"V", {{"a", "バ"}, {"i", "ビ"}, {"u", "ブ"}, {"e", "ベ"}, {"o", "ボ"}, {"", "ブ"}, {"@i", "ビ"}}},
            {"W", {{"a", "ワ"}, {"i", "ウィ"}, {"u", "ウ"}, {"e", "ウェ"}, {"o", "ウォ"}, {"", "ウ"}, {"@i", "ウ"}}},
            {"Y", {{"a", "ア"}, {"i", ""}, {"u", "ュ"}, {"e", "エ"}, {"o", "ョ"}, {"", "イ"}, {"@i", ""}}},
            {"BOS_Y", {{"a", "ヤ"}, {"i", "イ"}, {"u", "ユ"}, {"e", "イエ"}, {"o", "ヨ"}, {"", "イ"}, {"@i", "イ"}}},
            {"Z", {{"a", "ザ"}, {"i", "ジ"}, {"u", "ズ"}, {"e", "ゼ"}, {"o", "ゾ"}, {"", "ズ"}, {"@i", "ジ"}}},
            {"ZH", {{"a", "ジャ"}, {"i", "ジ"}, {"u", "ジュ"}, {"e", "ジェ"}, {"o", "ジョ"}, {"", "ジュ"}, {"@i", "ジ"}}},
            {"T_S", {{"a", "ツァ"}, {"i", "ツィ"}, {"u", "ツ"}, {"e", "ツェ"}, {"o", "ツォ"}, {"", "ツ"}, {"@i", "ツ"}}}
        };

        baseKata_dict = {
             {"A", "エー"},
            {"B", "ビー"},
            {"C", "シー"},
            {"D", "ディー"},
            {"E", "イー"},
            {"F", "エフ"},
            {"G", "ジー"},
            {"H", "エイチ"},
            {"I", "アイ"},
            {"J", "ジェー"},
            {"K", "ケー"},
            {"L", "エル"},
            {"M", "エム"},
            {"N", "エヌ"},
            {"O", "オー"},
            {"P", "ピー"},
            {"Q", "キュー"},
            {"R", "アール"},
            {"S", "エス"},
            {"T", "ティー"},
            {"U", "ユー"},
            {"V", "ブイ"},
            {"W", "ダブリュー"},
            {"X", "エックス"},
            {"Y", "ワイ"},
            {"Z", "ゼット"}
        };

        // 変換用辞書
        // eng_kana_dic_ = unordered_map<string, vector<string>>();
        // unordered_map<string, vector<string>> eng_kana_dic_;

        // CMU辞書読み込み
        //string path_to_cmu = "./cmudict-0.7b_baseform";
        //std::string resource_dir = "./resources/dicts/alpha_read";
        //std::string path_to_cmu = (fs::path(resource_dir) / "cmudict-0.7b_baseform").string();
        // std::string path_to_cmu = "./resources/dicts/alpha_read/cmudict-0.7b_baseform";
        ifstream f(path_to_cmu);
        string line;
        string log_text;
        while (getline(f, line)) {
            if (line == "") {
                continue;
            }
            size_t pos = line.find("\t");
            string word = line.substr(0, pos);
            string p = line.substr(pos + 1);

            if (!(0x41 <= static_cast<int>(word[0]) <= 0x5a)) {
                // アルファベット以外（記号とか）から始まる単語は無視
                continue;
            }
            if (word.find("(") != string::npos) {
                // "("を含む単語も無視　発音のバリエーションだから
                continue;
            }
            transform(word.begin(), word.end(), word.begin(), ::tolower);  // 小文字にしておく

            vector<string> sound_list;
            string yomi = "";

            // EOS と BOS　をつけておく
            sound_list.push_back("BOS");
            string delim = " ";
            size_t start = 0;
            size_t end = p.find(delim);
            // cout << p << endl;
            while (end != string::npos) {
                string sound = p.substr(start, end - start);
                sound_list.push_back(sound);
                start = end + delim.length();
                end = p.find(delim, start);
            }
            string sound = p.substr(start, start + delim.length());
            sound_list.push_back(sound);
            sound_list.push_back("EOS");
            // cout << sound_list[sound_list.size() - 2] << endl;
            eng_kana_dic_[word] = sound_list;
            

            for(int i=1; i<sound_list.size()-1; i++){
                string s = sound_list[i];
                string s_prev = sound_list[i-1];
                string s_next = sound_list[i+1];

                if(s_prev == "BOS" && s == "Y"){
                    // 頭がYの場合特殊
                    s = sound_list[i] = "BOS_Y";
                }
                if (this->kana_dic.count(s) && this->vowels.count(s_next) == 0) {
                    // Consonant (→consonant）
                    if (s_next == "Y") {
                        // If the next character is Y, change it to the I column
                        // If there are only two characters, delete the second character, e.g. フィ→フ
                        yomi += this->kana_dic[s]["@i"];
                    } else if (s == "D" && s_next == "Z") {
                        // Skip D sound
                        continue;
                    } else if (s == "T" && s_next == "S") {
                        // Connect to "T_S"
                        sound_list[i + 1] = "T_S";
                        continue;
                    } else if (s == "NG" && (s_next == "K" || s_next == "G")) {
                        // If the next character is "G" or "K" after "NG", delete the second character, e.g. ング→ン
                        yomi += this->kana_dic[s]["@"];
                    } else if ((s_prev == "EH" || s_prev == "EY" || s_prev == "IH" || s_prev == "IY") && s == "R") {
                        yomi += "アー";
                    } else {
                        yomi += this->kana_dic[s][""];
                    }
                } else if (this->vowels.count(s)) {
                    // vowel
                    // assign aiueo
                    string v;
                    if (s == "AA" || s == "AH") {
                        // ambiguous vowel
                        v = this->find_vowel(word, i - 1, sound_list.size() - 2);
                    } else {
                        v = this->vowels[s];
                    }

                    if (this->kana_dic.count(s_prev)) {
                        // (consonant ->) vowel
                        yomi += this->kana_dic[s_prev][v];
                    } else {
                        // (vowel ->) vowel
                        // changes when vowels are consecutive
                        if ((s_prev == "AY" || s_prev == "EY" || s_prev == "OY") && (s != "AA" && s != "AH")) { // exclude ambiguous vowels
                            yomi += (v == "a" ? "ヤ" : v == "i" ? "イ" : v == "u" ? "ユ" : v == "e" ? "エ" : "ヨ");
                        } else if (s_prev == "AW" || s_prev == "UW") {
                            yomi += (v == "a" ? "ワ" : v == "i" ? "ウィ" : v == "u" ? "ウ" : v == "e" ? "ウェ" : "ウォ");
                        } else if (s_prev == "ER") {
                            yomi += (v == "a" ? "ラ" : v == "i" ? "リ" : v == "u" ? "ル" : v == "e" ? "レ" : "ロ");
                        } else {
                            // no change
                            yomi += (v == "a" ? "ア" : v == "i" ? "イ" : v == "u" ? "ウ" : v == "e" ? "エ" : "オ");
                        }
                    }
                    // Yを母音化
                    if (s == "AY" || s == "EY" || s == "OY") {  // これは常に入れてOK?
                        yomi += "イ";
                    }
                    // 後続が母音かどうかで変化するもの
                    if (this->vowels.find(s_next) == this->vowels.end()) {
                        // 母音(→子音)
                        if (s == "ER" || s == "IY" || s == "OW" || s == "UW") {
                            yomi += "ー";
                        } else if (s == "AW") {
                            yomi += "ウ";
                        }
                    }

                } 

            }
            if (log) {
                log_text = log_text + word + " " + yomi + " " + p + "\n";
            }
            // 登録
            
            eng_kana_dic_[word].insert(eng_kana_dic_[word].begin(), yomi);
            // vector<string> a = eng_kana_dic_[word];
            // cout << a[0] << endl;
        }
        f.close();
        if (log) {
            ofstream f_out("log.txt");
            f_out << log_text;
        }
}

char EnglishToKana::find_vowel(string text, int pos, int length) {
        double p = (pos + 0.5) / length;
        int lengthoftext = text.length();
        vector<double> distance_list;
        vector<char> vowel_list;
        for (int i = 0; i < lengthoftext; ++i) {
            char s = text[i];
            if (s == 'a' || s == 'i' || s == 'u' || s == 'e' || s == 'o') {
                vowel_list.push_back(s);
                distance_list.push_back(abs(p - (i + 0.5) / lengthoftext));
            }
        }
        if (distance_list.empty()) {
            // 母音が無い
            return 'a';
        }
        auto min_distance_it = min_element(distance_list.begin(), distance_list.end());
        auto min_distance_index = distance(distance_list.begin(), min_distance_it);
        char v = vowel_list[min_distance_index];
        // uはaに置き換える
        if (v == 'u') {
            v = 'a';
        }
        return v;
}

string EnglishToKana::convert(string english) {
        transform(english.begin(), english.end(), english.begin(), ::tolower);
        if (eng_kana_dic_.count(english)) {
                vector<string> kana_list = eng_kana_dic_[english];
                if (!kana_list.empty()) {
                return kana_list[0];
                }
        } else {
                // string result_str = "{";
                // for (const auto& [key, value] : eng_kana_dic_) {
                // result_str += "\"" + key + "\":[";
                // for (const auto& item : value) {
                //         result_str += "\"" + item + "\",";
                // }
                // result_str.pop_back(); // remove last ','
                // result_str += "],";
                // }
                // result_str.pop_back(); // remove last ','
                // result_str += "}";

                return "ERROR 辞書にありません";
                // return "ERROR 辞書にありません 辞書："+result_str;
        }
    return "";
}

string EnglishToKana::convert_naive(string english) {
        string result;
        for (char c : english) {
                result += baseKata_dict[string(1, c)];
        }
        return result;
}

