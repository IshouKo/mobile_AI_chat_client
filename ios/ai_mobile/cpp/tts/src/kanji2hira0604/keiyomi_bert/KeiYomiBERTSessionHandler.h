#include <OrtSessionHandler.h>

namespace Ort
{
    class KeiYomiBERTSessionHandler : public OrtSessionHandler
    {
    public:
        using OrtSessionHandler::OrtSessionHandler;
        std::vector<CustomTensor<int64_t>> operator()(const CustomTensor<int64_t> japa, 
                                               const CustomTensor<int64_t> kouho_japa, 
                                               const CustomTensor<int64_t> kouho_hira,
                                               const CustomTensor<int64_t> kouho_len,
                                               const CustomTensor<float> japa_mask1,
                                               const CustomTensor<float> japa_mask2,
                                               const CustomTensor<float> hira_mask1,
                                               const CustomTensor<float> hira_mask2,
                                               const CustomTensor<int64_t> pre_info,
                                               const CustomTensor<int64_t> post_info,
                                               const CustomTensor<int64_t> segment
                                               );
    };
}  // namespace Ort