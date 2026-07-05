#include "synthesizer_tamura.h"

template <typename T>
void outputToFileA(const std::string& path, T* array, const std::vector<int64_t>& shape) {
    // Ensure the type is either float or int64_t
    static_assert(std::is_same<T, float>::value || std::is_same<T, int64_t>::value,
                  "outputToFile only supports float or int64_t arrays.");

    // Calculate the total size of the array
    auto size = std::accumulate(shape.begin(), shape.end(), 1LL, std::multiplies<int64_t>());

    // Open the file in binary mode
    std::ofstream out(path, std::ios::out | std::ios::binary);
    if (!out.is_open()) {
        throw std::runtime_error("Failed to open file: " + path);
    }

    // Write the array to the file
    out.write(reinterpret_cast<const char*>(array), sizeof(T) * size);
    
    // Close the file
    out.close();
}

Synthesizer::Synthesizer(const json& hp, const std::string& device, std::shared_ptr<Dicts> dicts)
    : hp(hp)
    , device(device)
    , gen(std::random_device()())
    , dis(0, 1){

    // Initialize keitaiso, pitch, tts, and vocoder modes from JSON
    print("Synthesizer init called");

    if (!hp.is_null()) {
        if (hp.contains("keitaiso_mode")) {
            keitaiso_mode = hp["keitaiso_mode"].get<std::string>();
        }
        if (hp.contains("pitch_mode")) {
            pitch_mode = hp["pitch_mode"].get<std::string>();
        }
        if (hp.contains("tts_mode")) {
            tts_mode = hp["tts_mode"].get<std::string>();
        }
        if (hp.contains("vocoder_mode")) {
            vocoder_mode = hp["vocoder_mode"].get<std::string>();
        }
    } else {
        // Handle case where JSON object is null
        std::cerr << "JSON object is null" << std::endl;
    }

    print("start dict loading");
    this->dicts = std::make_shared<Dicts>(hp["dict"]);


    // Initialize processText_
    processText_ = std::make_shared<ProcessText>(this->dicts, hp);

    // Initialize pitchTrans_ if required
    if (pitch_mode == "pitch_trans") {
        pitchTrans_ = std::make_shared<InferPitchTransformer>(this->device);
    }
    else if (pitch_mode == "pitch_energy_dur_trans2") {
        pitchTrans_ = std::make_shared<InferPitchEnergyDurTransformer>(this->device);
    }
    else if (pitch_mode == "KeiPEDTransformer") {
        pitchTrans_ = std::make_shared<InferKeiPEDTransformer>(this->dicts, hp["KeiPEDTransformer"], this->device);
    }

    // Initialize tts_ if required
    // if (tts_mode == "ttsfast") {
    //     tts_ = std::make_shared<InferTTSFast>(this->device);
    // }
    // else if (tts_mode == "ttsfast_with_base") {
    //     tts_ = std::make_shared<InferTTSFastWithBase>(this->device);
    // }
    tts_ = std::make_shared<InferMBiSTFT>(this->device);
    // =======load prob data=========
    std::string tamura_prob_path = hp["pitch_energy_dur_trans2"]["prob_data_path"].get<std::string>();
    tamura_probs = readProbList(tamura_prob_path);

    std::cout << "Synthesizer initialized successfully" << std::endl;


}

void Synthesizer::reinit(const json& hp) {
    // Implementation of reinit method
}

