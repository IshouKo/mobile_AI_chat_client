/**
 * @file    OrtSessionHandler.cpp
 *
 * @author  btran
 *
 * @date    2020-04-19
 *
 * Copyright (c) organization
 *
 */
#include "PitchEnergyDurTransSessionHandler.h"

namespace Ort
{

#if ENABLE_DEBUG
#define DEBUG_LOG(...)                                                                                                 \
    {                                                                                                                  \
        char str[100];                                                                                                 \
        snprintf(str, sizeof(str), __VA_ARGS__);                                                                       \
        std::cout << "[" << __FILE__ << "][" << __FUNCTION__ << "][Line " << __LINE__ << "] >>> " << str << std::endl; \
    }
#else
#define DEBUG_LOG(...)
#endif


//-----------------------------------------------------------------------------//
// piml class implementation
//-----------------------------------------------------------------------------//

std::vector<PitchEnergyDurTransSessionHandler::DataOutputType> PitchEnergyDurTransSessionHandler::operator()(
            const CustomTensor<int64_t> japa, 
            const CustomTensor<int64_t> hira, 
            const CustomTensor<int64_t> hinshi,
            const CustomTensor<int64_t> dict_pitch,
            const CustomTensor<int64_t> acc_pitch,
            const CustomTensor<float> pitch_prob,
            const CustomTensor<float> energy_prob,
            const CustomTensor<float> dur_prob)
{
    std::cout << "operator PitchTrans called" << std::endl;
    /*
    if (m_numInputs != inputData.size()) {
        throw std::runtime_error("Mismatch size of input data\n");
    }
    */
    std::vector<Ort::Value> inputTensors;

    inputTensors.emplace_back(createOrtTensor(japa));
    inputTensors.emplace_back(createOrtTensor(hira));
    inputTensors.emplace_back(createOrtTensor(hinshi));
    inputTensors.emplace_back(createOrtTensor(dict_pitch));
    inputTensors.emplace_back(createOrtTensor(acc_pitch));
    inputTensors.emplace_back(createOrtTensor(pitch_prob));
    inputTensors.emplace_back(createOrtTensor(energy_prob));
    inputTensors.emplace_back(createOrtTensor(dur_prob));

    auto outputTensors = m_session.Run(Ort::RunOptions{ nullptr }, m_inputNodeNames.data(), inputTensors.data(),
        m_numInputs, m_outputNodeNames.data(), m_numOutputs);

    assert(outputTensors.size() == m_numOutputs);
    std::vector<DataOutputType> outputData;
    outputData.reserve(m_numOutputs);

    // int count = 1;
    for (auto& elem : outputTensors) {
        //DEBUG_LOG("type of input %d: %s", count++, toString(elem.GetTensorTypeAndShapeInfo().GetElementType()).c_str());
        auto shape = elem.GetTensorTypeAndShapeInfo().GetShape(); // Get shape as std::vector<int64_t>
        float* data = std::move(elem.GetTensorMutableData<float>()); // Get data pointer
        
        // Create CustomTensor and add to outputData
        outputData.emplace_back(data, shape);
    }

    //outputData.emplace_back(m_stateTensor[m_numOutputs - 1].GetTensorMutableData<float>());

    return outputData;
}
}  // namespace Ort
