#ifndef KEI_PED_TRANSFORMER_SESSION_HANDLER_H
#define KEI_PED_TRANSFORMER_SESSION_HANDLER_H

#include <OrtSessionHandler.h>

namespace Ort {
    class KeiPEDTransformerSessionHandler : public OrtSessionHandler {
    public:
        using OrtSessionHandler::OrtSessionHandler;

        std::vector<DataOutputType> operator()(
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
            const CustomTensor<int64_t>& roma_size_tensor);
    };
    class KeiPEDTransformerSessionHandlerA : public OrtSessionHandler {
    public:
        using OrtSessionHandler::OrtSessionHandler;

        std::vector<DataOutputType> operator()(
            const CustomTensor<int64_t>& japa_kei,
            const CustomTensor<int64_t>& segment,
            const CustomTensor<float>& japa_mask1,
            const CustomTensor<float>& japa_mask2,
            const CustomTensor<float>& style);
    };
    class KeiPEDTransformerSessionHandlerB : public OrtSessionHandler {
    public:
        using OrtSessionHandler::OrtSessionHandler;

        std::vector<DataOutputType> operator()(
            const CustomTensor<int64_t>& japa,
            const CustomTensor<int64_t>& hira,
            const CustomTensor<int64_t>& hinshi,
            const CustomTensor<int64_t>& dict_pitch,
            const CustomTensor<int64_t>& acc_pitch,
            const CustomTensor<float>& spread_PED_pred);
    };
}  // namespace Ort

#endif  // KEI_PED_TRANSFORMER_SESSION_HANDLER_H