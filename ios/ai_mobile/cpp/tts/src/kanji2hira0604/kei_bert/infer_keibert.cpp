#include "infer_keibert.h"

std::vector<std::wstring> wstr_split(const std::wstring& text, const std::wstring& delimiter) {
    std::vector<std::wstring> result;
    size_t start = 0;
    size_t end = text.find(delimiter);

    // Loop through the string, splitting at each delimiter occurrence
    while (end != std::wstring::npos) {
        result.push_back(text.substr(start, end - start));
        start = end + delimiter.length();
        end = text.find(delimiter, start);
    }

    // Add the last segment of the string to the result
    result.push_back(text.substr(start));

    return result;
}

std::pair<std::vector<int64_t>, std::vector<int64_t>> make_info_array(
    const weight_D_type& weight_d, 
    const std::wstring& text, 
    const total_D_type* user_D = nullptr, 
    int max_kei = 50, 
    int info_max_num = 16, 
    float user_D_weight = 1.0) {

    std::vector<int64_t> pre_info(text.size(), 1);
    std::vector<int64_t> post_info(text.size(), 1);
    int leng = text.size();
    
    for (int i = 0; i < leng; i++) {
        for (int j = i + 1; j < std::min(leng + 1, i + 1 + max_kei); j++) {
            std::wstring parts = text.substr(i, j - i);
            
            auto weight_d_it = weight_d.find(parts);
            if (weight_d_it != weight_d.end()) {
                float w = weight_d_it->second;
                pre_info[i] += int64_t(std::round(1 + w));
                post_info[j - 1] += int64_t(std::round(1 + w));
            }
            
            if (user_D != nullptr) {
                auto user_D_it = user_D->find(parts);
                if (user_D_it != user_D->end()) {
                    //print("found user_D word",wstr_to_utf8(parts));
                    pre_info[i] += int64_t(std::round(1 + user_D_weight));
                    post_info[j - 1] += int64_t(std::round(1 + user_D_weight));
                }
            }
        }
    }

    clamp_vec(pre_info, int64_t(0), int64_t(info_max_num));
    clamp_vec(post_info, int64_t(0), int64_t(info_max_num));
    
    return { pre_info, post_info };
}

InferKeiBERT::InferKeiBERT(std::shared_ptr<Dicts> dicts_, json hp_, AlphaToYomi* alphaToYomi_, const std::string& device)
    :dicts(dicts_)
    ,device(device), alphaToYomi(alphaToYomi_) {
    // Load models
    //print("InferKeiBERT constructor called");

    hp = hp_;
    src_vocab_size = dicts->japa_D.size();
    trg_vocab_size = dicts->hinshi_D.size();
    pad_idx = (int64_t)dicts->japa_D[L"<PAD>"];
    info_max_num = (int64_t)hp_["info_max_num"];

    auto test = alphaToYomi->alpha2yomi(L"appleXXXXTESTTime");
    //print("alpha2yomi test:",wstr_to_utf8(test));

    auto test2 = jaconv::hira2kata(L"きょうはいい天気");
    //print("jaconv test :",wstr_to_utf8(test2));
}

void InferKeiBERT::load_model(const std::string& ckpt_path, const std::string& device){
    //print("InferKeiBERT load_model called");
    model.reset(); // Clear the existing model if any
    model.reset(new Ort::KeiBERTSessionHandler(ckpt_path.c_str()));
    //print("Model loaded successfully");
}
std::vector<CustomTensor<int64_t>> InferKeiBERT::make_inputs(std::wstring text) {
    //print("make_inputs called");

    // Convert text to array using your dictionary
    std::vector<int64_t> text_array;
    for (const wchar_t& ja_ : text) {
        std::wstring ja_wstr(1, ja_);
        text_array.push_back((int64_t)accessDictInt(dicts->japa_D, ja_wstr));
    }

    // Assuming CustomTensor can be constructed with data, shape, and optionally, device
    CustomTensor<int64_t> src_tensor(text_array, {1, static_cast<int64_t>(text_array.size())});

    // Generate pre and post information arrays
    auto start_keibert_make_info = std::chrono::system_clock::now();
    auto infos = make_info_array(dicts->weight_D, text, &dicts->user_D);
    auto end_keibert_make_info = std::chrono::system_clock::now();
    double elapsed_keibert_make_info = std::chrono::duration_cast<std::chrono::milliseconds>(end_keibert_make_info-start_keibert_make_info).count(); //処理に要した時間をミリ秒に変換
    //print("elapsed keibert_make_info: ",elapsed_keibert_make_info);
    std::vector<int64_t> pre_info_array = infos.first;
    std::vector<int64_t> post_info_array = infos.second;

    CustomTensor<int64_t> pre_info_tensor(pre_info_array, {1, static_cast<int64_t>(pre_info_array.size())});
    CustomTensor<int64_t> post_info_tensor(post_info_array, {1, static_cast<int64_t>(post_info_array.size())});

    // Return a vector of CustomTensor objects
    std::vector<CustomTensor<int64_t>> inputs = {src_tensor, pre_info_tensor, post_info_tensor};
    return inputs;
}
// std::vector<torch::jit::IValue> InferKeiBERT::make_inputs(std::wstring text){
//     //print("make_inputs called");
//     //std::vector<int64_t> text_array = text2array(text,dicts->japa_D);

