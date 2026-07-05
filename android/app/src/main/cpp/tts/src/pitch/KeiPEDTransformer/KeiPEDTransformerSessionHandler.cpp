#include "KeiPEDTransformerSessionHandler.h"
#include <iostream>
#include <cassert>

namespace Ort {

std::vector<KeiPEDTransformerSessionHandler::DataOutputType> KeiPEDTransformerSessionHandler::operator()(
    const CustomTensor<int64_t>& japa,
    const CustomTensor<int64_t>& hira,
    const CustomTensor<int64_t>& hinshi,
    const CustomTensor<int64_t>& dict_pitch,
    const CustomTensor<int64_t>& acc_pitch,
    const CustomTensor<int64_t>& japa_kei,
    const CustomTensor<int64_t>& segment,
    const CustomTensor<float>& japa_mask1,
    const CustomTensor<float>& japa_mask2,
    const CustomTensor<float>& style,
    const CustomTensor<int64_t>& roma_size_tensor)
{
    std::cout << "KeiPEDTransformer operator() called" << std::endl;

    std::vector<Ort::Value> inputTensors;
    inputTensors.emplace_back(createOrtTensor(japa));
    inputTensors.emplace_back(createOrtTensor(hira));
    inputTensors.emplace_back(createOrtTensor(hinshi));
    inputTensors.emplace_back(createOrtTensor(dict_pitch));
    inputTensors.emplace_back(createOrtTensor(acc_pitch));
    inputTensors.emplace_back(createOrtTensor(japa_kei));
    inputTensors.emplace_back(createOrtTensor(segment));
    inputTensors.emplace_back(createOrtTensor(japa_mask1));
    inputTensors.emplace_back(createOrtTensor(japa_mask2));
    inputTensors.emplace_back(createOrtTensor(style));
    inputTensors.emplace_back(createOrtTensor(roma_size_tensor));

    auto outputTensors = m_session.Run(
        Ort::RunOptions{ nullptr },
        m_inputNodeNames.data(), inputTensors.data(), m_numInputs,
        m_outputNodeNames.data(), m_numOutputs
    );

    assert(outputTensors.size() == m_numOutputs);

    std::vector<DataOutputType> outputData;
    outputData.reserve(m_numOutputs);

    for (auto& elem : outputTensors) {
        float* data = std::move(elem.GetTensorMutableData<float>());
        auto shape = elem.GetTensorTypeAndShapeInfo().GetShape();
        outputData.emplace_back(data, shape);
    }

    return outputData;
}

std::vector<KeiPEDTransformerSessionHandlerA::DataOutputType> KeiPEDTransformerSessionHandlerA::operator()(
    const CustomTensor<int64_t>& japa_kei,
    const CustomTensor<int64_t>& segment,
    const CustomTensor<float>& japa_mask1,
    const CustomTensor<float>& japa_mask2,
    const CustomTensor<float>& style)
{
    std::cout << "KeiPEDTransformerA operator() called" << std::endl;

    std::vector<Ort::Value> inputTensors;
    inputTensors.emplace_back(createOrtTensor(japa_kei));
    inputTensors.emplace_back(createOrtTensor(segment));
    inputTensors.emplace_back(createOrtTensor(japa_mask1));
    inputTensors.emplace_back(createOrtTensor(japa_mask2));
    inputTensors.emplace_back(createOrtTensor(style));

    auto outputTensors = m_session.Run(
        Ort::RunOptions{ nullptr },
        m_inputNodeNames.data(), inputTensors.data(), m_numInputs,
        m_outputNodeNames.data(), m_numOutputs
    );

    assert(outputTensors.size() == m_numOutputs);

    std::vector<DataOutputType> outputData;
    outputData.reserve(m_numOutputs);

    for (auto& elem : outputTensors) {
        float* data = std::move(elem.GetTensorMutableData<float>());
        auto shape = elem.GetTensorTypeAndShapeInfo().GetShape();
        outputData.emplace_back(data, shape);
    }

    return outputData;
}

std::vector<KeiPEDTransformerSessionHandlerB::DataOutputType> KeiPEDTransformerSessionHandlerB::operator()(
    const CustomTensor<int64_t>& japa,
    const CustomTensor<int64_t>& hira,
    const CustomTensor<int64_t>& hinshi,
    const CustomTensor<int64_t>& dict_pitch,
    const CustomTensor<int64_t>& acc_pitch,
    const CustomTensor<float>& spread_PED_pred)
{
    std::cout << "KeiPEDTransformerB operator() called" << std::endl;

    std::vector<Ort::Value> inputTensors;
    inputTensors.emplace_back(createOrtTensor(japa));
    inputTensors.emplace_back(createOrtTensor(hira));
    inputTensors.emplace_back(createOrtTensor(hinshi));
    inputTensors.emplace_back(createOrtTensor(dict_pitch));
    inputTensors.emplace_back(createOrtTensor(acc_pitch));
    inputTensors.emplace_back(createOrtTensor(spread_PED_pred));

    auto outputTensors = m_session.Run(
        Ort::RunOptions{ nullptr },
        m_inputNodeNames.data(), inputTensors.data(), m_numInputs,
        m_outputNodeNames.data(), m_numOutputs
    );

    assert(outputTensors.size() == m_numOutputs);

    std::vector<DataOutputType> outputData;
    outputData.reserve(m_numOutputs);

    for (auto& elem : outputTensors) {
        float* data = std::move(elem.GetTensorMutableData<float>());
        auto shape = elem.GetTensorTypeAndShapeInfo().GetShape();
        outputData.emplace_back(data, shape);
    }

    return outputData;
}

}  // namespace Ort