#include "infer_kei_ped_transformer.h"
#include <iostream>
#include <fstream>
#include <numeric>
#include <cmath>

InferKeiPEDTransformer::InferKeiPEDTransformer(std::shared_ptr<Dicts> dicts_, const json& hp_, const std::string& device)
    : dicts(dicts_), hp(hp_), device(device), style_vector(256, 0.0f) {
    pad_idx = dicts->japa_D[L"<PAD>"];
    std::cout << "InferKeiPEDTransformer constructor called" << std::endl;
    if (hp.contains("style_path")) {
        std::string style_path = hp["style_path"].get<std::string>();
        load_style(style_path);
        print("style loaded!!");
    }
}

void InferKeiPEDTransformer::load_model(const std::string& ckpt_path, const std::string& device) {
    std::cout << "InferKeiPEDTransformer load_model called" << std::endl;
    model.reset();
    model.reset(new Ort::KeiPEDTransformerSessionHandler(ckpt_path.c_str()));
    std::cout << "Model loaded successfully" << std::endl;
}

void InferKeiPEDTransformer::load_style(const std::string& bin_path) {
    std::ifstream infile(bin_path, std::ios::binary);
    if (!infile.is_open()) {
        throw std::runtime_error("Failed to open style bin file: " + bin_path);
    }
    infile.read(reinterpret_cast<char*>(style_vector.data()), style_vector.size() * sizeof(float));
    infile.close();
}


CustomTensor<float> InferKeiPEDTransformer::_inference(
    const CustomTensor<int64_t>& japa,
    const CustomTensor<int64_t>& hira,
    const CustomTensor<int64_t>& hinshi,
    const CustomTensor<int64_t>& dict_pitch,
    const CustomTensor<int64_t>& acc_pitch,
    const CustomTensor<int64_t>& japa_kei,
    const CustomTensor<int64_t>& segment,
    const CustomTensor<float>& japa_mask1,
    const CustomTensor<float>& japa_mask2,
    const CustomTensor<float>& style,
    const CustomTensor<int64_t>& roma_size_tensor) {

    auto outputs = model->operator()(japa, hira, hinshi, dict_pitch, acc_pitch,
                                     japa_kei, segment, japa_mask1, japa_mask2,
                                     style, roma_size_tensor);

    if (outputs.empty()) {
        throw std::runtime_error("Inference failed: output is empty");
    }

    return outputs[0];
}

std::tuple<CustomTensor<float>,CustomTensor<float> ,CustomTensor<float>> InferKeiPEDTransformer::inference(
    const CustomTensor<int64_t>& japa,
    const CustomTensor<int64_t>& hira,
    const CustomTensor<int64_t>& hinshi,
    const CustomTensor<int64_t>& dict_pitch,
    const CustomTensor<int64_t>& acc_pitch,
    const std::vector<std::wstring>& japa_list,
    const std::vector<std::wstring>& roma_list,
    const CustomTensor<float>* style) {

    auto [japa_kei, segment, mask1, mask2, roma_size_tensor] = prepare_kei_inputs(japa_list, roma_list);

    CustomTensor<float> style_tensor;
    if (style) {
        style_tensor = *style;
    } else {
        style_tensor = CustomTensor<float>(style_vector, {1, static_cast<int64_t>(style_vector.size())});
    }

    // print_shape(japa.shape());
    // print_shape(hira.shape());
    // print_shape(hinshi.shape());
    // print_shape(dict_pitch.shape());
    // print_shape(acc_pitch.shape());
    // print_shape(japa_kei.shape());
    // print_shape(segment.shape());
    // print_shape(mask1.shape());
    // print_shape(mask2.shape());
    // print_shape(style_tensor.shape());
    // print_shape(roma_size_tensor.shape());
    auto outputs = model->operator()(japa, hira, hinshi, dict_pitch, acc_pitch,
                                     japa_kei, segment, mask1, mask2,
                                     style_tensor, roma_size_tensor);

    CustomTensor<float> pred_pitch;
    CustomTensor<float> pred_energy;
    CustomTensor<float> pred_dur;
    if (outputs.empty()) {
        throw std::runtime_error("Inference failed: output is empty");
    }
    pred_pitch = outputs[0];  // Adjust based on actual output handling
    pred_energy = outputs[1];  // Adjust based on actual output handling
    pred_dur = outputs[2];  // Adjust based on actual output handling
    return {pred_pitch,pred_energy,pred_dur};
}