//     std::vector<int64_t> text_array;
//     for (const wchar_t& ja_ : text) {
//         std::wstring ja_wstr(1,ja_);
//         text_array.push_back((int64_t)accessDictInt(dicts->japa_D, wstr_to_utf8(ja_wstr)));
//     }

//     torch::Tensor src_tensor = torch::from_blob(text_array.data(), {1, static_cast<long>(text_array.size())}, torch::kLong).clone().to(device);
//     // //print("text_array size: ",text_array.size());
//     // //print("src_tensor : ",src_tensor);
//     auto infos = make_info_array(dicts->weight_D,text);
//     std::vector<int64_t> pre_info_array = infos.first;
//     std::vector<int64_t> post_info_array = infos.second;
//     // //print("pre_info_array",pre_info_array.size());
//     // //print("post_info_array",post_info_array.size());
//     torch::Tensor pre_info_tensor = torch::from_blob(pre_info_array.data(), {1, static_cast<long>(pre_info_array.size())}, torch::kLong).clone().to(device);
//     torch::Tensor post_info_tensor = torch::from_blob(post_info_array.data(), {1, static_cast<long>(post_info_array.size())}, torch::kLong).clone().to(device);

//     // //print("src_tensor",src_tensor);
//     // //print("pre_info_tensor",pre_info_tensor);
//     // //print("post_info_tensor",post_info_tensor);
    
//     std::vector<torch::jit::IValue> inputs;
//     inputs.push_back(src_tensor);
//     inputs.push_back(pre_info_tensor);
//     inputs.push_back(post_info_tensor);
//     return inputs;
// }
//形態素BERT本体の実行関数
std::vector<int64_t> InferKeiBERT::inference(std::wstring text){
    auto start_keibert_make_inputs = std::chrono::system_clock::now();
    auto inputs = make_inputs(text);
    auto end_keibert_make_inputs = std::chrono::system_clock::now();
    double elapsed_keibert_make_inputs = std::chrono::duration_cast<std::chrono::milliseconds>(end_keibert_make_inputs-start_keibert_make_inputs).count(); //処理に要した時間をミリ秒に変換
    //print("elapsed keibert_make_inputs: ",elapsed_keibert_make_inputs);
    CustomTensor<int64_t> inputArray,preInfo,postInfo;
    inputArray = inputs[0];
    preInfo = inputs[1];
    postInfo = inputs[2];

    auto start_keibert_inference = std::chrono::system_clock::now();
    std::vector<CustomTensor<int64_t>> outputs = model->operator()(inputArray,preInfo,postInfo);
    auto end_keibert_inference = std::chrono::system_clock::now();
    double elapsed_keibert_inference = std::chrono::duration_cast<std::chrono::milliseconds>(end_keibert_inference-start_keibert_inference).count(); //処理に要した時間をミリ秒に変換
    //print("elapsed keibert_inference: ",elapsed_keibert_inference);
    std::vector<int64_t> pred_out;
    if (!outputs.empty()) {
        // Assuming the first output is what we need
        pred_out = outputs[0].m_data;  // Adjust based on actual output handling
    }
    // //print("inference done");
    // //print(outputs);
    //auto argmaxed = outputs.argmax(1).squeeze(0);
    //std::vector<int64_t> output = longTensorToVector(argmaxed);
    // //print("argmaxed",argmaxed);
    return pred_out;
}

//形態素解析のメイン関数
std::tuple<std::vector<std::wstring>, std::vector<std::wstring>, std::vector<std::wstring>> InferKeiBERT::kaiseki(std::wstring text){
    auto pred_indices = inference(text);
    auto processed = post_process(text,pred_indices);
    std::vector<std::wstring> japa_list = processed.first;
    std::vector<std::wstring> hinshi_list = processed.second;
    //print("inference done");
    std::tie(japa_list,hinshi_list) = hira_split(japa_list,hinshi_list);
    //print("hira_split done");
    std::tie(japa_list,hinshi_list) = renketsu(japa_list,hinshi_list);
    //print("renketsu done");
    std::vector<std::wstring> hira_list = search_hira(japa_list, dicts->total_D, &dicts->user_D);
    return std::make_tuple(japa_list,hira_list,hinshi_list);
}

