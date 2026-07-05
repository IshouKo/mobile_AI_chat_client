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
#include "KeiBERTSessionHandler.h"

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

std::vector<CustomTensor<int64_t>> KeiBERTSessionHandler::operator()(const CustomTensor<int64_t> inputArray, 
                                                                    const CustomTensor<int64_t> preInfo, 
                                                                    const CustomTensor<int64_t> postInfo)
{
    std::cout << "operator keibert called" << std::endl;
    /*
    if (m_numInputs != inputData.size()) {
        throw std::runtime_error("Mismatch size of input data\n");
    }
    */
    std::vector<Ort::Value> inputTensors;

    inputTensors.emplace_back(createOrtTensor(inputArray));
    inputTensors.emplace_back(createOrtTensor(preInfo));
    inputTensors.emplace_back(createOrtTensor(postInfo));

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
