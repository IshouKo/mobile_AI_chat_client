#include <OrtSessionHandler.h>

namespace Ort
{
    class KeiBERTSessionHandler : public OrtSessionHandler
    {
    public:
        using OrtSessionHandler::OrtSessionHandler;
        std::vector<CustomTensor<int64_t>> operator()(const CustomTensor<int64_t> inputArray, 
                                               const CustomTensor<int64_t> preInfo, 
                                               const CustomTensor<int64_t> postInfo);
    };
}  // namespace Ort