std::pair<std::vector<std::wstring>, std::vector<std::wstring>> InferKeiBERT::post_process(const std::wstring& text, const std::vector<int64_t>& output) {
    std::unordered_set<std::wstring> skips = {L" "};
    std::wstring tmp;
    std::vector<std::wstring> wout_japa_list;
    std::vector<std::wstring> out_hinshi_list;
    bool first_ok = false;

    for (size_t i = 0; i < text.size(); i++) {
        wchar_t j = text[i];
        int64_t res = output[i];
        // //print("res:", res);
        // //print("j:", j);

        if (res == 1 || res == 0) {
            tmp += j;
        } 
        else {
            if (i == 0) {
                first_ok = true;
            }
            if (skips.find(tmp) == skips.end()) {
                wout_japa_list.push_back(tmp);
                std::wstring hinshi;
                for (const auto& el : dicts->hinshi_D) {
                    if (el.second == res) {
                        out_hinshi_list.push_back(el.first);
                        break; // Breaks after finding the first match, remove if you want to find all matches
                    }
                }
            }
            tmp.clear();
            tmp += j;
        }
    }

    if (!tmp.empty()) {
        wout_japa_list.push_back(tmp);
    }

    if (first_ok) {
        wout_japa_list.erase(wout_japa_list.begin());
    } else {
        out_hinshi_list.insert(out_hinshi_list.begin(), L"名詞");
    }

    std::vector<std::wstring> out_japa_list;
    for (const auto& wstr : wout_japa_list) {
        out_japa_list.push_back(wstr);
    }

    // for (auto ja : out_japa_list){
    //     //print("ja:",wstr_to_utf8(ja));
    // }
    // for (auto hin : out_hinshi_list){
    //     //print("hin:",wstr_to_utf8(hin));
    // }
    return std::make_pair(out_japa_list, out_hinshi_list);
}

std::wstring InferKeiBERT::get_hinshi_by_inference(const std::wstring& ja) {
    // Append a period to the input text for inference
    std::wstring input_text = ja + L"。";

    // Perform inference on the modified text
    auto output = inference(input_text);

    // Process the output to get Japanese text and their corresponding parts of speech
    auto processed = post_process(input_text, output);
    auto out_japa = processed.first; // This variable might not be used in this context
    auto out_hinshi = processed.second;

    // Determine the part of speech; default to "名詞" if none is found
    std::wstring this_hinshi = out_hinshi.empty() ? L"名詞" : out_hinshi[0];

    return this_hinshi;
}

std::vector<std::wstring> InferKeiBERT::split_by_pos(const std::wstring& ja, const std::vector<int>& pos_list) {
    std::vector<std::wstring> out_list;
    size_t pos_counter = 0;
    for (int pos : pos_list) {
        out_list.push_back(ja.substr(pos_counter, pos - pos_counter));
        pos_counter += pos;
    }
    if (pos_counter < ja.length()) {
        out_list.push_back(ja.substr(pos_counter));
    } else {
        // This else block might not be necessary because if pos_counter >= ja.length(),
        // adding ja.substr(pos_counter-1) would add an incorrect substring.
        // Thus, it's omitted to ensure correct behavior.
    }

    // Remove empty strings from out_list. In C++, it's often more efficient to use the erase-remove idiom.
    out_list.erase(std::remove(out_list.begin(), out_list.end(), L""), out_list.end());

    return out_list;
}

std::vector<std::wstring> InferKeiBERT::info_split(const std::wstring& ja) {
    ////print("info_split called",wstr_to_utf8(ja));
    if (ja.length() == 1) {
        std::vector<std::wstring> result;
        result.push_back(ja);
        return result;
    }
    std::vector<int64_t> pre_info_array, post_info_array;
    std::tie(pre_info_array, post_info_array) = make_info_array(dicts->weight_D,ja,&dicts->user_D);
    ////print("pre_info_array",pre_info_array.size());
    // for (auto elem : pre_info_array){
    //     //print(elem);
    // }
    ////print("post_info_array",post_info_array.size());
    // for (auto elem : post_info_array){
    //     //print(elem);
    // }
    std::vector<int> pos_list;
    pos_list.push_back(std::max_element(pre_info_array.begin(), pre_info_array.end()) - pre_info_array.begin());
    pos_list.push_back(std::max_element(post_info_array.begin(), post_info_array.end()) - post_info_array.begin() + 1);
    ////print("pos_list",pos_list.size());
    // for (auto elem : pos_list){
    //     //print(elem);
    // }
    std::vector<std::wstring> out_list = split_by_pos(ja, pos_list);
    ////print("info_split end");
    ////print("out_list len:",out_list.size());
    return out_list;
}

