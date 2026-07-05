#ifndef INFER_KEIBERT_HPP
#define INFER_KEIBERT_HPP
#pragma once

#include "KeiBERTSessionHandler.h"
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
#include <jaconv.hpp>
#include "../preprocess_text/alpha_read/alpha2yomi.h"

class InferKeiBERT {
public:
    InferKeiBERT(std::shared_ptr<Dicts> dicts_, json hp_, AlphaToYomi* alphaToYomi, const std::string& device = "cpu");

    void load_model(const std::string& ckpt_path, const std::string& device = "cpu");

    std::vector<CustomTensor<int64_t>> make_inputs(std::wstring text);
    std::vector<int64_t> inference(std::wstring text);
    std::tuple<std::vector<std::wstring>, std::vector<std::wstring>, std::vector<std::wstring>> kaiseki(std::wstring text);

    std::pair<std::vector<std::wstring>, std::vector<std::wstring>> post_process(const std::wstring& text, const std::vector<int64_t>& output);
    
    std::wstring get_hinshi_by_inference(const std::wstring& ja);
    std::vector<std::wstring> split_by_pos(const std::wstring& ja, const std::vector<int>& pos_list);
    std::vector<std::wstring> info_split(const std::wstring& ja);

    std::pair<std::vector<std::wstring>, std::vector<std::wstring>> hira_split(const std::vector<std::wstring>& japa_list, const std::vector<std::wstring>& hinshi_list);
    std::pair<std::vector<std::wstring>, std::vector<std::wstring>> renketsu(const std::vector<std::wstring>& japa_list, const std::vector<std::wstring>& hinshi_list, int search_size = 3);

    std::vector<std::wstring> search_hira(const std::vector<std::wstring>& japa_list, const total_D_type& total_D, const total_D_type* user_D = nullptr, bool prior_user_dict = true);
private:
    std::string device;
    std::unique_ptr<Ort::KeiBERTSessionHandler> model;

    std::shared_ptr<Dicts> dicts;

    json hp;
    // std::unique_ptr<json> japa_d;
    // std::unique_ptr<json> hira_d;
    // std::unique_ptr<json> hinshi_d;
    // std::unique_ptr<json> kouho_d;
    // std::unique_ptr<json> total_d;
    // std::unique_ptr<json> user_d;
    // std::unique_ptr<json> weight_d;
    int64_t src_vocab_size;
    int64_t trg_vocab_size;
    int64_t pad_idx;
    int64_t info_max_num;

    std::wregex kan_p{L"[\u2E80-\u2FDF\u3005-\u3007\u3400-\u4DBF\u4E00-\u9FFF\uF900-\uFAFF\U00020000-\U0002EBEF]+"};
    std::wregex kata_p{L"[\u30A1-\u30FF・ー]+"};
    std::wregex hira_p{L"[\u3041-\u309F]+"};
    std::wregex alpha_p{L"[a-zA-Z]+"};
    std::wregex yomi_p{L"[\u30A1-\u30FF・ー\u3041-\u309F]+"};
    std::wregex num_p{L"[〇一二三四五六七八九十百千万億兆0-9０-９]+"};
    std::wregex num_and_mark_p{L"[0-9０-９,.]+"};

    AlphaToYomi* alphaToYomi;
};

#endif  // INFER_KEIBERT_HPP
