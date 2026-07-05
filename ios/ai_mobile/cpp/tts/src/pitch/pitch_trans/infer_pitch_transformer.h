#ifndef INFER_PITCHTRANSFORMER_H
#define INFER_PITCHTRANSFORMER_H

#include "PitchTransSessionHandler.h"
#include <vector>
#include <string>
#include <print.h>

class InferPitchTransformer {
public:
    InferPitchTransformer(const std::string& device = "cpu");

    void load_model(const std::string& ckpt_path, const std::string& device = "cpu");
    
    CustomTensor<float> inference(const CustomTensor<int64_t> japa, 
                                    const CustomTensor<int64_t> hira, 
                                    const CustomTensor<int64_t> hinshi,
                                    const CustomTensor<int64_t> dict_pitch,
                                    const CustomTensor<int64_t> acc_pitch,
                                    const CustomTensor<float> mean_val,
                                    const CustomTensor<float> std_val, 
                                    int speaker_id = 0, bool append_space = false);

private:
    std::string device;
    std::unique_ptr<Ort::PitchTransSessionHandler> model;
};

#endif  // INFER_PITCHTRANSFORMER_H