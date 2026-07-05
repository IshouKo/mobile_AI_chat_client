#ifndef INFER_PITCHENERGYDURTRANSFORMER_H
#define INFER_PITCHENERGYDURTRANSFORMER_H

#include "PitchEnergyDurTransSessionHandler.h"
#include <vector>
#include <string>
#include <print.h>

class InferPitchEnergyDurTransformer {
public:
    InferPitchEnergyDurTransformer(const std::string& device = "cpu");

    void load_model(const std::string& ckpt_path, const std::string& device = "cpu");
    
    std::tuple<CustomTensor<float>,CustomTensor<float> ,CustomTensor<float>> inference(const CustomTensor<int64_t> japa, 
                                    const CustomTensor<int64_t> hira, 
                                    const CustomTensor<int64_t> hinshi,
                                    const CustomTensor<int64_t> dict_pitch,
                                    const CustomTensor<int64_t> acc_pitch,
                                    const CustomTensor<float> pitch_prob,
                                    const CustomTensor<float> energy_prob,
                                    const CustomTensor<float> dur_prob,  
                                    int speaker_id = 0, bool append_space = false);

private:
    std::string device;
    std::unique_ptr<Ort::PitchEnergyDurTransSessionHandler> model;
};

#endif  // INFER_PITCHENERGYDURTRANSFORMER_H