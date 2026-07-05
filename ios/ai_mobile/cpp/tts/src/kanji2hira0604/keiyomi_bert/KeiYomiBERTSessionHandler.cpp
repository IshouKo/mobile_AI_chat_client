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
#include "KeiYomiBERTSessionHandler.h"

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

std::vector<CustomTensor<int64_t>> KeiYomiBERTSessionHandler::operator()(const CustomTensor<int64_t> japa, 
                                               const CustomTensor<int64_t> kouho_japa, 
                                               const CustomTensor<int64_t> kouho_hira,
                                               const CustomTensor<int64_t> kouho_len,
                                               const CustomTensor<float> japa_mask1,
                                               const CustomTensor<float> japa_mask2,
                                               const CustomTensor<float> hira_mask1,
                                               const CustomTensor<float> hira_mask2,
                                               const CustomTensor<int64_t> pre_info,
                                               const CustomTensor<int64_t> post_info,
                                               const CustomTensor<int64_t> segment)
{
    //std::cout << "operator keibert called" << std::endl;
    /*
    if (m_numInputs != inputData.size()) {
        throw std::runtime_error("Mismatch size of input data\n");
    }
    */
    std::vector<Ort::Value> inputTensors;

    inputTensors.emplace_back(createOrtTensor(japa));
    inputTensors.emplace_back(createOrtTensor(kouho_japa));
    inputTensors.emplace_back(createOrtTensor(kouho_hira));
    inputTensors.emplace_back(createOrtTensor(kouho_len));
    inputTensors.emplace_back(createOrtTensor(japa_mask1));
    inputTensors.emplace_back(createOrtTensor(japa_mask2));
    inputTensors.emplace_back(createOrtTensor(hira_mask1));
    inputTensors.emplace_back(createOrtTensor(hira_mask2));
    inputTensors.emplace_back(createOrtTensor(pre_info));
    inputTensors.emplace_back(createOrtTensor(post_info));
    inputTensors.emplace_back(createOrtTensor(segment));

    auto outputTensors = m_session.Run(Ort::RunOptions{ nullptr }, m_inputNodeNames.data(), inputTensors.data(),
        m_numInputs, m_outputNodeNames.data(), m_numOutputs);

    assert(outputTensors.size() == m_numOutputs);
    std::vector<CustomTensor<int64_t>> outputData;
    outputData.reserve(m_numOutputs);

    // int count = 1;
    for (auto& elem : outputTensors) {
        //DEBUG_LOG("type of input %d: %s", count++, toString(elem.GetTensorTypeAndShapeInfo().GetElementType()).c_str());
        auto shape = elem.GetTensorTypeAndShapeInfo().GetShape(); // Get shape as std::vector<int64_t>
        int64_t* data = std::move(elem.GetTensorMutableData<int64_t>()); // Get data pointer
        
        // Create CustomTensor and add to outputData
        outputData.emplace_back(data, shape);
    }

    //outputData.emplace_back(m_stateTensor[m_numOutputs - 1].GetTensorMutableData<float>());

    return outputData;
}
}  // namespace Ort
