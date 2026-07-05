#ifndef SYNTHESIZER_H
#define SYNTHESIZER_H
#include <variant>
#include <memory>
#include <string>
#include <vector>
#include <random>
#include <optional>
#include <cmath>
#include "process_text/process_text.h"
#include "pitch/pitch_trans/infer_pitch_transformer.h"
#include "pitch/pitch_energy_dur_trans2/infer_pitch_energy_dur_transformer.h"
#include "pitch/KeiPEDTransformer/infer_kei_ped_transformer.h"
#include "tts/MBiSTFT/infer_mb_istft.h" // MBiSTFTVITS22050Ja を追加
#include "utils/prob_utils.h"

using json = nlohmann::json;

class Synthesizer {
public:
    /**
     * @brief コンストラクタ
     * @param hp ハイパーパラメータ
     * @param device 使用するデバイス ("cpu" または "cuda")
     * @param dicts 辞書情報
     */
    Synthesizer(const json& hp, const std::string& device = "cpu", std::shared_ptr<Dicts> dicts = nullptr);

    /**
     * @brief モデルを再初期化
     * @param hp ハイパーパラメータ
     */
    void reinit(const json& hp);

    /**
     * @brief モデルのロード
     * @param device 使用するデバイス ("cpu" または "cuda")
     */
    void load_model(const std::string& device = "");

    /**
     * @brief 音声合成
     * @param text 入力テキスト (ワイド文字列)
     * @param tempo テンポ (デフォルト: 1.0)
     * @return 音声データ (floatのベクター)
     */
    std::vector<float> synthesize(std::wstring& text, std::optional<float> tempo = std::nullopt);
    CustomTensor<float> masu_pitch_fix(const CustomTensor<float>& pitch, const std::wstring& roma);

    // 新規追加: 読み推定のみを行うメソッド
    std::wstring getReading(const std::wstring& text) {
        std::wstring processed_text = text;
        auto [japa_array, hira_array, hinshi_array, pitch_array, acc_array,
              emo_array, segment, japa_list, hira_list, hinshi_list, roma_list] = 
              processText_->prepare_input(processed_text, L"", true);

        // 結果をローマ字に変換
        std::vector<std::wstring> roma_readings;
        for (const auto& hira : hira_list) {
            std::wstring roma = processText_->conv.hira2roma(hira);
            if (!roma.empty()) {
                roma_readings.push_back(roma);
            }
        }

        return join(roma_readings, L"*");
    }
    // hira2roma を抜いて、読み仮名のみを返す
    std::wstring getReading2(const std::wstring& text) {
        std::wstring processed_text = text;
        auto [japa_array, hira_array, hinshi_array, pitch_array, acc_array,
              emo_array, segment, japa_list, hira_list, hinshi_list, roma_list] = 
              processText_->prepare_input(processed_text, L"", true);

        return join(hira_list, L"*");
    }
    
    std::vector<std::tuple<std::wstring, size_t, size_t>> get_name_yomi_judge_inputs(const std::wstring& text) {

        /**
         * @brief 指定されたテキストの中から、ユーザー辞書(user_D)にある単語の読み仮名候補を探し、
         *        ローマ字変換された出力を作成する。
         * @return 読み仮名候補のローマ字変換結果のリスト（ローマ字列, 開始位置, 長さ）
         */
        std::wstring processed_text = text;
        auto [japa_array, hira_array, hinshi_array, pitch_array, acc_array,
            emo_array, segment, japa_list, hira_list, hinshi_list, roma_list] = processText_->prepare_input(processed_text, L"", true);
        
        std::vector<std::tuple<std::wstring, size_t, size_t>> outputs;
        size_t trg_idx = std::wstring::npos;
        std::vector<std::wstring> trg_kouhos;
        
        for (size_t i = 0; i < japa_list.size(); ++i) {
            const std::wstring& ja = japa_list[i];
            const std::wstring& hi = hira_list[i];
            //const std::wstring& hin = hinshi_list[i];
            
            std::wstring ro = processText_->conv.hira2roma(hi);
            
            auto it = dicts->name_D.find(ja);
            if (it != dicts->name_D.end()) {
                std::cout << "Match found: " << std::string(ja.begin(), ja.end()) << std::endl;
                for (const auto& [kouho, _, __, ___] : it->second) {
                    trg_kouhos.push_back(kouho);
                }
                trg_idx = i;
                break;
            }
        }
        
        if (!trg_kouhos.empty()) {
            for (const auto& kouho : trg_kouhos) {
                size_t current_pos = 0;
                std::vector<std::wstring> roma_list;
                size_t sta_pos = 0, length = 0;

                for (size_t j = 0; j < japa_list.size(); ++j) {
                    std::wstring this_hira;
                    std::wstring this_roma;
                    
                    if (j == trg_idx) {
                        this_hira = kouho;
                        sta_pos = current_pos;
                        this_roma = processText_->conv.hira2roma(this_hira);
                        length = this_roma.length();
                    } else {
                        this_hira = hira_list[j];
                        this_roma = processText_->conv.hira2roma(this_hira);
                    }
                    
                    current_pos += this_roma.length() + 1;
                    roma_list.push_back(this_roma);
                }
                
                std::wstring roma_out;
                for (size_t k = 0; k < roma_list.size(); ++k) {
                    if (k > 0) roma_out += L"*";
                    roma_out += roma_list[k];
                }
                outputs.emplace_back(roma_out, sta_pos, length);
            }
        }
        
        return outputs;
    }

    /**
     * @brief 確率的な意思決定
     * @param probability 確率値 (0.0〜1.0)
     * @return 真偽値
     */
    bool decision(double probability) {
        return dis(gen) < probability;
    }

    /**
     * @brief 音高・速度のパラメータを設定
     * @param tone 音高の設定 (デフォルト: 1)
     * @param speed 再生速度 (デフォルト: 1.0)
     */
    void set_tamura_prob(int tone = 1, double speed = 1.0);

    // public 変数に辞書を移動
    std::shared_ptr<Dicts> dicts;
    std::shared_ptr<ProcessText> processText_;

private:
    json hp;
    std::string keitaiso_mode;
    std::string pitch_mode;
    std::string tts_mode;
    std::string vocoder_mode;
    std::string device;

    std::vector<Prob> tamura_probs;
    std::vector<float> pitch_prob;
    std::vector<float> energy_prob;
    std::vector<float> dur_prob;
    
    std::mt19937 gen;
    std::uniform_real_distribution<> dis;

    // 各コンポーネント
    // std::shared_ptr<Dicts> dicts;
    std::variant<
        std::shared_ptr<InferPitchTransformer>,
        std::shared_ptr<InferPitchEnergyDurTransformer>,
        std::shared_ptr<InferKeiPEDTransformer>
    > pitchTrans_;

    // MBiSTFTVITS22050Ja を使用
    std::shared_ptr<InferMBiSTFT> tts_;

    // Additional methods and members as needed
};

#endif // SYNTHESIZER_H