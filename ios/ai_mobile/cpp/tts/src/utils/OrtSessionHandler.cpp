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

#include "OrtSessionHandler.h"

namespace
{
std::string toString(const ONNXTensorElementDataType dataType)
{
    switch (dataType) {
        case ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT: {
            return "float";
        }
        case ONNX_TENSOR_ELEMENT_DATA_TYPE_UINT8: {
            return "uint8_t";
        }
        case ONNX_TENSOR_ELEMENT_DATA_TYPE_INT8: {
            return "int8_t";
        }
        case ONNX_TENSOR_ELEMENT_DATA_TYPE_UINT16: {
            return "uint16_t";
        }
        case ONNX_TENSOR_ELEMENT_DATA_TYPE_INT16: {
            return "int16_t";
        }
        case ONNX_TENSOR_ELEMENT_DATA_TYPE_INT32: {
            return "int32_t";
        }
        case ONNX_TENSOR_ELEMENT_DATA_TYPE_INT64: {
            return "int64_t";
        }
        case ONNX_TENSOR_ELEMENT_DATA_TYPE_STRING: {
            return "string";
        }
        case ONNX_TENSOR_ELEMENT_DATA_TYPE_BOOL: {
            return "bool";
        }
        case ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT16: {
            return "float16";
        }
        case ONNX_TENSOR_ELEMENT_DATA_TYPE_DOUBLE: {
            return "double";
        }
        case ONNX_TENSOR_ELEMENT_DATA_TYPE_UINT32: {
            return "uint32_t";
        }
        case ONNX_TENSOR_ELEMENT_DATA_TYPE_UINT64: {
            return "uint64_t";
        }
        case ONNX_TENSOR_ELEMENT_DATA_TYPE_COMPLEX64: {
            return "complex with float32 real and imaginary components";
        }
        case ONNX_TENSOR_ELEMENT_DATA_TYPE_COMPLEX128: {
            return "complex with float64 real and imaginary components";
        }
        case ONNX_TENSOR_ELEMENT_DATA_TYPE_BFLOAT16: {
            return "complex with float64 real and imaginary components";
        }
        default:
            return "undefined";
    }
}
}  // namespace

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

OrtSessionHandler::OrtSessionHandler(
    const ORTCHAR_T* modelPath)
    : m_modelPath(modelPath)
    , m_session(nullptr)
    , m_env(nullptr)
    , m_memoryInfo(nullptr)
    , m_ortAllocator()
    , m_inputShapes()
    , m_outputShapes()
    , m_numInputs(0)
    , m_numOutputs(0)
    , m_inputNodeNames()
    , m_outputNodeNames()
{
    this->initSession();
    this->initModelInfo();
}

OrtSessionHandler::OrtSessionHandler(
    ORTCHAR_T* buf, int length)
    : m_modelPath(nullptr)
    , m_session(nullptr)
    , m_env(nullptr)
    , m_memoryInfo(nullptr)
    , m_ortAllocator()
    , m_inputShapes()
    , m_outputShapes()
    , m_numInputs(0)
    , m_numOutputs(0)
    , m_inputNodeNames()
    , m_outputNodeNames()
{
    std::cout << "OrtSessionHandler construction called" << std::endl;
    this->initSessionFromArray(buf, length);
    this->initModelInfo();
}

OrtSessionHandler::~OrtSessionHandler()
{
    for (auto& elem : this->m_inputNodeNames) {
        free(elem);
        elem = nullptr;
    }
    this->m_inputNodeNames.clear();

    for (auto& elem : this->m_outputNodeNames) {
        free(elem);
        elem = nullptr;
    }
    this->m_outputNodeNames.clear();
}