void Synthesizer::load_model(const std::string& new_device) {
    print("synthesizer load_model called");
    // Update the device if a new one is provided
    if (!new_device.empty()) {
        this->device = new_device;
    }

    // Load keitaiso model
    if (keitaiso_mode == "keibert"){
        processText_->kanji2hiraer->load_model(hp["kei_bert"]["checkpoint_path"].get<std::string>(),
                                            hp["yomi_bert"]["checkpoint_path"].get<std::string>(), this->device);
    }
    else if (keitaiso_mode == "keiyomi"){
        processText_->kanji2hiraer->load_model(hp["keiyomi_bert"]["checkpoint_path"].get<std::string>(),"", this->device);
    }

    // Load pitch model
    std::visit([&](auto&& trans) {
        using T = std::decay_t<decltype(trans)>;

        if constexpr (std::is_same_v<T, std::shared_ptr<InferPitchTransformer>>) {
            trans->load_model(hp["pitch_trans"]["checkpoint_path"].get<std::string>(), this->device);
        } else if constexpr (std::is_same_v<T, std::shared_ptr<InferPitchEnergyDurTransformer>>) {
            trans->load_model(hp["pitch_energy_dur_trans2"]["checkpoint_path"].get<std::string>(), this->device);
        } else if constexpr (std::is_same_v<T, std::shared_ptr<InferKeiPEDTransformer>>) {
            trans->load_model(hp["KeiPEDTransformer"]["checkpoint_path"].get<std::string>(), this->device);
        }
    }, pitchTrans_);

    // Load TTS model
    // if (tts_mode == "ttsfast") {
    //     tts_->load_model(hp["ttsfast"]["checkpoint_path"].get<std::string>(), this->device);
    // }
    // else if (tts_mode == "ttsfast_with_base") {
    //     tts_->load_model(hp["ttsfast_with_base"]["checkpoint_path"].get<std::string>(), this->device);
    // }
    tts_->load_model(hp["MBiSTFT"]["checkpoint_path"].get<std::string>(), this->device);

    // // Load vocoder model
    // if (vocoder_mode == "vocoderfast") {
    //     vocoder_->load_model(hp["vocoderfast"]["checkpoint_path"].get<std::string>(), this->device);
    // }
    // else if (vocoder_mode == "vocos") {
    //     vocoder_->load_model(hp["vocos"]["checkpoint_path"].get<std::string>(), this->device);
    // }

    std::cout << "All models loaded successfully on device: " << this->device << std::endl;
}