std::pair<std::vector<std::wstring>, std::vector<std::wstring>> InferKeiBERT::hira_split(const std::vector<std::wstring>& japa_list, const std::vector<std::wstring>& hinshi_list) {
    //print("hira_split called");
    if (japa_list.empty() || japa_list.size() != hinshi_list.size()) {
        return {japa_list, hinshi_list};
    }

    std::vector<std::wstring> out_japa_list;
    std::vector<std::wstring> out_hinshi_list;

    for (size_t i = 0; i < japa_list.size(); ++i) {
        const std::wstring& ja = japa_list[i];
        const std::wstring& hin = hinshi_list[i];

        if (dicts->total_D.find(ja) == dicts->total_D.end() && 
        (&dicts->user_D == nullptr || dicts->user_D.find(ja) == dicts->user_D.end())){
            //print("not in", wstr_to_utf8(ja));
            std::wsmatch match;

            std::vector<std::wstring> num_parts;
            std::wsregex_iterator iter(ja.begin(), ja.end(), num_p);
            std::wsregex_iterator end;

            while (iter != end) {
                num_parts.push_back(iter->str());
                ++iter;
            }

            if (std::regex_match(ja, match, hira_p)) {
                //print("辞書なし　ひらだけ");
                auto tmp_japa_list = info_split(ja);
                std::vector<std::wstring> tmp_hinshi_list;
                for (const auto& tmp_ja : tmp_japa_list) {
                    auto this_hinshi = get_hinshi_by_inference(tmp_ja);
                    tmp_hinshi_list.push_back(this_hinshi);
                }
                out_japa_list.insert(out_japa_list.end(), tmp_japa_list.begin(), tmp_japa_list.end());
                out_hinshi_list.insert(out_hinshi_list.end(), tmp_hinshi_list.begin(), tmp_hinshi_list.end());
                continue;
            }

            else if (std::regex_match(ja, match, alpha_p)) {
                //print("アルファベットだけ");
                std::vector<std::wstring> jas = wstr_split(ja,L" ");
                for (const auto& elem : jas){
                    auto this_hinshi = get_hinshi_by_inference(elem);
                    out_japa_list.push_back(elem);
                    out_hinshi_list.push_back(this_hinshi);
                }
                continue;
            }

            else if (std::regex_match(ja, match, num_p) || std::regex_match(ja, match, num_and_mark_p)) {
                //print("辞書なし　数字だけ");
                auto this_hinshi = get_hinshi_by_inference(ja);
                out_japa_list.push_back(ja);
                out_hinshi_list.push_back(this_hinshi);
                continue;
            }

            // Handle kanji only case
            else if (std::regex_match(ja, match, kan_p)) {
                //print("辞書なし　漢だけ");
                auto tmp_japa_list = info_split(ja);
                std::vector<std::wstring> tmp_hinshi_list;
                for (const auto& tmp_ja : tmp_japa_list) {
                    auto this_hinshi = get_hinshi_by_inference(tmp_ja);
                    tmp_hinshi_list.push_back(this_hinshi);
                }
                out_japa_list.insert(out_japa_list.end(), tmp_japa_list.begin(), tmp_japa_list.end());
                out_hinshi_list.insert(out_hinshi_list.end(), tmp_hinshi_list.begin(), tmp_hinshi_list.end());
                continue;
            }

            else if (std::regex_match(ja, match, yomi_p)) {
                //print("yomiOK");
                auto this_hinshi = get_hinshi_by_inference(ja);
                out_japa_list.push_back(ja);
                out_hinshi_list.push_back(this_hinshi);
                continue;
            }

            else if (!num_parts.empty() && ja.substr(0, num_parts[0].length()) == num_parts[0] && dicts->total_D.find(ja.substr(num_parts[0].length()))!=dicts->total_D.end()) {
                ////std::wcout << L"数字＋登録済形態素" << std::endl;
                //print("数字＋登録済形態素");
                std::vector<std::wstring> tmp_japa_list = {ja.substr(0, num_parts[0].length()), ja.substr(num_parts[0].length())};
                
                std::vector<std::wstring> tmp_hinshi_list;
                for (const auto& tmp_ja : tmp_japa_list) {
                    std::wstring this_hinshi = get_hinshi_by_inference(tmp_ja);
                    tmp_hinshi_list.push_back(this_hinshi);
                }

                out_japa_list.insert(out_japa_list.end(), tmp_japa_list.begin(), tmp_japa_list.end());
                out_hinshi_list.insert(out_hinshi_list.end(), tmp_hinshi_list.begin(), tmp_hinshi_list.end());
                continue;
            }

            else if (ja.length() > 1 && std::regex_search(ja.substr(0, 1), hira_p) && dicts->total_D.find(ja.substr(1)) != dicts->total_D.end()) {
                //print("頭ひらがな＋登録済形態素ケース");
                ////std::wcout << L"tmp: [" << ja.substr(0, 1) << L", " << ja.substr(1) << L"]" << std::endl;
                std::vector<std::wstring> tmp_japa_list = {ja.substr(0, 1), ja.substr(1)};
                
                std::vector<std::wstring> tmp_hinshi_list;
                for (const auto& tmp_ja : tmp_japa_list) {
                    std::wstring this_hinshi = get_hinshi_by_inference(tmp_ja);
                    tmp_hinshi_list.push_back(this_hinshi);
                }

                out_japa_list.insert(out_japa_list.end(), tmp_japa_list.begin(), tmp_japa_list.end());
                out_hinshi_list.insert(out_hinshi_list.end(), tmp_hinshi_list.begin(), tmp_hinshi_list.end());
                continue;
            }

            else if (ja.length() > 1){
                //print("その他");

                if (dicts->total_D.find(ja.substr(ja.length() - 1)) != dicts->total_D.end() &&
                    dicts->total_D.find(ja.substr(0, ja.length() - 1)) != dicts->total_D.end()) {
                    //print("最後1文字とそれ以外にわけられるケース");
                    std::vector<std::wstring> tmp_japa_list = {ja.substr(0, ja.length() - 1), ja.substr(ja.length() - 1)};
                    // //std::wcout << L"tmp: ";
                    // for (const auto& wstr : tmp_japa_list) //std::wcout << wstr << L" ";
                    // //std::wcout << std::endl;

                    std::vector<std::wstring> tmp_hinshi_list;
                    for (const auto& tmp_ja : tmp_japa_list) {
                        std::wstring this_hinshi = get_hinshi_by_inference(tmp_ja);
                        tmp_hinshi_list.push_back(this_hinshi);
                    }

                    out_japa_list.insert(out_japa_list.end(), tmp_japa_list.begin(), tmp_japa_list.end());
                    out_hinshi_list.insert(out_hinshi_list.end(), tmp_hinshi_list.begin(), tmp_hinshi_list.end());
                    continue;
                } else if (dicts->total_D.find(ja.substr(0, 1)) != dicts->total_D.end() && 
                            dicts->total_D.find(ja.substr(1)) != dicts->total_D.end()) {
                    //print("頭1文字とそれ以外にわけられるケース");
                    std::vector<std::wstring> tmp_japa_list = {ja.substr(0, 1), ja.substr(1)};
                    // //std::wcout << L"tmp: ";
                    // for (const auto& wstr : tmp_japa_list) //std::wcout << wstr << L" ";
                    // //std::wcout << std::endl;

                    std::vector<std::wstring> tmp_hinshi_list;
                    for (const auto& tmp_ja : tmp_japa_list) {
                        std::wstring this_hinshi = get_hinshi_by_inference(tmp_ja);
                        tmp_hinshi_list.push_back(this_hinshi);
                    }

                    out_japa_list.insert(out_japa_list.end(), tmp_japa_list.begin(), tmp_japa_list.end());
                    out_hinshi_list.insert(out_hinshi_list.end(), tmp_hinshi_list.begin(), tmp_hinshi_list.end());
                    continue;
                }
                else{
                    //print("aaaaaaaaaaaaaaaa");
                    if (std::regex_match(ja, alpha_p)) {
                        //std::wcout << L"英単語スキップ" << std::endl;
                        out_japa_list.push_back(ja);
                        // Assuming `hin` is a predetermined or inferred part of speech for English words
                        std::wstring hin = L"名詞"; // Example placeholder, adjust as necessary
                        out_hinshi_list.push_back(hin);
                        continue;
                    }

                    // Process numeric and counter word combinations
                    std::wsmatch num_match;
                    if (std::regex_search(ja, num_match, num_p)) {
                        std::wstring num_parts_ = num_match.str(0);
                        if (ja.substr(0, num_parts_.length()) == num_parts_ && dicts->suusi_D.find(ja.substr(num_parts_.length())) != dicts->suusi_D.end()) {
                            std::wstring josuusi = ja.substr(num_parts_.length());
                            //std::wcout << L"数字＋助数詞! " << num_parts_ << L" " << josuusi << std::endl;
                            out_japa_list.push_back(num_parts_);
                            out_japa_list.push_back(josuusi);
                            out_hinshi_list.push_back(L"名詞");
                            out_hinshi_list.push_back(L"名詞");
                            continue;
                        }
                    }

                    //print("最終分割");
                    std::wstring ori_ja = ja; // Direct copy, no need for deepcopy for simple types like std::wstring
                    size_t tmp_len = 0;
                    std::vector<std::wstring> tmp_japa_list;

                    while (tmp_len < ori_ja.length()) {
                        for (size_t i = 0; i < ja.length()+1; ++i) { // Start from 1, omitting the continue
                            if (i == 0){continue;}

                            if (dicts->total_D.find(ja.substr(tmp_len)) != dicts->total_D.end() && ja.substr(tmp_len).length() > 0) {
                                tmp_japa_list.push_back(ja.substr(tmp_len));
                                tmp_len += tmp_japa_list.back().length();
                                continue;
                            }

                            if (dicts->total_D.find(ja.substr(tmp_len, ja.length() - i + tmp_len - tmp_len)) != dicts->total_D.end() && ja.substr(tmp_len, ja.length() - i + tmp_len - tmp_len).length() > 0) {
                                // Uncomment for debugging
                                // //std::wcout << L"tmp_len: " << tmp_len << std::endl;
                                // //std::wcout << L"tmp_ja: " << ja.substr(tmp_len, ja.length() - i + tmp_len - tmp_len) << std::endl;
                                
                                tmp_japa_list.push_back(ja.substr(tmp_len, ja.length() - i + tmp_len - tmp_len));
                                tmp_len += tmp_japa_list.back().length();
                                continue;
                            }

                            if (ja.substr(tmp_len, ja.length() - i + tmp_len - tmp_len).length() == 0) {
                                // Uncomment for debugging
                                // //std::wcout << L"kyousei" << std::endl;
                                if (ja.substr(tmp_len, 2).length() > 0) {
                                    tmp_japa_list.push_back(ja.substr(tmp_len, 1));
                                    tmp_len += 1;
                                }
                            }
                            // if (dicts->total_D.find(ja.substr(tmp_len)) != dicts->total_D.end() && !ja.substr(tmp_len).empty()) {
                            //     tmp_japa_list.push_back(ja.substr(tmp_len));
                            //     tmp_len += tmp_japa_list.back().length();
                            //     continue;
                            // }
                            // if (tmp_len + i <= ja.length() && dicts->total_D.find(ja.substr(tmp_len, ja.length() - tmp_len - i + tmp_len)) != dicts->total_D.end() && !ja.substr(tmp_len, ja.length() - tmp_len - i + tmp_len).empty()) {
                            //     tmp_japa_list.push_back(ja.substr(tmp_len, ja.length() - tmp_len - i + tmp_len));
                            //     tmp_len += tmp_japa_list.back().length();
                            //     continue;
                            // }
                            // if (ja.substr(tmp_len,-i).empty() && ja.substr(tmp_len, 2).length() > 0) {
                            //     tmp_japa_list.push_back(ja.substr(tmp_len, 1));
                            //     tmp_len += 1;
                            // }
                        }
                    }

                    std::vector<std::wstring> tmp_hinshi_list;
                    for (const auto& tmp_ja : tmp_japa_list) {
                        std::wstring this_hinshi = get_hinshi_by_inference(tmp_ja);
                        tmp_hinshi_list.push_back(this_hinshi);
                    }

                    out_japa_list.insert(out_japa_list.end(), tmp_japa_list.begin(), tmp_japa_list.end());
                    out_hinshi_list.insert(out_hinshi_list.end(), tmp_hinshi_list.begin(), tmp_hinshi_list.end());
                }
            }

            // else if (std::regex_search(ja, hira_p)) {
            //     if (std::regex_search(ja, kan_p) || std::regex_search(ja, kata_p)) {
            //         // Split based on Hiragana, considering Kanji or Katakana presence
            //         std::vector<std::wstring> tmp_japa_list;
            //         std::wstring tmp = L"";
            //         bool prev_hira = false;
            //         for (wchar_t j : ja) {
            //             if (std::regex_match(std::wstring(1, j), hira_p)) {
            //                 if (!prev_hira && !tmp.empty()) {
            //                     tmp_japa_list.push_back(tmp);
            //                     tmp.clear();
            //                 }
            //                 tmp += j;
            //                 prev_hira = true;
            //             } else {
            //                 if (prev_hira && !tmp.empty()) {
            //                     tmp_japa_list.push_back(tmp);
            //                     tmp.clear();
            //                 }
            //                 tmp += j;
            //                 prev_hira = false;
            //             }
            //         }
            //         if (!tmp.empty()) {
            //             tmp_japa_list.push_back(tmp);
            //         }
            //         if (!tmp_japa_list.empty() && tmp_japa_list[0].empty()) {
            //             tmp_japa_list.erase(tmp_japa_list.begin());
            //         }

            //         std::vector<std::wstring> tmp_hinshi_list;
            //         for (const auto& tmp_ja : tmp_japa_list) {
            //             std::wstring this_hinshi = get_hinshi_by_inference(tmp_ja);
            //             tmp_hinshi_list.push_back(this_hinshi);
            //         }
            //         out_japa_list.insert(out_japa_list.end(), tmp_japa_list.begin(), tmp_japa_list.end());
            //         out_hinshi_list.insert(out_hinshi_list.end(), tmp_hinshi_list.begin(), tmp_hinshi_list.end());
            //     }
            // }
            else{
                //print("bbbbbbbbbbbbbbbbbbbbbbbb");
            }
            // Additional cases as necessary based on Python code logic
            // ...
        }
        else {
            // If the text is found in the dictionary, just add it to the output lists
            out_japa_list.push_back(ja);
            out_hinshi_list.push_back(hin);
        }
    }

    return {out_japa_list, out_hinshi_list};
}

