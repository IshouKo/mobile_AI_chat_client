#ifndef INFER_YOMIBERT_HPP
#define INFER_YOMIBERT_HPP
#pragma once

#include "YomiBERTSessionHandler.h"
#include <vector>
#include <string>
#include <fstream>
#include <cstdint>
#include <utility>
#include <locale>
#include <codecvt>
#include <unordered_set>
#include <regex>

#include <dict_class.h>
#include <print.h>
#include <vector_utils.h>
#include <text_utils.h>

class InferYomiBERT {
public:
    InferYomiBERT(std::shared_ptr<Dicts> dicts_, json hp_, const std::string& device = "cpu");

    //torch jit modelの読み込み
    void load_model(const std::string& ckpt_path, const std::string& ckpt_path_kouho, const std::string& device = "cpu");

    //0-1 1-0のマスク配列を作る or 辞書から取得する関数
    std::pair<std::vector<float>, std::vector<float>> get_embed_mask(const std::wstring& kouho);

    //入力テンソルを作る関数
    std::tuple<CustomTensor<int64_t>,CustomTensor<int64_t>,
            CustomTensor<float>,CustomTensor<float>,
            CustomTensor<int64_t>,CustomTensor<int64_t>> make_input_tensor(const std::vector<std::wstring>& japa_list, 
                                                    const std::vector<std::wstring>& hira_list, 
                                                    const std::vector<std::wstring>& hinshi_list);

    //YomiBERTの出力と掛け合わせる候補テンソルを作る関数
    std::tuple<CustomTensor<int64_t>,CustomTensor<int64_t>,
            CustomTensor<float>,CustomTensor<float>> make_kouho_tensor(const std::vector<std::wstring>& kouhos, const std::wstring& ja);

    //推論するメイン関数
    std::pair<std::vector<std::wstring>,std::vector<std::wstring>> inference(const std::vector<std::wstring>& japa_list, 
                            const std::vector<std::wstring>& hira_list, 
                            const std::vector<std::wstring>& hinshi_list);

    //複数読み候補が含まれるか判定
    bool check(std::vector<std::wstring> japa_list);


private:
    std::string device{"cpu"};
    std::unique_ptr<Ort::YomiBERTSessionHandler> model;
    std::unique_ptr<Ort::YomiBERTKouhoSessionHandler> model_kouho;

    std::unordered_map<std::string, std::pair<std::vector<float>, std::vector<float>>> embed_mask_D;
    
    std::shared_ptr<Dicts> dicts;

    json hp;
    // json japa_d;
    // json hira_d;
    // json hinshi_d;
    // json kouho_d;
    // json total_d;
    // json user_d;
    int64_t src_vocab_size;
    int64_t trg_vocab_size;
    int64_t hinshi_vocab_size;
    int64_t pad_idx;
    int64_t kouho_pad_idx;
};

#endif  // INFER_YOMIBERT_HPP