std::vector<float> Synthesizer::synthesize(std::wstring& text, std::optional<float> tempo){
    print("synthesize called");
    auto start_syn = std::chrono::system_clock::now();

    auto outputs = processText_->prepare_input(text);
    print("processText_ done");

    CustomTensor<int64_t> japa_array, hira_array, hinshi_array, pitch_array, acc_array, emo_array, segment;
    japa_array = std::get<0>(outputs);
    hira_array = std::get<1>(outputs);
    hinshi_array = std::get<2>(outputs);
    pitch_array = std::get<3>(outputs);
    acc_array = std::get<4>(outputs);
    emo_array = std::get<5>(outputs);
    segment = std::get<6>(outputs);

    std::vector<std::wstring> japa_list, hira_list, hinshi_list, roma_list;
    japa_list = std::get<7>(outputs);
    hira_list = std::get<8>(outputs);
    hinshi_list = std::get<9>(outputs);
    roma_list = std::get<10>(outputs);
    
    #ifdef __EMSCRIPTEN__
    // Log the three vectors to browser console
    WasmLogger::logVector("japa_list", japa_list);
    WasmLogger::logVector("hira_list", hira_list);
    WasmLogger::logVector("hinshi_list", hinshi_list);
    #endif
    std::wstring roma = join(roma_list,L"*");

    auto japa = japa_array.unsqueeze(0);
    auto yomi = hira_array.unsqueeze(0);
    auto hinshi = hinshi_array.unsqueeze(0);
    auto dict_pitch = pitch_array.unsqueeze(0);
    auto acc_pitch = acc_array.unsqueeze(0);
    print("tensor prepare done");

    float mean_pitch = hp["mean_pitch"];
    float std_pitch = hp["std_pitch"];
    int64_t speaker_id = hp["speaker_id"];
    float default_tempo = hp.value("tempo", 1.0f);
    // tempoが指定されていない、またはNaNの場合はdefault_tempoを使用
    float actual_tempo;
    if (!tempo.has_value() || std::isnan(tempo.value())) {
        actual_tempo = default_tempo;
    } else {
        actual_tempo = tempo.value();
    }
    //actual_tempo = actual_tempo * 1.2;
    print("speaker_id",speaker_id);
    //CustomTensor<float> std_pitch_tensor = create_pitch_tensor<float>(std_pitch, hira_array);
    //CustomTensor<float> mean_pitch_tensor = create_pitch_tensor<float>(mean_pitch, hira_array);
    std::vector<float> mean_pitch_vector(hira_array.size(), mean_pitch / 1000);
    std::vector<float> std_pitch_vector(hira_array.size(), std_pitch / 1000);
    CustomTensor<float> mean_pitch_tensor(mean_pitch_vector,{1,1,static_cast<int64_t>(mean_pitch_vector.size())});
    CustomTensor<float> std_pitch_tensor(std_pitch_vector,{1,1,static_cast<int64_t>(std_pitch_vector.size())});
    // torch::Tensor std_pitch_tensor = torch::tensor({std_pitch / 1000}, torch::dtype(torch::kFloat32))
    //                                 .unsqueeze(1).repeat({1, hira_array.size(-1)}).unsqueeze(0)
    //                                 .to(torch::Device("cpu"));  // Assuming 'device' is the target device
    // torch::Tensor mean_pitch_tensor = torch::tensor({mean_pitch / 1000}, torch::dtype(torch::kFloat32))
    //                                 .unsqueeze(1).repeat({1, hira_array.size(-1)}).unsqueeze(0)
    //                                 .to(torch::Device("cpu"));  // Assuming 'device' is the target device
    // std::vector<float> pitch_prob = {
    //     0.0f, 0.0f, 0.03773585f, 0.09433962f, 0.24528302f,
    //     0.16981132f, 0.21383648f, 0.05031447f, 0.05660377f, 0.05660377f,
    //     0.04402516f, 0.02515723f, 0.00628931f, 0.0f, 0.0f,
    //     0.0f, 0.0f, 0.0f
    // };

    // std::vector<float> energy_prob = {
    //     0.37106918f, 0.22012579f, 0.06918239f, 0.06289308f, 0.04402516f,
    //     0.03144654f, 0.20125786f
    // };

    // std::vector<float> dur_prob = {
    //     0.28301887f, 0.45283019f, 0.10062893f, 0.06289308f, 0.01886792f,
    //     0.02515723f, 0.01257862f, 0.03144654f, 0.01257862f, 0.0f,
    //     0.0f, 0.0f, 0.0f
    // };
    CustomTensor<float> pitch_prob_tensor(pitch_prob,{1,static_cast<int64_t>(pitch_prob.size())});
    CustomTensor<float> energy_prob_tensor(energy_prob,{1,static_cast<int64_t>(energy_prob.size())});
    CustomTensor<float> dur_prob_tensor(dur_prob,{1,static_cast<int64_t>(dur_prob.size())});
    // print("pitch_prob",pitch_prob_tensor.m_data[0],pitch_prob_tensor.m_data[1],pitch_prob_tensor.m_data[2],pitch_prob_tensor.m_data[3],pitch_prob_tensor.m_data[4]);
    // print("energy_prob",energy_prob_tensor.m_data[0],energy_prob_tensor.m_data[1],energy_prob_tensor.m_data[2],energy_prob_tensor.m_data[3],energy_prob_tensor.m_data[4]);
    //print("dur_prob",dur_prob_tensor.m_data[0],dur_prob_tensor.m_data[1],dur_prob_tensor.m_data[2],dur_prob_tensor.m_data[3],dur_prob_tensor.m_data[4]);
    auto start_pitch_trans = std::chrono::system_clock::now();
    CustomTensor<float> pred_pitch;
    CustomTensor<float> pred_energy;
    CustomTensor<float> pred_dur;

    std::visit([&](auto&& trans) {
        using T = std::decay_t<decltype(trans)>;
        if constexpr (std::is_same_v<T, std::shared_ptr<InferPitchTransformer>>) {
            pred_pitch = trans->inference(
                japa, yomi, hinshi,
                dict_pitch, acc_pitch,
                mean_pitch_tensor, std_pitch_tensor
            );
            // pred_energy, pred_dur remain empty
        } else if constexpr (std::is_same_v<T, std::shared_ptr<InferPitchEnergyDurTransformer>>) {
            std::tie(pred_pitch, pred_energy, pred_dur) = trans->inference(
                japa, yomi, hinshi,
                dict_pitch, acc_pitch,
                pitch_prob_tensor, energy_prob_tensor, dur_prob_tensor
            );
        } else if constexpr (std::is_same_v<T, std::shared_ptr<InferKeiPEDTransformer>>) {
            std::tie(pred_pitch, pred_energy, pred_dur) = trans->inference(
                japa, yomi, hinshi,
                dict_pitch, acc_pitch,
                japa_list, roma_list
            );
        }
    }, pitchTrans_);

    // =======20250617_add masu pitch force fix=====
    pred_pitch = masu_pitch_fix(pred_pitch,roma);

    auto end_pitch_trans = std::chrono::system_clock::now();
    double elapsed_pitch_trans = std::chrono::duration_cast<std::chrono::milliseconds>(end_pitch_trans-start_pitch_trans).count(); //処理に要した時間をミリ秒に変換
    print("elapsed pitch_trans: ",elapsed_pitch_trans);

    // pred_pitch, pred_energy, pred_durをpedに統合
    std::vector<std::vector<float>> ped;
    for (size_t i = 0; i < pred_pitch.size(); i++) {
        ped.push_back({pred_pitch.m_data[i], pred_energy.m_data[i], pred_dur.m_data[i]});
    }
    auto start_tts = std::chrono::system_clock::now();
    // auto pred_mel = tts_->inference(yomi, pred_pitch, pred_energy, pred_dur, speaker_id, tempo);
    // auto end_tts = std::chrono::system_clock::now();
    // double elapsed_tts = std::chrono::duration_cast<std::chrono::milliseconds>(end_tts-start_tts).count(); //処理に要した時間をミリ秒に変換
    // print("elapsed tts: ",elapsed_tts);
    // //print("pred_mel",pred_mel.shape());

    // auto start_vocoder = std::chrono::system_clock::now();
    // auto pred_audio = vocoder_->inference(pred_mel);
    // ######################## old ############################
    // std::vector<float> scales = {0.667, 1.0, 0.8};
    // std::vector<int64_t> input_lengths = {static_cast<int64_t>(ped.size())};
    // std::vector<int64_t> sid = {speaker_id};

    // outputToFileA("pred_pitch.bin",pred_pitch.m_data.data(),pred_pitch.shape());
    // outputToFileA("pred_energy.bin",pred_energy.m_data.data(),pred_energy.shape());
    // outputToFileA("pred_dur.bin",pred_dur.m_data.data(),pred_dur.shape());
    // outputToFileA("yomi.bin",yomi.m_data.data(),yomi.shape());
    // auto audio = mb_istft_vits_->infer(yomi.m_data, ped, input_lengths, scales, sid);
    // ######################## old ############################
    auto pred_audio = tts_->inference(yomi, pred_pitch, pred_energy, pred_dur, speaker_id, 0.667, (float)1/actual_tempo);

    auto end_tts = std::chrono::system_clock::now();
    double elapsed_tts = std::chrono::duration_cast<std::chrono::milliseconds>(end_tts-start_tts).count(); //処理に要した時間をミリ秒に変換
    print("elapsed tts: ",elapsed_tts);
    
    auto end_syn = std::chrono::system_clock::now();
    double elapsed_syn = std::chrono::duration_cast<std::chrono::milliseconds>(end_syn-start_syn).count(); //処理に要した時間をミリ秒に変換
    print("elapsed Total: ",elapsed_syn);

    for (float& val : pred_audio.m_data) {
        val *= 0.6f;
    }
    return pred_audio.m_data;
    //return std::vector<float>(10);
}