std::pair<std::vector<std::wstring>, std::vector<std::wstring>> InferKeiBERT::renketsu(const std::vector<std::wstring>& japa_list, const std::vector<std::wstring>& hinshi_list, int search_size) {
    //std::wcout << L"renketsu called" << std::endl;
    if (japa_list.empty() || japa_list.size() != hinshi_list.size()) {
        return {japa_list, hinshi_list};
    }

    bool prereplaced = false;
    std::vector<std::wstring> out_japa_list = {japa_list.front()};
    std::vector<std::wstring> out_hinshi_list = {hinshi_list.front()};

    for (size_t i = 1; i < japa_list.size(); ++i) {
        size_t max_length = 1;
        std::wstring best_word = japa_list[i];  // 初期値は現在の単語
        std::wstring best_hinshi = hinshi_list[i];  // 初期値は現在の品詞

        // search_size を考慮して連結文字列を生成し、最大長の連結を探す
        for (size_t size = 2; size <= search_size; ++size) {
            if (i + size - 1 < japa_list.size()) {
                std::wstring word_candidate = japa_list[i - 1];
                for (size_t j = i; j < i + size - 1; ++j) {
                    word_candidate += japa_list[j];
                }

                // ユーザー辞書を優先して確認
                if (&dicts->user_D != nullptr && !dicts->user_D.empty() && dicts->user_D.find(word_candidate) != dicts->user_D.end() && !prereplaced) {
                    best_word = word_candidate;
                    best_hinshi = get_hinshi_by_inference(word_candidate);
                    max_length = size;
                    prereplaced = true;
                }

                // ユーザー辞書以外での確認
                else if (std::regex_search(word_candidate, kan_p) && dicts->total_D.find(word_candidate) != dicts->total_D.end() && !prereplaced) {
                    best_word = word_candidate;
                    best_hinshi = get_hinshi_by_inference(word_candidate);
                    max_length = size;
                    prereplaced = true;
                }
            }
        }

        // 最長の連結をリストに反映
        if (max_length > 1) {
            out_japa_list.back() = best_word;
            out_hinshi_list.back() = best_hinshi;
            i += max_length - 2;  // 連結された分だけインデックスを進める
        } else {
            out_japa_list.push_back(japa_list[i]);
            out_hinshi_list.push_back(hinshi_list[i]);
            prereplaced = false;
        }
    }

    return {out_japa_list, out_hinshi_list};
}

