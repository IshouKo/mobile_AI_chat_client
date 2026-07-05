#include "infer_pitch_transformer.h"
#include <iostream>
#include <ctime>

InferPitchTransformer::InferPitchTransformer(const std::string& device) : device(device) {
    print("InferPitchTransformer constructor called");
}

void InferPitchTransformer::load_model(const std::string& ckpt_path, const std::string& device) {
    print("InferPitchTransformer load_model called");
    model.reset(); // Clear the existing model if any
    model.reset(new Ort::PitchTransSessionHandler(ckpt_path.c_str()));
    print("Model loaded successfully");
}

CustomTensor<float> InferPitchTransformer::inference(const CustomTensor<int64_t> japa, 
                                                    const CustomTensor<int64_t> hira, 
                                                    const CustomTensor<int64_t> hinshi,
                                                    const CustomTensor<int64_t> dict_pitch,
                                                    const CustomTensor<int64_t> acc_pitch,
                                                    const CustomTensor<float> mean_val,
                                                    const CustomTensor<float> std_val, 
                                                    int speaker_id, bool append_space) {
    print("InferPitchTransformer inference called");

    CustomTensor<int64_t> speaker({speaker_id,}, {1});  // Assuming speaker_id is a single value tensor
    std::vector<CustomTensor<float>> outputs = model->operator()(japa, hira, hinshi, dict_pitch, acc_pitch, mean_val, std_val);

    CustomTensor<float> pred_out;
    if (!outputs.empty()) {
        // Assuming the first output is what we need
        pred_out = outputs[0];  // Adjust based on actual output handling
    }

    return pred_out;
}