void OrtSessionHandler::initSession()
{
    m_memoryInfo = Ort::MemoryInfo::CreateCpu(OrtArenaAllocator, OrtMemTypeDefault);
    Ort::SessionOptions sessionOptions;

    #if __EMSCRIPTEN__

    // TODO: need to take care of the following line as it is related to CPU
    // consumption using openmp
    // C APIを使用してスレッドオプションを作成
    OrtThreadingOptions* threadingOptions = nullptr;
    OrtStatus* status = Ort::GetApi().CreateThreadingOptions(&threadingOptions);
    if (status != nullptr) {
        // エラーハンドリング
        Ort::GetApi().ReleaseStatus(status); // ステータスオブジェクトを解放
    }

    // C APIを使用して環境を作成（グローバルスレッドプールを使用）
    OrtEnv* env = nullptr;
    status = Ort::GetApi().CreateEnvWithGlobalThreadPools(ORT_LOGGING_LEVEL_WARNING, "test", threadingOptions, &env);
    if (status != nullptr) {
        // エラーハンドリング
        Ort::GetApi().ReleaseStatus(status);
    }

    // C++ APIでOrt::Envオブジェクトを作成
    Ort::Env m_env(env); // 既存のOrtEnv*を使用してOrt::Envを構築
    #elif __ANDROID__
    m_env = Ort::Env(ORT_LOGGING_LEVEL_WARNING, "tts_android");
    #else
    m_env = Ort::Env(ORT_LOGGING_LEVEL_WARNING, "test");
    #endif
    sessionOptions.SetIntraOpNumThreads(1);


    sessionOptions.SetGraphOptimizationLevel(GraphOptimizationLevel::ORT_ENABLE_ALL);
    m_session = Ort::Session(m_env, m_modelPath, sessionOptions);

    m_numInputs = m_session.GetInputCount();
    print("Model number of inputs: ", (int)m_numInputs);

    m_inputNodeNames.reserve(m_numInputs);
    m_inputTensorSizes.reserve(m_numInputs);

    m_numOutputs = m_session.GetOutputCount();
    print("Model number of outputs: ", (int)m_numOutputs);

    m_outputNodeNames.reserve(m_numOutputs);
    m_outputTensorSizes.reserve(m_numOutputs);

}

void OrtSessionHandler::initSessionFromArray(ORTCHAR_T* buf, int length)
{
    std::cout << "OrtSessionHandler initSessionFromArray called" << std::endl;
    m_env = Ort::Env(ORT_LOGGING_LEVEL_WARNING, "test");
    m_memoryInfo = Ort::MemoryInfo::CreateCpu(OrtArenaAllocator, OrtMemTypeDefault);
    Ort::SessionOptions sessionOptions;

    // TODO: need to take care of the following line as it is related to CPU
    // consumption using openmp
    sessionOptions.SetIntraOpNumThreads(1);


    sessionOptions.SetGraphOptimizationLevel(GraphOptimizationLevel::ORT_ENABLE_ALL);
    m_session = Ort::Session(m_env, buf, length, sessionOptions);
    std::cout << "session created" << std::endl;
    m_numInputs = m_session.GetInputCount();
    DEBUG_LOG("Model number of inputs: %d\n", m_numInputs);

    m_inputNodeNames.reserve(m_numInputs);
    m_inputTensorSizes.reserve(m_numInputs);

    m_numOutputs = m_session.GetOutputCount();
    DEBUG_LOG("Model number of outputs: %d\n", m_numOutputs);

    m_outputNodeNames.reserve(m_numOutputs);
    m_outputTensorSizes.reserve(m_numOutputs);

}

