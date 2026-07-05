#ifndef INFER_FASTPITCH_H
#define INFER_FASTPITCH_H

#include "MBiSTFTSessionHandler.h"
#include <vector>
#include <string>
#include <print.h>



class InferMBiSTFT {
public:
    InferMBiSTFT(const std::string& device = "cpu");

    void load_model(const std::string& ckpt_path, const std::string& device = "cpu");
    
CustomTensor<float> inference(const CustomTensor<int64_t>& inputs,
                              const CustomTensor<float>& base_pitch,
                              const CustomTensor<float>& base_energy,
                              const CustomTensor<float>& base_dur,
                              int64_t speaker_id = 0,                           
                              float noise_scale = 0.667,
                              float length_scale = 1.0,
                              float noise_scale_w = 1.0);

private:
    std::string device;
    std::unique_ptr<Ort::MBiSTFTSessionHandler> model;
};

#endif  // INFER_FASTPITCH_H