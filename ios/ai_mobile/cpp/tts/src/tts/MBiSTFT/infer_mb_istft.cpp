#include "infer_mb_istft.h"
#include <iostream>
#include <ctime>

// InferMBiSTFT::InferMBiSTFT(const std::string& device) : device(device) {
//     print("InferMBiSTFT constructor called");
// }

// void InferMBiSTFT::load_model(const std::string& ckpt_path, const std::string& device) {
//     print("InferMBiSTFT load_model called");
//     model.reset();
//     model.reset(new Ort::MBiSTFTSessionHandler(ckpt_path.c_str()));
//     print("done");
// }

// CustomTensor<float> InferMBiSTFT::inference(const CustomTensor<int64_t>& inputs,
//                             int64_t speaker_id,
//                             float tempo,
//                             const std::optional<CustomTensor<float>>& pitch_tgt_opt,
//                             const std::optional<CustomTensor<float>>& dur_tgt,
//                             const std::optional<CustomTensor<float>>& energy_tgt,
//                             float mean,
//                             float std) 
// {
//     print("fastpitch inference called");
//     auto start = std::chrono::high_resolution_clock::now();
//     for (int i = 0; i < inputs.size(); i++){
//         print(inputs.m_data[i]);
//     }

//     // Convert speaker_id to CustomTensor<int64_t>
//     CustomTensor<int64_t> speaker({speaker_id,}, {1});  // Assuming speaker_id is a single value tensor
//     CustomTensor<float> tempo_tensor({tempo,}, {1});  // Assuming tempo is a single value tensor

//     // Handle optional tensors
//     CustomTensor<float> pitch_tgt;
//     if (pitch_tgt_opt.has_value()) {
//         pitch_tgt = pitch_tgt_opt.value();
//     } else {
//         // Handle the case when pitch_tgt is not provided
//     }

//     // Assuming `MBiSTFTSessionHandler` is available and instantiated as `fastPitchHandler`
//     std::vector<CustomTensor<float>> outputs = model->operator()(inputs, tempo_tensor, pitch_tgt, speaker);

//     // Convert outputs to desired format
//     CustomTensor<float> mel;
//     if (!outputs.empty()) {
//         // Assuming the first output is what we need
//         mel = outputs[0];  // You might need to adjust this based on your actual output handling
//     }

//     auto end = std::chrono::high_resolution_clock::now();
//     auto elapsed = std::chrono::duration_cast<std::chrono::microseconds>(end - start).count();
//     std::cout << "fast pitch elapsed: " << elapsed << " microseconds" << std::endl;

//     return mel;
// }

CustomTensor<float> combine_to_ped(const CustomTensor<float>& base_pitch, 
                                   const CustomTensor<float>& base_energy, 
                                   const CustomTensor<float>& base_dur) {
    // Validate shapes
    if (base_pitch.shape() != base_energy.shape() || base_pitch.shape() != base_dur.shape()) {
        throw std::invalid_argument("Input tensors must have the same shape.");
    }

    // Retrieve the shape and size
    const auto& shape = base_pitch.shape();
    if (shape.size() != 3 || shape[0] != 1 || shape[1] != 1) {
        throw std::invalid_argument("Input tensors must have a shape of (1, 1, seq_len).");
    }

    int64_t seq_len = shape[2];

    // Create a vector to hold the concatenated data
    std::vector<float> concatenated_data;
    concatenated_data.reserve(seq_len * 3); // Reserve space for seq_len * 3 elements

    // Interleave the data from the three tensors
    for (int64_t i = 0; i < seq_len; ++i) {
        concatenated_data.push_back(base_pitch.m_data[i]);
        concatenated_data.push_back(base_energy.m_data[i]);
        concatenated_data.push_back(base_dur.m_data[i]);
    }

    // Define the new shape (1, seq_len, 3)
    std::vector<int64_t> new_shape = {1, seq_len, 3};

    // Create and return the new tensor
    return CustomTensor<float>(concatenated_data, new_shape);
}



InferMBiSTFT::InferMBiSTFT(const std::string& device) : device(device) {
    print("InferMBiSTFT constructor called");
}

void InferMBiSTFT::load_model(const std::string& ckpt_path, const std::string& device) {
    print("InferMBiSTFT load_model called");
    model.reset();
    model.reset(new Ort::MBiSTFTSessionHandler(ckpt_path.c_str()));
    print("done");
}

CustomTensor<float> InferMBiSTFT::inference(const CustomTensor<int64_t>& inputs,
                            const CustomTensor<float>& base_pitch,
                            const CustomTensor<float>& base_energy,
                            const CustomTensor<float>& base_dur,
                            int64_t speaker_id,
                            float noise_scale,
                            float length_scale,
                            float noise_scale_w) 
{
    // print("mbistft inference called");
    auto start = std::chrono::high_resolution_clock::now();
    // for (int i = 0; i < inputs.size(); i++){
    //     print(inputs.m_data[i]);
    // }
    // print("print_shape base_pitch");
    // for (auto elem:base_pitch.shape()){
    //     print(elem);
    // }
    // print("print_shape base_energy");
    // for (auto elem:base_energy.shape()){
    //     print(elem);
    // }
    // print("print_shape base_dur");
    // for (auto elem:base_dur.shape()){
    //     print(elem);
    // }

    // Convert speaker_id to CustomTensor<int64_t>
    CustomTensor<int64_t> speaker({speaker_id}, {1});  // Assuming speaker_id is a single value tensor
    //print("speaker",speaker.m_data[0]);
    CustomTensor<float> scales({noise_scale,length_scale,noise_scale_w}, {3});  // Assuming tempo is a single value tensor
    //print("scales",scales.m_data[0],scales.m_data[1],scales.m_data[2]);
    CustomTensor<int64_t> input_lengths({static_cast<int64_t>(inputs.size())},{1});
    //print("input_lengths",input_lengths.m_data[0]);
    CustomTensor<float> ped = combine_to_ped(base_pitch,base_energy,base_dur);
    //print("print_shape ped");
    // for (auto elem:ped.shape()){
    //     print(elem);
    // }

    // Assuming `MBiSTFTSessionHandler` is available and instantiated as `fastPitchHandler`
    std::vector<CustomTensor<float>> outputs = model->operator()(inputs, ped, input_lengths, scales, speaker);

    // Convert outputs to desired format
    CustomTensor<float> pred_audio;
    if (!outputs.empty()) {
        // Assuming the first output is what we need
        pred_audio = outputs[0];  // You might need to adjust this based on your actual output handling
    }
    // auto max_it = std::max_element(pred_audio.m_data.begin(),pred_audio.m_data.end());
    // float max_value = static_cast<float>(*max_it);
    // print("pred_audio_max: ",max_value);

    auto end = std::chrono::high_resolution_clock::now();
    auto elapsed = std::chrono::duration_cast<std::chrono::microseconds>(end - start).count();
    std::cout << "fast pitch elapsed: " << elapsed << " microseconds" << std::endl;

    return pred_audio;
}