// std::pair<std::vector<std::wstring>, std::vector<std::wstring>> InferKeiBERT::renketsu(const std::vector<std::wstring>& japa_list, const std::vector<std::wstring>& hinshi_list) {
//     //print("renketsu called");
//     if (japa_list.empty() || japa_list.size() != hinshi_list.size()) {
//         return {japa_list, hinshi_list};
//     }

//     bool prereplaced = false;
//     std::vector<std::wstring> out_japa_list = {japa_list.front()};
//     std::vector<std::wstring> out_hinshi_list = {hinshi_list.front()};

//     for (size_t i = 1; i < japa_list.size(); ++i) {
//         if (dicts->kouho_D.find(japa_list[i - 1]) == dicts->kouho_D.end()) {
//             std::wstring word = japa_list[i - 1] + japa_list[i];
//             if (std::regex_search(word, kan_p)) {
//                 if (dicts->total_D.find(word) != dicts->total_D.end() && !prereplaced) {
//                     out_japa_list.back() = word;
//                     auto output = inference(word + L"。");
//                     auto processed = post_process(word + L"。", output);
//                     std::wstring this_hinshi = !processed.second.empty() ? processed.second.front() : L"名詞";
//                     out_hinshi_list.back() = this_hinshi;
//                     prereplaced = true;
//                     continue;
//                 }
//             }
//         }

