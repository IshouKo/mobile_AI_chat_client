#include <OrtSessionHandler.h>

namespace Ort
{
    class YomiBERTSessionHandler : public OrtSessionHandler
    {
    public:
        using OrtSessionHandler::OrtSessionHandler;
        //using DataOutputType = CustomTensor<float>;
        DataOutputType operator()(
            const CustomTensor<int64_t> japa, 
            const CustomTensor<int64_t> segment, 
            const CustomTensor<float> japa_mask1,
            const CustomTensor<float> japa_mask2,
            const CustomTensor<int64_t> hinshi,
            const CustomTensor<int64_t> src_onkun);
    };

    class YomiBERTKouhoSessionHandler : public OrtSessionHandler
    {
    public:
        using OrtSessionHandler::OrtSessionHandler;
        using DataOutputType = CustomTensor<int64_t>;
        DataOutputType operator()(
            const CustomTensor<int64_t> kouho, 
            const CustomTensor<int64_t> kouho_onkun, 
            const CustomTensor<float> kouho_mask1,
            const CustomTensor<float> kouho_mask2,
            const CustomTensor<float> pred_out);
    };
}  // namespace Ort