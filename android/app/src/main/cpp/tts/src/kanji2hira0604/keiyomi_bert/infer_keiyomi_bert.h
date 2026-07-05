#ifndef INFER_KEIYOMIBERT_HPP
#define INFER_KEIYOMIBERT_HPP
#pragma once

#include "KeiYomiBERTSessionHandler.h"
#include <vector>
#include <string>
#include <fstream>
#include <cstdint>
#include <utility>
#include <locale>
#include <codecvt>
#include <unordered_set>
#include <regex>
#include <random>
#include <algorithm>

#include <dict_class.h>
#include <print.h>
#include <vector_utils.h>
#include <text_utils.h>
#include <jaconv.hpp>
#include "../preprocess_text/alpha_read/alpha2yomi.h"

class InferKeiYomiBERT {
public:
    InferKeiYomiBERT(std::shared_ptr<Dicts> dicts_, json hp_, AlphaToYomi* alphaToYomi, const std::string& device = "cpu");

    void load_model(const std::string& ckpt_path, const std::string& device = "cpu");

    std::tuple<CustomTensor<int64_t>,
               CustomTensor<int64_t>,
               CustomTensor<int64_t>,
               CustomTensor<int64_t>,
               CustomTensor<float>,
               CustomTensor<float>,
               CustomTensor<float>,
               CustomTensor<float>,
               CustomTensor<int64_t>,
               CustomTensor<int64_t>,
               CustomTensor<int64_t>> make_inputs(const std::wstring& text);

    //0-1 1-0のマスク配列を作る or 辞書から取得する関数
    std::pair<std::vector<float>, std::vector<float>> get_embed_mask(const std::wstring& kouho);
    std::tuple<std::vector<std::wstring>, std::vector<std::wstring>, std::vector<std::wstring>> inference(const std::wstring& text);
    std::wstring get_hinshi_by_inference(const std::wstring& ja);

    std::tuple<std::vector<std::wstring>, std::vector<std::wstring>, std::vector<std::wstring>> kaiseki(const std::wstring& text);

    std::wstring try_get_yomi(const std::wstring& ja);
    std::pair<std::wstring, std::wstring>* get_kouho(std::vector<std::pair<std::wstring, std::wstring>>& kouho_list, const std::wstring& ja);
    std::vector<std::vector<std::wstring>> get_ana_replace_keitaiso(
        const std::vector<std::vector<int64_t>>& label_argsorted,
        const std::vector<int64_t>& hinshi_pred_ids,
        const std::vector<std::vector<std::pair<std::wstring, std::wstring>>>& kouho_list_padded,
        int sta,
        int size);

    std::tuple<std::vector<std::wstring>, std::vector<std::wstring>, std::vector<std::wstring>> renketsu_with_hira(
        const std::vector<std::wstring>& japa_list, 
        const std::vector<std::wstring>& hira_list, 
        const std::vector<std::wstring>& hinshi_list,
        int search_size = 3);

    std::tuple<std::vector<std::wstring>, std::vector<std::wstring>, std::vector<std::wstring>> hira_split_with_hira(
        const std::vector<std::wstring>& japa_list, 
        const std::vector<std::wstring>& hira_list, 
        const std::vector<std::wstring>& hinshi_list);

    std::tuple<std::vector<std::wstring>, std::vector<std::wstring>, std::vector<std::wstring>> force_replace_with_user_dict(
        const std::vector<std::wstring>& japa_list,
        const std::vector<std::wstring>& hira_list, 
        const std::vector<std::wstring>& hinshi_list);

    std::vector<std::wstring> search_hira(const std::vector<std::wstring>& japa_list, const total_D_type& total_D, const total_D_type* user_D = nullptr, bool prior_user_dict = true);
    // std::vector<int64_t> inference(std::wstring text);
    // std::tuple<std::vector<std::wstring>, std::vector<std::wstring>, std::vector<std::wstring>> kaiseki(std::wstring text);

    // std::pair<std::vector<std::wstring>, std::vector<std::wstring>> post_process(const std::wstring& text, const std::vector<int64_t>& output);
    
    // std::wstring get_hinshi_by_inference(const std::wstring& ja);
    std::vector<std::wstring> split_by_pos(const std::wstring& ja, const std::vector<int>& pos_list);
    std::vector<std::wstring> info_split(const std::wstring& ja);

    // std::pair<std::vector<std::wstring>, std::vector<std::wstring>> hira_split(const std::vector<std::wstring>& japa_list, const std::vector<std::wstring>& hinshi_list);
    // std::pair<std::vector<std::wstring>, std::vector<std::wstring>> renketsu(const std::vector<std::wstring>& japa_list, const std::vector<std::wstring>& hinshi_list);

    // std::vector<std::wstring> search_hira(const std::vector<std::wstring>& japa_list, const total_D_type& total_D, const total_D_type* user_D = nullptr, bool prior_user_dict = true);
private:
    std::string device;
    std::unique_ptr<Ort::KeiYomiBERTSessionHandler> model;

    std::shared_ptr<Dicts> dicts;
    std::vector<std::wstring> hinshi_D_list;

    json hp;
    // std::unique_ptr<json> japa_d;
    // std::unique_ptr<json> hira_d;
    // std::unique_ptr<json> hinshi_d;
    // std::unique_ptr<json> kouho_d;
    // std::unique_ptr<json> total_d;
    // std::unique_ptr<json> user_d;
    // std::unique_ptr<json> weight_d;
    int64_t src_vocab_size, hinshi_vocab_size, kouho_japa_vocab_size, kouho_hira_vocab_size;
    int64_t pad_idx, sos_index, eos_index, no_kouho_idx;
    int64_t limit_kouho_japa_len, limit_kouho_hira_len;
    int64_t no_ans_japa_idx, no_ans_hira_idx;
    int64_t unknown_japa_idx, unknown_hira_idx;
    int64_t no_kouho_japa_idx, no_kouho_hira_idx;
    int64_t kouho_dim, kouho_max_num;
    int64_t info_dim, info_max_num;
    int64_t info_kei_max_len;

    std::unordered_map<std::string, std::pair<std::vector<float>, std::vector<float>>> embed_mask_D;

    std::wregex kan_p{L"[\u2E80-\u2FDF\u3005-\u3007\u3400-\u4DBF\u4E00-\u9FFF\uF900-\uFAFF\U00020000-\U0002EBEF]+"};
    std::wregex kata_p{L"[\u30A1-\u30FF・ー]+"};
    std::wregex hira_p{L"[\u3041-\u309F]+"};
    std::wregex alpha_p{L"[a-zA-Z]+"};
    std::wregex yomi_p{L"[\u30A1-\u30FF・ー\u3041-\u309F]+"};
    std::wregex num_p{L"[〇一二三四五六七八九十百千万億兆0-9０-９]+"};
    std::wregex num_and_mark_p{L"[0-9０-９,.]+"};

    AlphaToYomi* alphaToYomi;
    std::vector<std::vector<std::pair<std::wstring, std::wstring>>> m_kouho_list_padded;
};

#endif  // INFER_KEIBERT_HPP