//         out_japa_list.push_back(japa_list[i]);
//         out_hinshi_list.push_back(hinshi_list[i]);
//         prereplaced = false;
//     }

//     return {out_japa_list, out_hinshi_list};
// }

// std::pair<std::vector<std::wstring>, std::vector<std::wstring>> InferKeiBERT::hira_split(const std::vector<std::wstring>& japa_list, const std::vector<std::wstring>& hinshi_list) {
//     std::vector<std::wstring> out_japa_list;
//     std::vector<std::wstring> out_hinshi_list;

//     if (japa_list.empty() || japa_list.size() != hinshi_list.size()) {
//         return std::make_pair(japa_list,hinshi_list);
//     }

//    for (size_t i = 0; i < japa_list.size(); ++i) {
//         const std::wstring& ja = japa_list[i];
//         const std::wstring& hin = hinshi_list[i];

//         std::string ja_utf8 = wstr_to_utf8(ja);

//         if (dicts->total_D.find(ja_utf8) == dicts->total_D.end()){
//             //print("not in",wstr_to_utf8(ja));

//             std::vector<std::wstring> num_parts;
//             std::wsregex_iterator iter(ja.begin(), ja.end(), num_p);
//             std::wsregex_iterator end;

//             while (iter != end) {
//                 num_parts.push_back(iter->str());
//                 ++iter;
//             }
            
//             if (std::regex_match(ja, hira_p)) {
//                 // Handle case where ja contains only hiragana characters
//                 std::vector<std::wstring> tmp_japa_list = this->info_split(ja);
//                 std::vector<std::wstring> tmp_hinshi_list;