void Synthesizer::set_tamura_prob(int tone, double speed) {
    print("set_tamura_prob called");

    if (tamura_probs.empty()) {
        std::cerr << "Tamura probs is empty. Please load the data first." << std::endl;
        return;
    }

    // std::vector<int> low_ids = {1534, 2443, 2205, 2100, 300, 2089, 379, 553};
    // std::vector<int> mid_ids = {696, 338, 743, 1631, 1922, 86, 582, 1381};
    // std::vector<int> high_ids = {66, 1978, 179};
    
    // std::uniform_int_distribution<> low_dist(0, low_ids.size() - 1);
    // std::uniform_int_distribution<> mid_dist(0, mid_ids.size() - 1);
    // std::uniform_int_distribution<> high_dist(0, high_ids.size() - 1);

    // int prob_idx;
    // double random_decision = 0.3;
    // if (tone == 0) {
    //     prob_idx = 29;
    //     if (decision(random_decision)) {
    //         prob_idx = low_ids[low_dist(gen)];
    //     }
    // } else if (tone == 1) {
    //     prob_idx = 24;
    //     if (decision(random_decision)) {
    //         prob_idx = mid_ids[mid_dist(gen)];
    //     }
    // } else if (tone == 2) {
    //     prob_idx = 159;
    //     if (decision(random_decision)) {
    //         prob_idx = high_ids[high_dist(gen)];
    //     }
    // }

    // std::cout << "prob_idx : " << prob_idx << std::endl;

    // if (prob_idx >= tamura_probs.size()) {
    //     std::cerr << "Probability index out of range." << std::endl;
    //     return;
    // }

    // Assuming tamura_probs is a vector of Records and contains the desired data
    int prob_idx = 0;
    Prob& prob_data = tamura_probs[prob_idx];
    pitch_prob = prob_data.pitch_prob;
    energy_prob = prob_data.energy_prob;
    dur_prob = prob_data.dur_prob;

    std::cout << "set prob!" << std::endl;
}

