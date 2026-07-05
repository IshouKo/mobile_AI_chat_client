#include <OrtSessionHandler.h>

namespace Ort
{
    class MBiSTFTSessionHandler : public OrtSessionHandler
    {
    public:
        using OrtSessionHandler::OrtSessionHandler;
        std::vector<DataOutputType> operator()(
            const CustomTensor<int64_t> input,  
            const CustomTensor<float> ped,
            const CustomTensor<int64_t> input_lengths,
            const CustomTensor<float> scales,
            const CustomTensor<int64_t> sid);
    };

    // class MBiSTFTWithBaseSessionHandler : public OrtSessionHandler
    // {
    // public:
    //     using OrtSessionHandler::OrtSessionHandler;
    //     std::vector<DataOutputType> operator()(
    //         const CustomTensor<int64_t> input,  
    //         const CustomTensor<float> base_pitch,
    //         const CustomTensor<float> base_dur,
    //         const CustomTensor<float> base_energy,
    //         const CustomTensor<float> pace,
    //         const CustomTensor<int64_t> speaker);
    // };
}  // namespace Ort