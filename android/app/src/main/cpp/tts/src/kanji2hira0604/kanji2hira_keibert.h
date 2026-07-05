#include "./yomi_bert/infer_yomibert.h"
#include "./kei_bert/infer_keibert.h"
#include <dict_class.h>
#include <text_utils.h>

#include "./preprocess_text/suuji/suusi_logic.h"
#include "./preprocess_text/suuji/special_kigou_logic.h"
#include "./preprocess_text/alpha_read/alpha2yomi.h"
#include "kanji2hira_base.h"


class Kanji2hiraerKeibert: public Kanji2hiraerBase {
private:
    std::shared_ptr<Dicts> dicts;
    json hp;
    AlphaToYomi alphaToYomi;
    InferKeiBERT inferKeiBERT;
    InferYomiBERT inferYomiBERT;
    SuusiYomi suusiYomi;
    SpecialSuujiKigou spSuujiKigou;


public:
    Kanji2hiraerKeibert(const std::shared_ptr<Dicts> dicts_, const json hp_)
    :dicts(dicts_)
    ,hp(hp_)
    ,alphaToYomi(hp_["dict"]["alkana_dict_path"], hp_["dict"]["e2k_dict_path"])
    ,inferKeiBERT(dicts_, hp_["kei_bert"], &alphaToYomi)
    ,inferYomiBERT(dicts_, hp_["yomi_bert"])
    ,suusiYomi(dicts_->suusi_D)
    ,spSuujiKigou(dicts)
    {
    //print("Kanji2hiraer constructor called");
    }

    void load_model(const std::string& keibert_checkpoint_path = "", const std::string& yomibert_checkpoint_path = "", const std::string& device = "cpu") override {
        //print("Kanji2hiraer load_model called");
        //print("keibert_checkpoint_path",keibert_checkpoint_path);
        //print("yomibert_checkpoint_path",yomibert_checkpoint_path);
        inferKeiBERT.load_model(keibert_checkpoint_path);
        // onnxは現状yomiBERTモデルが２つある
        std::string kouho_checkpoint_path = replaceSubstring(yomibert_checkpoint_path, ".onnx", "_kouho.onnx");
        inferYomiBERT.load_model(yomibert_checkpoint_path, kouho_checkpoint_path);
    }

    std::tuple<std::vector<std::wstring>, std::vector<std::wstring>, std::vector<std::wstring>> yomu(std::wstring& text, bool yomi_bert = true, bool return_hinshi = false) override {
        //print("Kanji2hiraer yomu called");

        //全角＝＞半角
        //print("pre hankaku",wstr_to_utf8(text));
        text = hankakuFilter(text);
        //print("post hankaku",wstr_to_utf8(text));

        //形態素解析
        auto start_keibert = std::chrono::system_clock::now();
        auto outputs_kaiseki = inferKeiBERT.kaiseki(text);
        auto end_keibert = std::chrono::system_clock::now();
        double elapsed_keibert = std::chrono::duration_cast<std::chrono::milliseconds>(end_keibert-start_keibert).count(); //処理に要した時間をミリ秒に変換
        print("elapsed keibert: ",elapsed_keibert);
        std::vector<std::wstring> japa_list, hira_list, hinshi_list;
        std::tie(japa_list, hira_list, hinshi_list) = outputs_kaiseki;

        //特殊数字対応
        std::tie(japa_list, hira_list, hinshi_list) = spSuujiKigou.process(japa_list, hira_list, hinshi_list);

        //数詞読み対応
        std::tie(japa_list, hira_list, hinshi_list) = suusiYomi.process(japa_list, hira_list, hinshi_list);

        //読みBERT推論
        auto start_yomibert = std::chrono::system_clock::now();
        auto outputs_yomi = inferYomiBERT.inference(japa_list,hira_list,hinshi_list);
        auto end_yomibert = std::chrono::system_clock::now();
        double elapsed_yomibert = std::chrono::duration_cast<std::chrono::milliseconds>(end_yomibert-start_yomibert).count(); //処理に要した時間をミリ秒に変換
        print("elapsed yomibert: ",elapsed_yomibert);
        std::tie(japa_list, hira_list) = outputs_yomi;

        //数詞読み対応2
        std::tie(japa_list, hira_list, hinshi_list) = suusiYomi.process(japa_list, hira_list, hinshi_list);

        std::wstring hira = join(hira_list,L"*");
        //print("hira : ",wstr_to_utf8(hira));

        return std::make_tuple(japa_list,hira_list,hinshi_list);
    }
};
