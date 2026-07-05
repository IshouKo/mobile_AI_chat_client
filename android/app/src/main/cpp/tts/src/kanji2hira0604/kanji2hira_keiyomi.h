#include "./keiyomi_bert/infer_keiyomi_bert.h"
#include <dict_class.h>
#include <text_utils.h>
#include "./preprocess_text/suuji/suusi_logic.h"
#include "./preprocess_text/suuji/special_kigou_logic.h"
#include "kanji2hira_base.h"
#include "./preprocess_text/alpha_read/alpha2yomi.h"

class Kanji2hiraerKeiyomi: public Kanji2hiraerBase {
private:
    std::shared_ptr<Dicts> dicts;
    json hp;
    AlphaToYomi alphaToYomi;
    InferKeiYomiBERT inferKeiYomiBERT;
    SuusiYomi suusiYomi;
    SpecialSuujiKigou spSuujiKigou;


public:
    Kanji2hiraerKeiyomi(const std::shared_ptr<Dicts> dicts_, const json hp_)
    :dicts(dicts_)
    ,hp(hp_)
    ,alphaToYomi(hp_["dict"]["alkana_dict_path"], hp_["dict"]["e2k_dict_path"])
    ,inferKeiYomiBERT(dicts_, hp_["keiyomi_bert"], &alphaToYomi)
    ,suusiYomi(dicts_->suusi_D)
    ,spSuujiKigou(dicts)
    {
    //print("Kanji2hiraer constructor called");
    }

    void load_model(const std::string& keibert_checkpoint_path = "", const std::string& yomibert_checkpoint_path = "", const std::string& device = "cpu") override {
        //print("Kanji2hiraerKeiyomi load_model called");
        //print("keiyomi_bert_checkpoint_path", keibert_checkpoint_path);
        // Here, we do not need yomibert_checkpoint_path but must accept it to match the base class signature.
        inferKeiYomiBERT.load_model(keibert_checkpoint_path);
    }

    std::tuple<std::vector<std::wstring>, std::vector<std::wstring>, std::vector<std::wstring>> yomu(std::wstring& text, bool yomi_bert = true, bool return_hinshi = false) override {
        //print("Kanji2hiraer yomu called");

        //全角＝＞半角
        //print("pre hankaku",wstr_to_utf8(text));
        text = hankakuFilter(text);
        //print("post hankaku",wstr_to_utf8(text));

        //形態素解析
        auto start_keibert = std::chrono::system_clock::now();
        auto outputs_kaiseki = inferKeiYomiBERT.kaiseki(text);
        auto end_keibert = std::chrono::system_clock::now();
        double elapsed_keibert = std::chrono::duration_cast<std::chrono::milliseconds>(end_keibert-start_keibert).count(); //処理に要した時間をミリ秒に変換
        print("elapsed keibert: ",elapsed_keibert);
        std::vector<std::wstring> japa_list, hira_list, hinshi_list;
        std::tie(japa_list, hira_list, hinshi_list) = outputs_kaiseki;
        print("outputs_kaiseki");
        for (auto elem : hira_list){
            print(wstr_to_utf8(elem));
        }
        //特殊数字対応
        std::tie(japa_list, hira_list, hinshi_list) = spSuujiKigou.process(japa_list, hira_list, hinshi_list);
        print("spSuujiKigou");
        for (auto elem : hira_list){
            print(wstr_to_utf8(elem));
        }
        //数詞読み対応
        std::tie(japa_list, hira_list, hinshi_list) = suusiYomi.process(japa_list, hira_list, hinshi_list);
        print("suusiYomi");
        for (auto elem : hira_list){
            print(wstr_to_utf8(elem));
        }
        std::wstring hira = join(hira_list,L"*");
        //print("hira : ",wstr_to_utf8(hira));
        std::wstring japa = join(japa_list,L"*");
        //print("japa : ",wstr_to_utf8(japa));

        return std::make_tuple(japa_list,hira_list,hinshi_list);
    }
};