CustomTensor<float> Synthesizer::masu_pitch_fix(const CustomTensor<float>& pitch, const std::wstring& roma) {
    // pitch shape must be (1, 1, seq_len)
    const std::vector<int64_t>& shape = pitch.shape();
    if (shape.size() != 3 || shape[0] != 1 || shape[1] != 1) {
        throw std::invalid_argument("pitch must be of shape (1,1,seq_len)");
    }
    int64_t seq_len = shape[2];

    if (static_cast<int64_t>(roma.size()) != seq_len) {
        throw std::invalid_argument("roma and pitch must be the same length");
    }

    // 検索範囲（最後の7文字）
    int64_t start_pos = std::max(int64_t(0), seq_len - 7);
    std::wstring search_window = roma.substr(start_pos, 7);
    size_t last_masu_index = search_window.rfind(L"masu");

    if (last_masu_index == std::wstring::npos) {
        return pitch;  // "masu" が見つからなければそのまま返す
    }

    // グローバルインデックスを取得
    int64_t global_masu_start = seq_len - 7 + static_cast<int64_t>(last_masu_index);
    int64_t global_masu_end = global_masu_start + 4;  // "masu" は4文字

    if (global_masu_end > seq_len) {
        return pitch;  // 範囲外なら何もしない
    }

    // "masu" の前4文字の平均を計算
    int64_t pre_start = std::max(int64_t(0), global_masu_start - 4);
    int64_t pre_len = global_masu_start - pre_start;

    if (pre_len <= 0) {
        return pitch;  // 前に文字がない
    }

    float sum = 0.0f;
    for (int64_t i = pre_start; i < global_masu_start; ++i) {
        sum += pitch.m_data[i];  // shape=(1,1,seq_len) → フラットにアクセス
    }
    float mean_value = sum / static_cast<float>(pre_len);

    // ピッチを修正（クローンしてから）
    CustomTensor<float> new_pitch = pitch;  // データコピー
    print("mean_value change!!!!!!!!!!!!",mean_value);

    for (int64_t i = global_masu_start; i < global_masu_end; ++i) {
        new_pitch.m_data[i] = mean_value;
    }

    return new_pitch;
}

// Additional method implementations as needed