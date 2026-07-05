// #ifndef INFER_KEI_PED_TRANSFORMER_H
// #define INFER_KEI_PED_TRANSFORMER_H

// #include "KeiPEDTransformerSessionHandler.h"
// #include <vector>
// #include <string>
// #include <tuple>

// class InferKeiPEDTransformer {
// public:
//     InferKeiPEDTransformer(const std::string& device = "cpu");

//     void load_model(const std::string& ckpt_path, const std::string& device = "cpu");

//     CustomTensor<float> inference(
//         const CustomTensor<int64_t>& japa,
//         const CustomTensor<int64_t>& hira,
//         const CustomTensor<int64_t>& hinshi,
//         const CustomTensor<int64_t>& dict_pitch,
//         const CustomTensor<int64_t>& acc_pitch,
//         const CustomTensor<int64_t>& japa_kei,
//         const CustomTensor<int64_t>& segment,
//         const CustomTensor<float>& japa_mask1,
//         const CustomTensor<float>& japa_mask2,
//         const CustomTensor<float>& style,
//         const CustomTensor<int64_t>& roma_size_tensor);

// private:
//     std::string device;
//     std::unique_ptr<Ort::KeiPEDTransformerSessionHandler> model;
// };

// #endif  // INFER_KEI_PED_TRANSFORMER_H

#ifndef INFER_KEI_PED_TRANSFORMER_H
#define INFER_KEI_PED_TRANSFORMER_H

#include "KeiPEDTransformerSessionHandler.h"
#include <vector>
#include <string>
#include <tuple>
#include <memory>
#include <dict_class.h>
#include <print.h>
#include <vector_utils.h>

class InferKeiPEDTransformer {
public:
    InferKeiPEDTransformer(std::shared_ptr<Dicts> dicts_, const json& hp_, const std::string& device = "cpu");

    void load_model(const std::string& ckpt_path, const std::string& device = "cpu");
    void load_style(const std::string& bin_path);

    CustomTensor<float> _inference(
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
        const CustomTensor<int64_t>& roma_size_tensor);

    std::tuple<CustomTensor<float>,CustomTensor<float> ,CustomTensor<float>> inference(
        const CustomTensor<int64_t>& japa,
        const CustomTensor<int64_t>& hira,
        const CustomTensor<int64_t>& hinshi,
        const CustomTensor<int64_t>& dict_pitch,
        const CustomTensor<int64_t>& acc_pitch,
        const std::vector<std::wstring>& japa_list,
        const std::vector<std::wstring>& roma_list,
        const CustomTensor<float>* style = nullptr);

    std::pair<std::vector<float>, std::vector<float>> get_embed_mask(const std::wstring& input);

    std::tuple<CustomTensor<int64_t>, CustomTensor<int64_t>, CustomTensor<float>, CustomTensor<float>, CustomTensor<int64_t>>
    prepare_kei_inputs(const std::vector<std::wstring>& japa_list, const std::vector<std::wstring>& roma_list);

private:
    std::string device;
    json hp;
    std::shared_ptr<Dicts> dicts;
    std::unique_ptr<Ort::KeiPEDTransformerSessionHandler> model;
    int64_t pad_idx;
    std::vector<float> style_vector;
};

#endif  // INFER_KEI_PED_TRANSFORMER_H