void OrtSessionHandler::initModelInfo()
{
    for (int i = 0; i < m_numInputs; i++) {
        if (!m_inputShapesProvided) {
            Ort::TypeInfo typeInfo = m_session.GetInputTypeInfo(i);
            auto tensorInfo = typeInfo.GetTensorTypeAndShapeInfo();
            m_inputShapes.emplace_back(tensorInfo.GetShape());
        }
        std::cout << "Input " << i << " shape: [";
        // m_inputShapes[i]はstd::vector<int64_t>型
        for (size_t j = 0; j < m_inputShapes[i].size(); ++j) {
            std::cout << m_inputShapes[i][j];
            if (j < m_inputShapes[i].size() - 1) {
                std::cout << ", ";
            }
        }
        std::cout << "]" << std::endl;

        const auto& curInputShape = m_inputShapes[i];

        m_inputTensorSizes.emplace_back(
            std::accumulate(std::begin(curInputShape), std::end(curInputShape), 1, std::multiplies<int64_t>()));

        AllocatedStringPtr inputNamePtr = m_session.GetInputNameAllocated(i, m_ortAllocator);
        m_inputNodeNames.emplace_back(strdup(inputNamePtr.get()));
    }

    {
#if ENABLE_DEBUG
        std::stringstream ssInputs;
        ssInputs << "Model input shapes: ";
        ssInputs << m_inputShapes << std::endl;
        ssInputs << "Model input node names: ";
        ssInputs << m_inputNodeNames << std::endl;
        DEBUG_LOG("%s\n", ssInputs.str().c_str());
#endif
    }

    for (int i = 0; i < m_numOutputs; ++i) {
        Ort::TypeInfo typeInfo = m_session.GetOutputTypeInfo(i);
        auto tensorInfo = typeInfo.GetTensorTypeAndShapeInfo();

        m_outputShapes.emplace_back(tensorInfo.GetShape());

        AllocatedStringPtr outputNamePtr = m_session.GetOutputNameAllocated(i, m_ortAllocator);
        m_outputNodeNames.emplace_back(strdup(outputNamePtr.get()));
    }

    {
#if ENABLE_DEBUG
        std::stringstream ssOutputs;
        ssOutputs << "Model output shapes: ";
        ssOutputs << m_outputShapes << std::endl;
        ssOutputs << "Model output node names: ";
        ssOutputs << m_outputNodeNames << std::endl;
        DEBUG_LOG("%s\n", ssOutputs.str().c_str());
#endif
    }
}

Ort::Value OrtSessionHandler::createFloatTensor(CustomTensor<float> inputData) {
    Ort::MemoryInfo memoryInfo = Ort::MemoryInfo::CreateCpu(OrtArenaAllocator, OrtMemTypeDefault);
    return Ort::Value::CreateTensor<float>(memoryInfo, const_cast<float*>(inputData.m_data.data()), inputData.size(),
        inputData.shape().data(), inputData.shape().size());
}
Ort::Value OrtSessionHandler::createIntTensor(CustomTensor<int64_t> inputData) {
    Ort::MemoryInfo memoryInfo = Ort::MemoryInfo::CreateCpu(OrtArenaAllocator, OrtMemTypeDefault);
    return Ort::Value::CreateTensor<int64_t>(memoryInfo, const_cast<int64_t*>(inputData.m_data.data()), inputData.size(),
        inputData.shape().data(), inputData.shape().size());
}

std::vector<Ort::Value> OrtSessionHandler::
operator()(const std::vector<Ort::Value> inputTensors)
{
    std::cout << "OrtSessionHandler operator called" << std::endl;

    if (m_numInputs != inputTensors.size()) {
        throw std::runtime_error("Mismatch size of input data\n");
    }

    //Ort::MemoryInfo memoryInfo = Ort::MemoryInfo::CreateCpu(OrtArenaAllocator, OrtMemTypeDefault);
    //std::vector<Ort::Value> inputTensors;

    // for (int i = 0; i < m_numInputs; ++i) {
    //    inputTensors.emplace_back(
    //        Ort::Value::CreateTensor<float>(memoryInfo, const_cast<float*>(inputData[i]), m_inputTensorSizes[i],
    //            m_inputShapes[i].data(), m_inputShapes[i].size()));
    // }
    //inputTensors.emplace_back(createFloatTensor(inputData));

    //std::vector<Ort::Value> inputTensors = createTensor(inputArray, preInfo, postInfo);

    auto outputTensors = m_session.Run(Ort::RunOptions{ nullptr }, m_inputNodeNames.data(), inputTensors.data(),
        m_numInputs, m_outputNodeNames.data(), m_numOutputs);

    assert(outputTensors.size() == m_numOutputs);
    return outputTensors;
    // std::vector<DataOutputType> outputData;
    // outputData.reserve(m_numOutputs);

    // // int count = 1;
    // for (auto& elem : outputTensors) {
    //     //DEBUG_LOG("type of input %d: %s", count++, toString(elem.GetTensorTypeAndShapeInfo().GetElementType()).c_str());
    //     outputData.emplace_back(
    //         std::make_pair(std::move(elem.GetTensorMutableData<float>()), elem.GetTensorTypeAndShapeInfo().GetShape()));
    // }

    // //outputData.emplace_back(m_stateTensor[m_numOutputs - 1].GetTensorMutableData<float>());

    // return outputData;
}
}  // namespace Ort