std::pair<std::vector<float>, std::vector<float>> InferKeiPEDTransformer::get_embed_mask(const std::wstring& input) {
    size_t len = input.size();
    std::vector<float> a(len), b(len);

    if (len == 0) {
        return {a, b};
    }

    if (len == 1) {
        a[0] = 1.0f;
        b[0] = 1.0f;
        return {a, b};
    }

    float step = 1.0f / (len - 1);
    for (size_t i = 0; i < len; ++i) {
        a[i] = 1.0f - step * i;     // 1.0 → 0.0
        b[i] = step * i;            // 0.0 → 1.0
    }

    return {a, b};
}

std::tuple<CustomTensor<int64_t>, CustomTensor<int64_t>, CustomTensor<float>, CustomTensor<float>, CustomTensor<int64_t>>
InferKeiPEDTransformer::prepare_kei_inputs(const std::vector<std::wstring>& japa_list, const std::vector<std::wstring>& roma_list) {
    std::vector<std::vector<int64_t>> japa_idx_list;
    std::vector<std::vector<float>> mask1_list;
    std::vector<std::vector<float>> mask2_list;
    std::vector<int64_t> segment_list;
    std::vector<int64_t> roma_sizes;

    size_t japa_max_len = 0;
    for (const auto& ja : japa_list) {
        japa_max_len = std::max(japa_max_len, ja.size());
    }

    for (size_t i = 0; i < japa_list.size(); ++i) {
        const std::wstring& ja = japa_list[i];
        auto ja_str = wstr_to_utf8(ja);
        //std::vector<int64_t> j_idx;
        std::vector<int64_t> japa_idx_row;
        for (const wchar_t& ja_ : ja) {
            std::wstring ja_wstr(1,ja_);
            // auto idx = accessDictInt(japa_d, wstr_to_utf8(ja_wstr));
            // print("idx",idx);
            japa_idx_row.push_back((int64_t)accessDictInt(dicts->japa_D, ja_wstr) + ((japa_max_len - ja.size()) * pad_idx));
        }
        japa_idx_row.resize(japa_max_len, pad_idx);
        japa_idx_list.push_back(japa_idx_row);

        auto [a, b] = get_embed_mask(ja);
        a.resize(japa_max_len, 0.0f);
        b.resize(japa_max_len, 0.0f);
        mask1_list.push_back(a);
        mask2_list.push_back(b);

        segment_list.push_back(1);
        roma_sizes.push_back(roma_list[i].length());
    }

    std::vector<int64_t> japa_idx_flatten, segment_flatten, roma_size_flatten;
    std::vector<float> mask1_flatten, mask2_flatten;
    for (size_t i = 0; i < japa_list.size(); ++i) {
        japa_idx_flatten.insert(japa_idx_flatten.end(), japa_idx_list[i].begin(), japa_idx_list[i].end());
        mask1_flatten.insert(mask1_flatten.end(), mask1_list[i].begin(), mask1_list[i].end());
        mask2_flatten.insert(mask2_flatten.end(), mask2_list[i].begin(), mask2_list[i].end());
    }

    CustomTensor<int64_t> japa_tensor(japa_idx_flatten, {1, static_cast<int64_t>(japa_list.size()), static_cast<int64_t>(japa_max_len)});
    CustomTensor<float> mask1_tensor(mask1_flatten, {1, static_cast<int64_t>(japa_list.size()), static_cast<int64_t>(japa_max_len)});
    CustomTensor<float> mask2_tensor(mask2_flatten, {1, static_cast<int64_t>(japa_list.size()), static_cast<int64_t>(japa_max_len)});
    CustomTensor<int64_t> segment_tensor(segment_list, {1, static_cast<int64_t>(segment_list.size())});
    CustomTensor<int64_t> roma_size_tensor(roma_sizes, {static_cast<int64_t>(roma_sizes.size())});

    return {japa_tensor, segment_tensor, mask1_tensor, mask2_tensor, roma_size_tensor};
}
