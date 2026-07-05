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
#include "MBiSTFTSessionHandler.h"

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

// // テンソルの形状と中身をプリントする関数
// void printTensor(const Ort::Value &tensor) {
//     // テンソルの形状を取得
//     auto tensorInfo = tensor.GetTensorTypeAndShapeInfo();
//     auto shape = tensorInfo.GetShape();

//     std::cout << "Shape: [";
//     for (size_t i = 0; i < shape.size(); i++) {
//         std::cout << shape[i] << (i < shape.size() - 1 ? ", " : "");
//     }
//     std::cout << "]" << std::endl;

//     // ここでは例としてfloat型のテンソルを扱う
//     // 実際には、tensorInfo.GetElementType() を確認し、対応する型にキャストする必要がある
//     if (tensorInfo.GetElementType() == ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT) {
//         const float* floatArr = tensor.GetTensorData<float>();
//         size_t totalNumElements = tensorInfo.GetElementCount();
//         std::cout << "Values: ";
//         for (size_t i = 0; i < totalNumElements; i++) {
//             std::cout << floatArr[i] << (i < totalNumElements - 1 ? ", " : "");
//         }
//         std::cout << std::endl;
//     }
//     else if (tensorInfo.GetElementType() == ONNX_TENSOR_ELEMENT_DATA_TYPE_INT64) {
//         const int64_t* intArr = tensor.GetTensorData<int64_t>();
//         size_t totalNumElements = tensorInfo.GetElementCount();
//         std::cout << "Values: ";
//         for (size_t i = 0; i < totalNumElements; i++) {
//             std::cout << intArr[i] << (i < totalNumElements - 1 ? ", " : "");
//         }
//         std::cout << std::endl;
//     }
//     // 他のデータタイプに対しても同様の処理を追加
// }


std::vector<MBiSTFTSessionHandler::DataOutputType> MBiSTFTSessionHandler::operator()(
            const CustomTensor<int64_t> input,  
            const CustomTensor<float> ped,
            const CustomTensor<int64_t> input_lengths,
            const CustomTensor<float> scales,
            const CustomTensor<int64_t> sid)
{
    std::cout << "operator MBiSTFT called" << std::endl;
    /*
    if (m_numInputs != inputData.size()) {
        throw std::runtime_error("Mismatch size of input data\n");
    }
    */
    std::vector<Ort::Value> inputTensors;

    inputTensors.emplace_back(createOrtTensor(input));
    inputTensors.emplace_back(createOrtTensor(ped));
    inputTensors.emplace_back(createOrtTensor(input_lengths));
    inputTensors.emplace_back(createOrtTensor(scales));
    inputTensors.emplace_back(createOrtTensor(sid));

    // for (const auto& tensor : inputTensors) {
    //     printTensor(tensor);
    // }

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

// std::vector<MBiSTFTWithBaseSessionHandler::DataOutputType> MBiSTFTWithBaseSessionHandler::operator()(
//             const CustomTensor<int64_t> input,
//             const CustomTensor<float> base_pitch,  
//             const CustomTensor<float> base_dur,  
//             const CustomTensor<float> base_energy,  
//             const CustomTensor<float> pace,
//             const CustomTensor<int64_t> speaker)
// {
//     std::cout << "operator MBiSTFTWithBase called" << std::endl;
//     /*
//     if (m_numInputs != inputData.size()) {
//         throw std::runtime_error("Mismatch size of input data\n");
//     }
//     */
//     std::vector<Ort::Value> inputTensors;

//     inputTensors.emplace_back(createOrtTensor(input));
//     inputTensors.emplace_back(createOrtTensor(base_pitch));
//     inputTensors.emplace_back(createOrtTensor(base_dur));
//     inputTensors.emplace_back(createOrtTensor(base_energy));
//     inputTensors.emplace_back(createOrtTensor(pace));
//     inputTensors.emplace_back(createOrtTensor(speaker));

//     // for (const auto& tensor : inputTensors) {
//     //     printTensor(tensor);
//     // }

//     auto outputTensors = m_session.Run(Ort::RunOptions{ nullptr }, m_inputNodeNames.data(), inputTensors.data(),
//         m_numInputs, m_outputNodeNames.data(), m_numOutputs);

//     assert(outputTensors.size() == m_numOutputs);
//     std::vector<DataOutputType> outputData;
//     outputData.reserve(m_numOutputs);

//     // int count = 1;
//     for (auto& elem : outputTensors) {
//         //DEBUG_LOG("type of input %d: %s", count++, toString(elem.GetTensorTypeAndShapeInfo().GetElementType()).c_str());
//         auto shape = elem.GetTensorTypeAndShapeInfo().GetShape(); // Get shape as std::vector<int64_t>
//         float* data = std::move(elem.GetTensorMutableData<float>()); // Get data pointer
        
//         // Create CustomTensor and add to outputData
//         outputData.emplace_back(data, shape);
//     }


//     //outputData.emplace_back(m_stateTensor[m_numOutputs - 1].GetTensorMutableData<float>());

//     return outputData;
// }
}  // namespace Ort
