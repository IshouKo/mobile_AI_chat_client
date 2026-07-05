/**
 * @file    OrtSessionHandler.hpp
 *
 * @author  btran
 *
 * @date    2020-04-19
 *
 * Copyright (c) organization
 *
 */

#pragma once
//#pragma comment(lib, "custom_op_library")
// #pragma comment(lib, "delayimp")
// #pragma comment(lib, "onnxruntime")
//#pragma comment(lib, "onnxruntime_common")
//#pragma comment(lib, "onnxruntime_flatbuffers")
//#pragma comment(lib, "onnxruntime_framework")
//#pragma comment(lib, "onnxruntime_graph")
//#pragma comment(lib, "onnxruntime_mlas")
//#pragma comment(lib, "onnxruntime_mocked_allocator")
//#pragma comment(lib, "onnxruntime_optimizer")
//#pragma comment(lib, "onnxruntime_providers")
//#pragma comment(lib, "onnxruntime_providers_shared")
//#pragma comment(lib, "onnxruntime_session")
//#pragma comment(lib, "onnxruntime_test_utils")
//#pragma comment(lib, "onnxruntime_util")

#include <memory>
#include <string>
#include <utility>
#include <vector>
#include <onnxruntime_cxx_api.h>
#include "print.h"
#include <algorithm>
#include <cassert>
#include <numeric>
#include <sstream>
#include <iostream>
#include <cstdlib>
#include <random>
#include <limits>

#include <vector_utils.h>

namespace Ort
{
    // inline int64_t get_size(std::vector<int64_t>shape) {
    //     int64_t size = std::accumulate(std::begin(shape), std::end(shape), 1, std::multiplies<int64_t>());
    //     print("get_size called", size);
    //     return size;
    // }

    class OrtSessionHandler
    {
    public:
        OrtSessionHandler(const ORTCHAR_T* modelPath);
        OrtSessionHandler(ORTCHAR_T* buf, int length);
        ~OrtSessionHandler();

        using DataOutputType = CustomTensor<float>;
        std::vector<Ort::Value> operator()(const std::vector<Ort::Value> inputTensors);

    protected:
        void initSession();
        void initSessionFromArray(ORTCHAR_T* buf, int length);
        void initModelInfo();

        template<typename T>
        Ort::Value createOrtTensor(const CustomTensor<T>& tensor) {
            // Check data type and create tensor accordingly
            ONNXTensorElementDataType type;
            if constexpr (std::is_same<T, float>::value) {
                type = ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT;
            } else if constexpr (std::is_same<T, int64_t>::value) {
                type = ONNX_TENSOR_ELEMENT_DATA_TYPE_INT64;
            } else {
                throw std::invalid_argument("Unsupported data type for ONNX tensor.");
            }

            // Convert shape to a format accepted by ONNX Runtime
            std::vector<int64_t> shape = tensor.shape();
            const std::vector<int64_t>& shape_ref = shape; // Ensure we have a reference to avoid copying

            // Create the tensor. Note: ONNX Runtime expects non-const data pointer.
            Ort::MemoryInfo memoryInfo = Ort::MemoryInfo::CreateCpu(OrtArenaAllocator, OrtMemTypeDefault);
            Ort::Value ort_tensor = Ort::Value::CreateTensor<T>(memoryInfo, const_cast<T*>(tensor.m_data.data()), tensor.size(), shape_ref.data(), shape_ref.size());

            return ort_tensor;
        }
        Ort::Value createFloatTensor(CustomTensor<float> inputData);
        Ort::Value createIntTensor(CustomTensor<int64_t> inputData);

    protected:
        const ORTCHAR_T* m_modelPath;

        Ort::Session m_session;
        Ort::Env m_env;
        Ort::MemoryInfo m_memoryInfo;
        Ort::AllocatorWithDefaultOptions m_ortAllocator;

        std::vector<std::vector<int64_t>> m_inputShapes;
        std::vector<std::vector<int64_t>> m_outputShapes;

        std::vector<int64_t> m_inputTensorSizes;
        std::vector<int64_t> m_outputTensorSizes;

        uint8_t m_numInputs;
        uint8_t m_numOutputs;

        std::vector<char*> m_inputNodeNames;
        std::vector<char*> m_outputNodeNames;



        bool m_inputShapesProvided = false;
    };
}  // namespace Ort