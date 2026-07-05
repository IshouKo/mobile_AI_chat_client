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
#include "YomiBERTSessionHandler.h"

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

YomiBERTSessionHandler::DataOutputType YomiBERTSessionHandler::operator()(
            const CustomTensor<int64_t> japa, 
            const CustomTensor<int64_t> segment, 
            const CustomTensor<float> japa_mask1,
            const CustomTensor<float> japa_mask2,
            const CustomTensor<int64_t> hinshi,
            const CustomTensor<int64_t> src_onkun)
{
    std::cout << "operator YomiBERT called" << std::endl;
    /*
    if (m_numInputs != inputData.size()) {
        throw std::runtime_error("Mismatch size of input data\n");
    }
    */
    std::vector<Ort::Value> inputTensors;

    inputTensors.emplace_back(createOrtTensor(japa));
    inputTensors.emplace_back(createOrtTensor(segment));
    inputTensors.emplace_back(createOrtTensor(japa_mask1));
    inputTensors.emplace_back(createOrtTensor(japa_mask2));
    inputTensors.emplace_back(createOrtTensor(hinshi));
    inputTensors.emplace_back(createOrtTensor(src_onkun));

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

    return outputData[0];
}

YomiBERTKouhoSessionHandler::DataOutputType YomiBERTKouhoSessionHandler::operator()(
            const CustomTensor<int64_t> kouho, 
            const CustomTensor<int64_t> kouho_onkun, 
            const CustomTensor<float> kouho_mask1,
            const CustomTensor<float> kouho_mask2,
            const CustomTensor<float> pred_out)
{
    std::cout << "operator YomiBERT Kouho called" << std::endl;
    /*
    if (m_numInputs != inputData.size()) {
        throw std::runtime_error("Mismatch size of input data\n");
    }
    */
    std::vector<Ort::Value> inputTensors;

    inputTensors.emplace_back(createOrtTensor(kouho));
    inputTensors.emplace_back(createOrtTensor(kouho_onkun));
    inputTensors.emplace_back(createOrtTensor(kouho_mask1));
    inputTensors.emplace_back(createOrtTensor(kouho_mask2));
    inputTensors.emplace_back(createOrtTensor(pred_out));

    auto outputTensors = m_session.Run(Ort::RunOptions{ nullptr }, m_inputNodeNames.data(), inputTensors.data(),
        m_numInputs, m_outputNodeNames.data(), m_numOutputs);

    assert(outputTensors.size() == m_numOutputs);
    std::vector<DataOutputType> outputData;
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

    return outputData[0];
}
}  // namespace Ort
