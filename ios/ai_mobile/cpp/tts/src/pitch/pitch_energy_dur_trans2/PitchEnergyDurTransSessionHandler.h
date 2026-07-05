#include <OrtSessionHandler.h>

namespace Ort
{
    class PitchEnergyDurTransSessionHandler : public OrtSessionHandler
    {
    public:
        using OrtSessionHandler::OrtSessionHandler;
        std::vector<DataOutputType> operator()(
            const CustomTensor<int64_t> japa, 
            const CustomTensor<int64_t> hira, 
            const CustomTensor<int64_t> hinshi,
            const CustomTensor<int64_t> dict_pitch,
            const CustomTensor<int64_t> acc_pitch,
            const CustomTensor<float> pitch_prob,
            const CustomTensor<float> energy_prob,
            const CustomTensor<float> dur_prob);
    };
}  // namespace Ort