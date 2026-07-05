#include "infer_pitch_energy_dur_transformer.h"
#include <iostream>
#include <ctime>

InferPitchEnergyDurTransformer::InferPitchEnergyDurTransformer(const std::string& device) : device(device) {
    print("InferPitchEnergyDurTransformer constructor called");
}

void InferPitchEnergyDurTransformer::load_model(const std::string& ckpt_path, const std::string& device) {
    print("InferPitchEnergyDurTransformer load_model called");
    model.reset(); // Clear the existing model if any
    model.reset(new Ort::PitchEnergyDurTransSessionHandler(ckpt_path.c_str()));
    print("Model loaded successfully");
}

std::tuple<CustomTensor<float>,CustomTensor<float> ,CustomTensor<float>> InferPitchEnergyDurTransformer::inference(const CustomTensor<int64_t> japa, 
                                                    const CustomTensor<int64_t> hira, 
                                                    const CustomTensor<int64_t> hinshi,
                                                    const CustomTensor<int64_t> dict_pitch,
                                                    const CustomTensor<int64_t> acc_pitch,
                                                    const CustomTensor<float> pitch_prob,
                                                    const CustomTensor<float> energy_prob, 
                                                    const CustomTensor<float> dur_prob, 
                                                    int speaker_id, bool append_space) {
    print("InferPitchEnergyDurTransformer inference called");
    CustomTensor<int64_t> speaker({speaker_id,}, {1});  // Assuming speaker_id is a single value tensor
    std::vector<CustomTensor<float>> outputs = model->operator()(japa, hira, hinshi, dict_pitch, acc_pitch, pitch_prob, energy_prob, dur_prob);

    CustomTensor<float> pred_pitch;
    CustomTensor<float> pred_energy;
    CustomTensor<float> pred_dur;
    if (!outputs.empty()) {
        // Assuming the first output is what we need
        pred_pitch = outputs[0];  // Adjust based on actual output handling
        pred_energy = outputs[1];  // Adjust based on actual output handling
        pred_dur = outputs[2];  // Adjust based on actual output handling

        print("pred_pitch",pred_pitch.m_data[0],pred_pitch.m_data[1],pred_pitch.m_data[2],pred_pitch.m_data[3],pred_pitch.m_data[4]);
        print("pred_energy",pred_energy.m_data[0],pred_energy.m_data[1],pred_energy.m_data[2],pred_energy.m_data[3],pred_energy.m_data[4]);
        print("pred_dur",pred_dur.m_data[0],pred_dur.m_data[1],pred_dur.m_data[2],pred_dur.m_data[3],pred_dur.m_data[4]);
    }

    return {pred_pitch,pred_energy,pred_dur};
}