//                 for (const std::wstring& tmp_ja : tmp_japa_list) {
//                     std::wstring this_hinshi = get_hinshi_by_inference(tmp_ja);
//                     tmp_hinshi_list.push_back(this_hinshi);
//                 }

//                 out_japa_list.insert(out_japa_list.end(), tmp_japa_list.begin(), tmp_japa_list.end());
//                 out_hinshi_list.insert(out_hinshi_list.end(), tmp_hinshi_list.begin(), tmp_hinshi_list.end());

//             }

//         }
//    }
//    return std::make_pair(out_japa_list,out_hinshi_list);
// }

// void splitNumberAndMorpheme(const std::wstring& ja, std::vector<std::wstring>& out_japa_list, std::vector<std::wstring>& out_hinshi_list) {
//     std::wregex num_pattern(L"[0-9]+"); // Adjust regex as needed to match your number pattern
//     std::wsmatch num_parts;

//     if (std::regex_search(ja, num_parts, num_pattern)) {
//         // Assuming num_parts[0] contains the matched number part
//         std::wstring number_part = num_parts[0].str();
//         std::wstring morpheme_part = ja.substr(number_part.length());

//         if (isInTotalDict(morpheme_part)) {
//             //std::wcout << L"数字＋登録済形態素" << std::endl;

//             // Split ja into number and morpheme
//             std::vector<std::wstring> tmp_japa_list = {number_part, morpheme_part};
//             std::vector<std::wstring> tmp_hinshi_list;

//             for (const auto& tmp_ja : tmp_japa_list) {
//                 std::wstring this_hinshi = getHinshiByInference(tmp_ja);
//                 tmp_hinshi_list.push_back(this_hinshi);
//             }

//             // Append the split parts and their hinshi to the output lists
//             out_japa_list.insert(out_japa_list.end(), tmp_japa_list.begin(), tmp_japa_list.end());
//             out_hinshi_list.insert(out_hinshi_list.end(), tmp_hinshi_list.begin(), tmp_hinshi_list.end());
//         }
//     }
// }
std::vector<std::wstring> InferKeiBERT::search_hira(const std::vector<std::wstring>& japa_list, const total_D_type& total_D, const total_D_type* user_D, bool prior_user_dict) {
    std::vector<std::wstring> out_hira_list;
    //print("search_hira called");

    for (const auto& ja : japa_list) {
        std::wstring hira;
        const std::string ja_str = wstr_to_utf8(ja);
        if (total_D.find(ja) != total_D.end()) {
            //print("contains!!",ja_str);
            // const auto& hira_infos = total_D[ja];
            auto it = total_D.find(ja);
            const auto& hira_infos = it->second;
            //print("hira_infos get");
            if (hira_infos.size() == 0) {
                hira = L"▁";
            } else {
                // hira = L"▁";
                hira = std::get<0>(hira_infos[0]);
                // for (const auto& [k, v] : hira_infos.items()) {
                //     //v[3] で先頭（最優先順位）の要素を取得
                //     //print("loop1");
                //     if (v[3].get<int64_t>() == 0) {
                //         hira = utf8_to_wstr(k);
                //         break;
                //     }
                // }
            }
            if (hira == L"▁") {
                if (std::regex_match(ja, yomi_p)) {
                    hira = jaconv::hira2kata(ja);
                } else if (std::regex_match(ja, alpha_p)) {
                    hira = alphaToYomi->alpha2yomi(ja);
                } else {
                    hira = L"▁";
                }
            }
        } else {
            // //print("not contains!!");
            if (std::regex_match(ja, yomi_p)) {
                hira = jaconv::hira2kata(ja);
            } else if (std::regex_match(ja, alpha_p)) {
                hira = alphaToYomi->alpha2yomi(ja);
            } else {
                hira = L"▁";
            }
        }

        if (user_D != nullptr && user_D->find(ja) != user_D->end()) {
            //const auto& hira_infos = user_D[ja];
            auto it = user_D->find(ja);
            const auto& hira_infos = it->second;
            std::wstring hira_user;
            if (hira_infos.size() == 0) {
                hira_user = L"▁";
            } else {
                hira_user = std::get<0>(hira_infos[0]);
                // hira_user = L"▁";
                // for (const auto& [k, v] : hira_infos.items()) {
                //     //print("loop2");
                //     //v[3] で先頭（最優先順位）の要素を取得
                //     if (v[3].get<int64_t>() == 0) {
                //         hira_user = utf8_to_wstr(k);
                //         break;
                //     }
                // }

                if (hira_user == L"▁") {
                    if (std::regex_match(ja, yomi_p)) {
                        hira_user = jaconv::hira2kata(ja);
                    } else if (std::regex_match(ja, alpha_p)) {
                        hira_user = alphaToYomi->alpha2yomi(ja);
                    } else {
                        hira_user = L"▁";
                    }
                }

                if (hira_user != L"▁" && prior_user_dict) {
                    hira = hira_user;
                }
            }
        }

        out_hira_list.push_back(hira);
    }

    return out_hira_list;
}