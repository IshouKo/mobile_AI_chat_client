#include "infer_keiyomi_bert.h"

// std::vector<std::wstring> wstr_split(const std::wstring& text, const std::wstring& delimiter) {
//     std::vector<std::wstring> result;
//     size_t start = 0;
//     size_t end = text.find(delimiter);

//     // Loop through the string, splitting at each delimiter occurrence
//     while (end != std::wstring::npos) {
//         result.push_back(text.substr(start, end - start));
//         start = end + delimiter.length();
//         end = text.find(delimiter, start);
//     }

//     // Add the last segment of the string to the result
//     result.push_back(text.substr(start));

//     return result;
// }

// Function to convert map to vector
std::vector<std::wstring> map_to_vector(const std::unordered_map<std::wstring, int>& hinshi_D) {
    // First, determine the size of the vector
    int max_index = -1;
    for (const auto& pair : hinshi_D) {
        if (pair.second > max_index) {
            max_index = pair.second;
        }
    }

    // Initialize the vector with empty wstrings, size is max_index + 1 (to account for zero-based index)
    std::vector<std::wstring> hinshi_D_list(max_index + 1);

    // Fill the vector with keys from the map based on their associated value as the index
    for (const auto& pair : hinshi_D) {
        if (pair.second >= 0 && pair.second <= max_index) {
            hinshi_D_list[pair.second] = pair.first;
        }
    }

    return hinshi_D_list;
}

std::pair<std::vector<float>, std::vector<float>> InferKeiYomiBERT::get_embed_mask(const std::wstring& kouho) {
    // //////print("get_embed_mask called");
    int this_len = kouho.size();
    // //////print("this_len",this_len);
    std::pair<std::vector<float>, std::vector<float>> mask;

    if (embed_mask_D.count(std::to_string(this_len)) > 0) {
        return embed_mask_D[std::to_string(this_len)];
    } else {
        std::vector<float> a(this_len);
        std::vector<float> b(this_len);

        // make linspace vector
        float step;
        if (this_len > 1){
            step = 1.0f / (this_len - 1);
        }
        else{
            step = 1.0f;
        }
        for (int i = 0; i < this_len; i++) {
            a[i] = 1.0f - i * step;
            b[(this_len-1)-i] = a[i];
        }

        mask = std::make_pair(a, b);
        embed_mask_D[std::to_string(this_len)] = mask;
        // for (int i=0; i<a.size(); i++){
        //     //////print("a:",a[i],"b:",b[i]);
        // }

        return mask;
    }
}

// std::tuple<std::vector<int64_t>, std::vector<int64_t>, std::vector<std::vector<std::pair<std::wstring, std::wstring>>>, int, int> make_info_array(
//     const weight_D_type& weight_d, 
//     const total_D_type& total_d, 
//     const std::wstring& text, 
//     int max_kei = 50, 
//     int info_max_num = 15) {

//     std::vector<std::vector<std::pair<std::wstring, std::wstring>>> kouho_list(text.size());
//     std::vector<int64_t> pre_info(text.size(), 1);
//     std::vector<int64_t> post_info(text.size(), 1);
//     int leng = text.size();
//     std::wstring max_kouho;
//     std::wstring max_kouho_yomi;
//     int max_kouho_len = 0;
//     int max_kouho_yomi_len = 0;

//     for (int i = 0; i < leng; ++i) {
//         for (int j = i + 1; j < std::min(leng + 1, i + 1 + max_kei); ++j) {
//             std::wstring parts = text.substr(i, j - i);
//             auto weight_d_it = weight_d.find(parts);
//             if (weight_d_it != weight_d.end()) {
//                 float w = weight_d_it->second;
//                 pre_info[i] += int64_t(std::round(1 + w));
//                 post_info[j - 1] += int64_t(std::round(1 + w));

//                 if (total_d.find(parts) != total_d.end()) {
//                     auto& entries = total_d.at(parts);
//                     for (auto& entry : entries) {
//                         std::wstring yomi = std::get<0>(entry);
//                         kouho_list[i].push_back(std::make_pair(parts, yomi));
//                         if (max_kouho_yomi_len < int(yomi.size())) {
//                             max_kouho_yomi_len = yomi.size();
//                             max_kouho_yomi = yomi;
//                         }
//                     }
//                 }

//                 if (max_kouho_len < int(parts.size())) {
//                     max_kouho_len = parts.size();
//                     max_kouho = parts;
//                 }
//             }
//         }
//     }

//     clamp_vec(pre_info, int64_t(0), int64_t(info_max_num));
//     clamp_vec(post_info, int64_t(0), int64_t(info_max_num));

//     return {pre_info, post_info, kouho_list, max_kouho_len, max_kouho_yomi_len};
// }
std::tuple<std::vector<int64_t>, std::vector<int64_t>, std::vector<std::vector<std::pair<std::wstring, std::wstring>>>, int, int> make_info_array(
    const weight_D_type& weight_d, 
    const total_D_type& total_d, 
    const std::wstring& text, 
    const total_D_type* user_d = nullptr, 
    int max_kei = 50, 
    int info_max_num = 15,
    float user_d_weight = 1.0) {
    //print("make_info_array called",wstr_to_utf8(text));

    std::vector<std::vector<std::pair<std::wstring, std::wstring>>> kouho_list(text.size());
    std::vector<int64_t> pre_info(text.size(), 1);
    std::vector<int64_t> post_info(text.size(), 1);
    int leng = text.size();
    std::wstring max_kouho;
    std::wstring max_kouho_yomi;
    int max_kouho_len = 0;
    int max_kouho_yomi_len = 0;

    for (int i = 0; i < leng; ++i) {
        for (int j = i + 1; j < std::min(leng + 1, i + 1 + max_kei); ++j) {
            std::wstring parts = text.substr(i, j - i);
            // Check in weight_d as before
            auto weight_d_it = weight_d.find(parts);
            if (weight_d_it != weight_d.end()) {
                float w = weight_d_it->second;
                pre_info[i] += int64_t(std::round(1 + w));
                post_info[j - 1] += int64_t(std::round(1 + w));

                if (total_d.find(parts) != total_d.end()) {
                    auto& entries = total_d.at(parts);
                    for (auto& entry : entries) {
                        std::wstring yomi = std::get<0>(entry);
                        kouho_list[i].push_back(std::make_pair(parts, yomi));
                        if (max_kouho_yomi_len < int(yomi.size())) {
                            max_kouho_yomi_len = yomi.size();
                            max_kouho_yomi = yomi;
                        }
                    }
                }

                if (max_kouho_len < int(parts.size())) {
                    max_kouho_len = parts.size();
                    max_kouho = parts;
                }
            }

            // Check in user_d if not null
            if (user_d != nullptr) {
                auto user_d_it = user_d->find(parts);
                if (user_d_it != user_d->end()) {
                    print("found user_word",wstr_to_utf8(parts));
                    float w = user_d_weight; // Use user_d_weight
                    pre_info[i] += int64_t(std::round(1 + w));
                    post_info[j - 1] += int64_t(std::round(1 + w));

                    auto& entries = user_d->at(parts);
                    for (auto& entry : entries) {
                        std::wstring yomi = std::get<0>(entry);
                        print("found user_word yomi:",wstr_to_utf8(yomi));
                        kouho_list[i].push_back(std::make_pair(parts, yomi));
                        if (max_kouho_yomi_len < int(yomi.size())) {
                            max_kouho_yomi_len = yomi.size();
                            max_kouho_yomi = yomi;
                        }
                    }

                    if (max_kouho_len < int(parts.size())) {
                        max_kouho_len = parts.size();
                        max_kouho = parts;
                    }
                }
            }
        }
    }

    clamp_vec(pre_info, int64_t(0), int64_t(info_max_num));
    clamp_vec(post_info, int64_t(0), int64_t(info_max_num));
    //print("make_info_array done");
    return {pre_info, post_info, kouho_list, max_kouho_len, max_kouho_yomi_len};
}

std::pair<std::vector<int64_t>, std::vector<int64_t>> make_info_array_keibert(
    const weight_D_type& weight_d, 
    const std::wstring& text, 
    const total_D_type* user_D = nullptr, 
    int max_kei = 50, 
    int info_max_num = 15, 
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

// Helper function to sort by the length of the first element in descending order
bool sort_by_first_element_length(const std::pair<std::wstring, std::wstring>& a, const std::pair<std::wstring, std::wstring>& b) {
    return a.first.length() > b.first.length();
}

std::vector<std::vector<std::pair<std::wstring, std::wstring>>> make_padded_kouho_list_infer(
    const std::vector<std::vector<std::pair<std::wstring, std::wstring>>>& kouho_list,
    int max_kouho_num = 16) {

    std::vector<std::vector<std::pair<std::wstring, std::wstring>>> outputs;

    for (const auto& this_kouhos : kouho_list) {
        std::vector<std::pair<std::wstring, std::wstring>> sorted_kouhos = this_kouhos;

        // Sort by the length of the first element in descending order
        std::sort(sorted_kouhos.begin(), sorted_kouhos.end(), sort_by_first_element_length);

        std::vector<std::pair<std::wstring, std::wstring>> selected_kouhos;
        if (sorted_kouhos.size() > static_cast<size_t>(max_kouho_num)) {
            // Select the top max_kouho_num candidates
            selected_kouhos.assign(sorted_kouhos.begin(), sorted_kouhos.begin() + max_kouho_num);
        } else if (sorted_kouhos.size() == static_cast<size_t>(max_kouho_num)) {
            // Use them as they are
            selected_kouhos = sorted_kouhos;
        } else {
            // Padding with {L"▁", L"▁"} if there are fewer than max_kouho_num candidates
            selected_kouhos = sorted_kouhos;
            selected_kouhos.insert(selected_kouhos.end(), max_kouho_num - sorted_kouhos.size(), {L"▁", L"▁"});
        }

        outputs.push_back(selected_kouhos);
    }

    return outputs;
}

InferKeiYomiBERT::InferKeiYomiBERT(std::shared_ptr<Dicts> dicts_, const json hp_, AlphaToYomi* alphaToYomi_, const std::string& device)
    : dicts(dicts_), hp(hp_), device(device), alphaToYomi(alphaToYomi_) {
    std::cout << "InferKeiYomiBERT constructor called" << std::endl;

    // Initialize member variables
    src_vocab_size = dicts->japa_D.size();
    hinshi_vocab_size = dicts->hinshi_D.size();
    kouho_japa_vocab_size = dicts->japa_D.size();
    kouho_hira_vocab_size = dicts->yomi_D.size();
    //////print("aaaaa");
    pad_idx = dicts->japa_D[L"<PAD>"];
    sos_index = dicts->japa_D[L"<SOS>"];
    eos_index = dicts->japa_D[L"<EOS>"];
    no_kouho_idx = dicts->japa_D[L"▁"];
    //////print("bbbbb");

    this->hinshi_D_list = map_to_vector(dicts->hinshi_D);
    ////////print("hinshi_D_list",wstr_to_utf8(hinshi_D_list[10]));

    limit_kouho_japa_len = hp["limit_kouho_japa_len"];
    limit_kouho_hira_len = hp["limit_kouho_hira_len"];
    no_ans_japa_idx = dicts->japa_D[L"<EOS>"];
    no_ans_hira_idx = dicts->yomi_D[L"<EOS>"];
    unknown_japa_idx = dicts->japa_D[L"<SOS>"];
    unknown_hira_idx = dicts->yomi_D[L"<SOS>"];
    no_kouho_japa_idx = dicts->japa_D[L"▁"];
    no_kouho_hira_idx = dicts->yomi_D[L"▁"];
    //////print("cccccc");

    kouho_dim = hp["kouho_dim"];
    kouho_max_num = kouho_dim - 3;  // Accounts for no answer index and padding
    info_dim = hp["info_dim"];
    info_max_num = hp["info_max_num"];
    info_kei_max_len = 50;

    // auto res = this->try_get_yomi(L"aeryhethrtjh");
    // //////print("try_get_yomi res : ",wstr_to_utf8(res));
}

void InferKeiYomiBERT::load_model(const std::string& ckpt_path, const std::string& device){
    //////print("InferKeiYomiBERT load_model called");
    model.reset(); // Clear the existing model if any
    model.reset(new Ort::KeiYomiBERTSessionHandler(ckpt_path.c_str()));
    //////print("Model loaded successfully");
}

//形態素解析のメイン関数
std::tuple<std::vector<std::wstring>, std::vector<std::wstring>, std::vector<std::wstring>>
InferKeiYomiBERT::kaiseki(const std::wstring& text) {
    print("kaiseki called",wstr_to_utf8(text));
    // Inference process to obtain initial japa, hira, and hinshi lists
    auto [japa_list, hira_list, hinshi_list] = inference(text);
    print("inference done");
    for (auto ja:japa_list){
        print("ja:",wstr_to_utf8(ja));
    }
    for (auto hi:hira_list){
        print("hi:",wstr_to_utf8(hi));
    }
    ////std::wcout << L"infer_out: " << vector_to_string(japa_list) << L", " << vector_to_string(hira_list) << std::endl;

    // Splitting process based on hira characters
    std::tie(japa_list, hira_list, hinshi_list) = hira_split_with_hira(japa_list, hira_list, hinshi_list);
    print("hira_split_with_hira done");
    for (auto ja:japa_list){
        print("ja:",wstr_to_utf8(ja));
    }
    for (auto hi:hira_list){
        print("hi:",wstr_to_utf8(hi));
    }
    ////std::wcout << L"hira_split: " << vector_to_string(japa_list) << L", " << vector_to_string(hira_list) << L", " << vector_to_string(hinshi_list) << std::endl;

    // Concatenation process if needed
    std::tie(japa_list, hira_list, hinshi_list) = renketsu_with_hira(japa_list, hira_list, hinshi_list);
    print("renketsu_with_hira done");
    for (auto ja:japa_list){
        print("ja:",wstr_to_utf8(ja));
    }
    for (auto hi:hira_list){
        print("hi:",wstr_to_utf8(hi));
    }
    //print("renketsu_with_hira done");
    ////std::wcout << L"renketsu: " << vector_to_string(japa_list) << L", " << vector_to_string(hira_list) << L", " << vector_to_string(hinshi_list) << std::endl;

    // Additional processing can be done here if needed
    std::tie(japa_list, hira_list, hinshi_list) = force_replace_with_user_dict(japa_list, hira_list, hinshi_list);

    return std::make_tuple(japa_list, hira_list, hinshi_list);
}

std::tuple<std::vector<std::wstring>, std::vector<std::wstring>, std::vector<std::wstring>> 
InferKeiYomiBERT::force_replace_with_user_dict(
    const std::vector<std::wstring>& japa_list,
    const std::vector<std::wstring>& hira_list, 
    const std::vector<std::wstring>& hinshi_list) {
    
    print("force_replace_with_user_dict called");
    
    // コピーを作成して変更可能にする
    std::vector<std::wstring> new_japa_list = japa_list;
    std::vector<std::wstring> new_hira_list = hira_list;
    std::vector<std::wstring> new_hinshi_list = hinshi_list;
    
    // user辞書が空の場合は処理しない
    if (dicts->user_D.empty()) {
        print("user_D is empty, skipping force_replace");
        return std::make_tuple(new_japa_list, new_hira_list, new_hinshi_list);
    }
    
    // 各単語を確認して、ユーザー辞書にある単語を置換
    for (size_t i = 0; i < new_japa_list.size(); ++i) {
        const std::wstring& current_word = new_japa_list[i];
        
        // ユーザー辞書で検索
        auto user_it = dicts->user_D.find(current_word);
        if (user_it != dicts->user_D.end() && !user_it->second.empty()) {
            // ユーザー辞書に見つかった場合、最初のエントリを使用
            const auto& entry = user_it->second[0];
            std::wstring new_reading = std::get<0>(entry);
            
            print("Found in user_D: " + wstr_to_utf8(current_word) + " -> " + wstr_to_utf8(new_reading));
            
            // 読みが現在と異なる場合のみ置換
            if (new_hira_list[i] != new_reading) {
                print("Replacing: " + wstr_to_utf8(new_hira_list[i]) + " -> " + wstr_to_utf8(new_reading));
                new_hira_list[i] = new_reading;
                // 品詞も「固有名詞」に変更（ユーザー辞書の単語は通常固有名詞として扱う）
                new_hinshi_list[i] = L"固有名詞";
            }
        }
    }
    
    // 複数の形態素にまたがる単語の処理
    // 連結した文字列でユーザー辞書を検索
    for (size_t start = 0; start < new_japa_list.size(); ++start) {
        for (size_t length = 2; length <= std::min(size_t(5), new_japa_list.size() - start); ++length) {
            // 複数の形態素を連結
            std::wstring combined_word;
            for (size_t j = start; j < start + length; ++j) {
                combined_word += new_japa_list[j];
            }
            
            // ユーザー辞書で検索
            auto user_it = dicts->user_D.find(combined_word);
            if (user_it != dicts->user_D.end() && !user_it->second.empty()) {
                const auto& entry = user_it->second[0];
                std::wstring new_reading = std::get<0>(entry);
                
                print("Found combined word in user_D: " + wstr_to_utf8(combined_word) + " -> " + wstr_to_utf8(new_reading));
                
                // 最初の形態素に統合
                new_japa_list[start] = combined_word;
                new_hira_list[start] = new_reading;
                new_hinshi_list[start] = L"固有名詞";
                
                // 残りの形態素を削除
                new_japa_list.erase(new_japa_list.begin() + start + 1, new_japa_list.begin() + start + length);
                new_hira_list.erase(new_hira_list.begin() + start + 1, new_hira_list.begin() + start + length);
                new_hinshi_list.erase(new_hinshi_list.begin() + start + 1, new_hinshi_list.begin() + start + length);
                
                // インデックスを調整して再開
                break;
            }
        }
    }
    
    print("force_replace_with_user_dict done");
    return std::make_tuple(new_japa_list, new_hira_list, new_hinshi_list);
}

void printVector(const std::vector<std::vector<std::vector<int64_t>>>& vec, const std::string& name) {
    std::cout << "Printing " << name << ":\n";
    for (size_t i = 0; i < vec.size(); ++i) {
        std::cout << "Dimension " << i << ":\n";
        for (size_t j = 0; j < vec[i].size(); ++j) {
            std::cout << "  Sub-dimension " << j << ": ";
            for (size_t k = 0; k < vec[i][j].size(); ++k) {
                std::cout << vec[i][j][k] << " ";
            }
            std::cout << "\n";
        }
    }
}

void printVector(const std::vector<std::vector<int64_t>>& vec, const std::string& name) {
    std::cout << "Printing " << name << ":\n";
    for (size_t i = 0; i < vec.size(); ++i) {
        std::cout << "Dimension " << i << ": ";
        for (size_t j = 0; j < vec[i].size(); ++j) {
            std::cout << vec[i][j] << " ";
        }
        std::cout << "\n";
    }
}

void printVector(const std::vector<std::vector<std::pair<std::wstring, std::wstring>>>& vec, const std::string& name) {
    std::cout << "Printing " << name << ":\n";
    for (size_t i = 0; i < vec.size(); ++i) {
        std::cout << "Dimension " << i << ":\n";
        for (size_t j = 0; j < vec[i].size(); ++j) {
            std::cout << "  Sub-dimension " << j << ": ("
                      << wstr_to_utf8(vec[i][j].first) << ", " << wstr_to_utf8(vec[i][j].second) << ")\n";
        }
    }
}

std::tuple<CustomTensor<int64_t>,
           CustomTensor<int64_t>,
           CustomTensor<int64_t>,
           CustomTensor<int64_t>,
           CustomTensor<float>,
           CustomTensor<float>,
           CustomTensor<float>,
           CustomTensor<float>,
           CustomTensor<int64_t>,
           CustomTensor<int64_t>,
           CustomTensor<int64_t>> InferKeiYomiBERT::make_inputs(const std::wstring& text) {

    //////print("make_inputs called");
    std::wstring cleaned_text = std::regex_replace(text, std::wregex(L"\\*"), L"");
    std::vector<int64_t> japa_idx_list;

    //辞書参照して候補リストの取得
    //pre_info_array, post_info_array, kouho_list, max_kouho_japa_len, max_kouho_hira_len = make_info_array(self.weight_d,self.total_d,text,info_max_num=self.info_max_num-1)
    std::vector<int64_t> pre_info_array, post_info_array;
    std::vector<std::vector<std::pair<std::wstring, std::wstring>>> kouho_list;
    int max_kouho_japa_len, max_kouho_hira_len;
    std::tie(pre_info_array,post_info_array,kouho_list,max_kouho_japa_len, max_kouho_hira_len) = make_info_array(dicts->weight_D, dicts->total_D, text, &dicts->user_D, info_kei_max_len, info_max_num-1);
    //////print("make_info_array done");
    //////print("pre_info_array",pre_info_array.size());
    //////print("post_info_array",post_info_array.size());
    //////print("max_kouho_japa_len",max_kouho_japa_len);
    //////print("max_kouho_hira_len",max_kouho_hira_len);
    //長過ぎるケースを切るために最大の取得
    max_kouho_japa_len = std::min(int64_t(max_kouho_japa_len),this->limit_kouho_japa_len);
    max_kouho_hira_len = std::min(int64_t(max_kouho_hira_len),this->limit_kouho_hira_len);

    //候補を固定長にパディングor足切り
    std::vector<std::vector<std::pair<std::wstring, std::wstring>>> kouho_list_padded = make_padded_kouho_list_infer(kouho_list,this->kouho_max_num);
    this->m_kouho_list_padded = kouho_list_padded;
    //////print("make_padded_kouho_list_infer done");
    //printVector(kouho_list_padded, "kouho_list_padded");

    //候補の出力配列
    std::vector<std::vector<std::vector<int64_t>>> kouho_japa_idx_list(kouho_dim);
    std::vector<std::vector<std::vector<int64_t>>> kouho_hira_idx_list(kouho_dim);
    std::vector<std::vector<int64_t>> kouho_len_idx_list(kouho_dim);

    //maskの出力配列
    std::vector<std::vector<std::vector<float>>> japa_mask1_padded(kouho_dim, std::vector<std::vector<float>>(text.size(), std::vector<float>(max_kouho_japa_len, 0.0f)));
    std::vector<std::vector<std::vector<float>>> japa_mask2_padded(kouho_dim, std::vector<std::vector<float>>(text.size(), std::vector<float>(max_kouho_japa_len, 0.0f)));
    std::vector<std::vector<std::vector<float>>> hira_mask1_padded(kouho_dim, std::vector<std::vector<float>>(text.size(), std::vector<float>(max_kouho_hira_len, 0.0f)));
    std::vector<std::vector<std::vector<float>>> hira_mask2_padded(kouho_dim, std::vector<std::vector<float>>(text.size(), std::vector<float>(max_kouho_hira_len, 0.0f)));

    // for (int i = 1; i <= 2; ++i) {
    //     std::fill(japa_mask1_padded[i][0].begin(), japa_mask1_padded[i][0].end(), 1.0f);
    //     std::fill(japa_mask2_padded[i][0].begin(), japa_mask2_padded[i][0].end(), 1.0f);
    //     std::fill(hira_mask1_padded[i][0].begin(), hira_mask1_padded[i][0].end(), 1.0f);
    //     std::fill(hira_mask2_padded[i][0].begin(), hira_mask2_padded[i][0].end(), 1.0f);
    // }
    for (int i = 0; i < text.size(); ++i) {
        japa_mask1_padded[1][i][0] = 1.0f;
        japa_mask2_padded[1][i][0] = 1.0f;
        hira_mask1_padded[1][i][0] = 1.0f;
        hira_mask2_padded[1][i][0] = 1.0f;
        japa_mask1_padded[2][i][0] = 1.0f;
        japa_mask2_padded[2][i][0] = 1.0f;
        hira_mask1_padded[2][i][0] = 1.0f;
        hira_mask2_padded[2][i][0] = 1.0f;
    }

    for (size_t i = 0; i < text.size(); i++) {
        const auto& ja_ = text[i];
        std::wstring ja_wstr(1, ja_);
        ////////print("ja",wstr_to_utf8(ja_wstr));
        japa_idx_list.push_back((int64_t)accessDictInt(dicts->japa_D, ja_wstr));

        const auto& ko_list = kouho_list_padded[i];
        ////////print("len ko_list",ko_list.size());

        //#候補の整形
        kouho_japa_idx_list[0].push_back(std::vector<int64_t>(max_kouho_japa_len,this->no_kouho_japa_idx));
        kouho_hira_idx_list[0].push_back(std::vector<int64_t>(max_kouho_hira_len,this->no_kouho_japa_idx));
        kouho_len_idx_list[0].push_back(0);
        kouho_japa_idx_list[1].push_back(std::vector<int64_t>(max_kouho_japa_len,this->no_ans_japa_idx));
        kouho_hira_idx_list[1].push_back(std::vector<int64_t>(max_kouho_hira_len,this->no_ans_japa_idx));
        kouho_len_idx_list[1].push_back(0);
        kouho_japa_idx_list[2].push_back(std::vector<int64_t>(max_kouho_japa_len,this->unknown_japa_idx));
        kouho_hira_idx_list[2].push_back(std::vector<int64_t>(max_kouho_hira_len,this->unknown_japa_idx));
        kouho_len_idx_list[2].push_back(0);

        for (size_t j = 0; j < ko_list.size(); j++) {
            const auto& ko_ja = ko_list[j].first;
            const auto& ko_hi = ko_list[j].second;
            // //////print("ko_ja",wstr_to_utf8(ko_ja));
            // //////print("ko_hi",wstr_to_utf8(ko_hi));
            std::vector<int64_t> japa_indices;
            std::vector<int64_t> hira_indices;

            // Process Japanese kouho to indices
            for (size_t idx = 0; idx < std::min(ko_ja.size(), static_cast<size_t>(max_kouho_japa_len)); ++idx) {
                japa_indices.push_back(accessDictInt(dicts->japa_D, std::wstring(1, ko_ja[idx])));
            }
            japa_indices.resize(max_kouho_japa_len, no_kouho_japa_idx);  // Pad if necessary

            // Process Hiragana kouho to indices
            for (size_t idx = 0; idx < std::min(ko_hi.size(), static_cast<size_t>(max_kouho_hira_len)); ++idx) {
                hira_indices.push_back(accessDictInt(dicts->yomi_D, std::wstring(1, ko_hi[idx])));
            }
            hira_indices.resize(max_kouho_hira_len, no_kouho_hira_idx);  // Pad if necessary

            // Push back the processed lists to the respective kouho index lists
            kouho_japa_idx_list[j + 3].push_back(japa_indices);
            kouho_hira_idx_list[j + 3].push_back(hira_indices);

            int kouho_len = ko_ja == L"▁" ? 0 : static_cast<int>(ko_ja.size());
            kouho_len_idx_list[j + 3].push_back(kouho_len);

            // Get embedding masks
            auto [ja_mask1, ja_mask2] = get_embed_mask(ko_ja);
            auto [hi_mask1, hi_mask2] = get_embed_mask(ko_hi);
            ja_mask1.resize(max_kouho_japa_len, 0.0f);
            ja_mask2.resize(max_kouho_japa_len, 0.0f);
            hi_mask1.resize(max_kouho_hira_len, 0.0f);
            hi_mask2.resize(max_kouho_hira_len, 0.0f);

            // Assign masks to padded structures
            std::copy(ja_mask1.begin(), ja_mask1.end(), japa_mask1_padded[j + 3][i].begin());
            std::copy(ja_mask2.begin(), ja_mask2.end(), japa_mask2_padded[j + 3][i].begin());
            std::copy(hi_mask1.begin(), hi_mask1.end(), hira_mask1_padded[j + 3][i].begin());
            std::copy(hi_mask2.begin(), hi_mask2.end(), hira_mask2_padded[j + 3][i].begin());
        }
    }
    //////print("abababababababa");
    // printVector(kouho_japa_idx_list, "kouho_japa_idx_list");
    // printVector(kouho_hira_idx_list, "kouho_hira_idx_list");
    // printVector(kouho_len_idx_list, "kouho_len_idx_list");

    std::vector<int64_t> segment_list(japa_idx_list.size(), 1);
    // //print("segment_list",segment_list.size());

    //flatten all nested vector
    //std::vector<int64_t> japa_idx_list_flatten = flattenVector(japa_idx_list);
    std::vector<int64_t> kouho_japa_idx_list_flatten = flattenVectorTriple(kouho_japa_idx_list);
    std::vector<int64_t> kouho_hira_idx_list_flatten = flattenVectorTriple(kouho_hira_idx_list);
    // //print("kouho_japa_idx_list_flatten",kouho_japa_idx_list_flatten.size());
    // //print("kouho_hira_idx_list_flatten",kouho_hira_idx_list_flatten.size());
    std::vector<int64_t> kouho_len_idx_list_flatten = flattenVector(kouho_len_idx_list);
    // //print("kouho_len_idx_list_flatten",kouho_len_idx_list_flatten.size());

    std::vector<float> japa_mask1_padded_flatten = flattenVectorTriple(japa_mask1_padded);
    std::vector<float> japa_mask2_padded_flatten = flattenVectorTriple(japa_mask2_padded);
    std::vector<float> hira_mask1_padded_flatten = flattenVectorTriple(hira_mask1_padded);
    std::vector<float> hira_mask2_padded_flatten = flattenVectorTriple(hira_mask2_padded);
    // //print("japa_mask1_padded_flatten",japa_mask1_padded_flatten.size());
    // //print("japa_mask2_padded_flatten",japa_mask2_padded_flatten.size());
    // //print("hira_mask1_padded_flatten",hira_mask1_padded_flatten.size());
    // //print("hira_mask2_padded_flatten",hira_mask2_padded_flatten.size());

    //////print("Convert to CustomTensor");
    CustomTensor<int64_t> japa_idx_tensor(japa_idx_list, {1, static_cast<int64_t>(japa_idx_list.size())});
    //////print("japa_idx_tensor");
    CustomTensor<int64_t> kouho_japa_idx_tensor(kouho_japa_idx_list_flatten, {1, static_cast<int64_t>(kouho_japa_idx_list.size()), static_cast<int64_t>(japa_idx_list.size()), static_cast<int64_t>(max_kouho_japa_len)});
    //////print("kouho_japa_idx_tensor");
    CustomTensor<int64_t> kouho_hira_idx_tensor(kouho_hira_idx_list_flatten, {1, static_cast<int64_t>(kouho_hira_idx_list.size()), static_cast<int64_t>(japa_idx_list.size()), static_cast<int64_t>(max_kouho_hira_len)});
    //////print("kouho_hira_idx_tensor");
    CustomTensor<int64_t> kouho_len_idx_tensor(kouho_len_idx_list_flatten, {1, static_cast<int64_t>(kouho_len_idx_list.size()),static_cast<int64_t>(japa_idx_list.size())});
    //////print("kouho_len_idx_tensor");

    CustomTensor<float> japa_mask1_padded_tensor(japa_mask1_padded_flatten, {1, static_cast<int64_t>(japa_mask1_padded.size()), static_cast<int64_t>(japa_idx_list.size()), static_cast<int64_t>(max_kouho_japa_len)});
    //////print("japa_mask1_padded_tensor");
    CustomTensor<float> japa_mask2_padded_tensor(japa_mask2_padded_flatten, {1, static_cast<int64_t>(japa_mask2_padded.size()), static_cast<int64_t>(japa_idx_list.size()), static_cast<int64_t>(max_kouho_japa_len)});
    //////print("japa_mask2_padded_tensor");
    CustomTensor<float> hira_mask1_padded_tensor(hira_mask1_padded_flatten, {1, static_cast<int64_t>(hira_mask1_padded.size()), static_cast<int64_t>(japa_idx_list.size()), static_cast<int64_t>(max_kouho_hira_len)});
    CustomTensor<float> hira_mask2_padded_tensor(hira_mask2_padded_flatten, {1, static_cast<int64_t>(hira_mask2_padded.size()), static_cast<int64_t>(japa_idx_list.size()), static_cast<int64_t>(max_kouho_hira_len)});

    CustomTensor<int64_t> segment_tensor(segment_list, {1, static_cast<int64_t>(segment_list.size())});
    CustomTensor<int64_t> pre_info_tensor(pre_info_array, {1, static_cast<int64_t>(pre_info_array.size())});
    CustomTensor<int64_t> post_info_tensor(post_info_array, {1, static_cast<int64_t>(post_info_array.size())});

    return std::make_tuple(japa_idx_tensor, 
    kouho_japa_idx_tensor, kouho_hira_idx_tensor,kouho_len_idx_tensor,
    japa_mask1_padded_tensor,japa_mask2_padded_tensor,hira_mask1_padded_tensor,hira_mask2_padded_tensor,
    pre_info_tensor, post_info_tensor, segment_tensor);
}

//形態素BERT本体の実行関数
// void InferKeiYomiBERT::inference(std::wstring text){
//     auto start_keibert_make_inputs = std::chrono::system_clock::now();
//     auto inputs = make_inputs(text);
//     auto end_keibert_make_inputs = std::chrono::system_clock::now();
//     double elapsed_keibert_make_inputs = std::chrono::duration_cast<std::chrono::milliseconds>(end_keibert_make_inputs-start_keibert_make_inputs).count(); //処理に要した時間をミリ秒に変換
//     //////print("elapsed keibert_make_inputs: ",elapsed_keibert_make_inputs);
//     CustomTensor<int64_t> japa,kouho_japa,kouho_hira,kouho_len,pre_info,post_info,segment;
//     CustomTensor<float> japa_mask1,japa_mask2,hira_mask1,hira_mask2;
//     std::tie(japa,kouho_japa,kouho_hira,kouho_len,japa_mask1,japa_mask2,hira_mask1,hira_mask2,pre_info,post_info,segment) = inputs;

//     auto start_keibert_inference = std::chrono::system_clock::now();
//     std::vector<CustomTensor<int64_t>> outputs = model->operator()(japa,kouho_japa,kouho_hira,kouho_len,
//                                                                 japa_mask1,japa_mask2,hira_mask1,hira_mask2,
//                                                                 pre_info,post_info,segment);
//     auto end_keibert_inference = std::chrono::system_clock::now();
//     double elapsed_keibert_inference = std::chrono::duration_cast<std::chrono::milliseconds>(end_keibert_inference-start_keibert_inference).count(); //処理に要した時間をミリ秒に変換
//     //////print("elapsed keibert_inference: ",elapsed_keibert_inference);
// }

std::pair<std::wstring, std::wstring>* InferKeiYomiBERT::get_kouho(std::vector<std::pair<std::wstring, std::wstring>>& kouho_list, const std::wstring& ja) {
    for (auto& kouho : kouho_list) {
        if (kouho.first == ja) {
            return &kouho;
        }
    }
    return nullptr; // Return nullptr if no match is found
}

std::wstring InferKeiYomiBERT::try_get_yomi(const std::wstring& ja) {
    if (&dicts->user_D != nullptr && !dicts->user_D.empty() && dicts->user_D.find(ja) != dicts->user_D.end()) {
        auto& yomis = dicts->user_D[ja]; // Assuming the first element of the tuple in the vector is the yomi.
        if (!yomis.empty()) {
            ////std::wcout << L"found in dict" << std::get<0>(yomis[0]) << std::endl;
            //print("found in dict");
            return std::get<0>(yomis[0]);
        }
    }
    if (dicts->total_D.find(ja) != dicts->total_D.end()) {
        auto& yomis = dicts->total_D[ja]; // Assuming the first element of the tuple in the vector is the yomi.
        if (!yomis.empty()) {
            ////std::wcout << L"found in dict" << std::get<0>(yomis[0]) << std::endl;
            //print("found in dict");
            return std::get<0>(yomis[0]);
        }
    }

    std::wstring out_yomi = L"";

    if (std::regex_match(ja, hira_p)) {
        ////std::wcout << L"辞書なし　ひらだけ" << std::endl;
        //print("辞書なし　ひらだけ");
        // Conversion function needed from Hiragana to Katakana
        out_yomi = jaconv::hira2kata(ja);
    } else if (std::regex_match(ja, kata_p)) {
        ////std::wcout << L"辞書なし　カタだけ" << std::endl;
        //print("辞書なし　カタだけ");
        out_yomi = ja; // Directly using the Katakana
    } else if (std::regex_match(ja, alpha_p)) {
        ////std::wcout << L"アルファベットだけ" << std::endl;
        //print("アルファベットだけ");
        std::wstring processed = std::regex_replace(ja, std::wregex(L"[ ']+"), L"");
        if (processed.length() > 2 && dicts->total_D.find(processed) != dicts->total_D.end()) {
            auto& yomis = dicts->total_D[processed];
            if (!yomis.empty()) {
                return std::get<0>(yomis[0]);
            }
        }
        // Split string and process each part (Assuming a function split_string exists)
        auto parts = split(processed, L" ");
        for (const auto& part : parts) {
            out_yomi += alphaToYomi->alpha2yomi(part);
        }
    }

    if (out_yomi.empty()) {
        out_yomi = L"▁";
    }

    return out_yomi;
}

std::vector<std::vector<std::wstring>> InferKeiYomiBERT::get_ana_replace_keitaiso(
    const std::vector<std::vector<int64_t>>& label_argsorted,
    const std::vector<int64_t>& hinshi_pred_ids,
    const std::vector<std::vector<std::pair<std::wstring, std::wstring>>>& kouho_list_padded,
    int sta,
    int size) {
    
    int replaced_size = 0;
    std::vector<std::vector<std::wstring>> out_keis;
    while (replaced_size < size) {
        const auto& argsorted = label_argsorted[sta];
        ////print("argsorted");
        for (auto aaa : argsorted){
            ////print(aaa);
        }
        const auto& kouho_padded = kouho_list_padded[sta];
        int64_t hinshi_pred_id = hinshi_pred_ids[sta];
        for (int j = 0; j < argsorted.size(); ++j) {
            int64_t kouho_idx = argsorted[j];
            const auto& kouho = kouho_padded[kouho_idx];
            const std::wstring& ko_ja = kouho.first;
            const std::wstring& ko_hi = kouho.second;
            const std::wstring& ko_hin = hinshi_D_list[hinshi_pred_id];
            if (ko_ja == L"▁") {
                // Early termination if no suitable candidate
                return std::vector<std::vector<std::wstring>>();
            }
            if (ko_ja.size() <= size) {
                // Append candidate details to output
                replaced_size += ko_ja.size();
                out_keis.push_back({ko_ja, ko_hi, ko_hin});
                ////print("out_keis add ",ko_ja,ko_hi,ko_hin);
                sta += ko_ja.size();
                break; // Move to the next position in label_argsorted and kouho_list_padded
            }
        }
    }
    return out_keis;
}

void outputToFileFloat(std::string path, float* array, std::vector<int64_t> shape) {
    auto size = std::accumulate(std::begin(shape), std::end(shape), 1, std::multiplies<int64_t>());
    std::ofstream out;
    out.open(path, std::ios::out | std::ios::binary);
    out.write(reinterpret_cast<const char*>(array), sizeof(float) * size);
    out.close();
}
void outputToFileInt(std::string path, int64_t* array, std::vector<int64_t> shape) {
    auto size = std::accumulate(std::begin(shape), std::end(shape), 1, std::multiplies<int64_t>());
    std::ofstream out;
    out.open(path, std::ios::out | std::ios::binary);
    out.write(reinterpret_cast<const char*>(array), sizeof(int64_t) * size);
    out.close();
}

std::tuple<std::vector<std::wstring>, std::vector<std::wstring>, std::vector<std::wstring>> InferKeiYomiBERT::inference(const std::wstring& text) {

    auto inputs = make_inputs(text);

    CustomTensor<int64_t> japa,kouho_japa,kouho_hira,kouho_len,pre_info,post_info,segment;
    CustomTensor<float> japa_mask1,japa_mask2,hira_mask1,hira_mask2;
    std::tie(japa,kouho_japa,kouho_hira,kouho_len,japa_mask1,japa_mask2,hira_mask1,hira_mask2,pre_info,post_info,segment) = inputs;

    // Write integer tensors to files
    // outputToFileInt("japa.bin", japa.m_data.data(), {long(japa.size())});
    // outputToFileInt("kouho_japa.bin", kouho_japa.m_data.data(), {long(kouho_japa.m_data.size())});
    // outputToFileInt("kouho_hira.bin", kouho_hira.m_data.data(), {long(kouho_hira.m_data.size())});
    // outputToFileInt("kouho_len.bin", kouho_len.m_data.data(), {long(kouho_len.m_data.size())});
    // outputToFileInt("pre_info.bin", pre_info.m_data.data(), {long(pre_info.m_data.size())});
    // outputToFileInt("post_info.bin", post_info.m_data.data(), {long(post_info.m_data.size())});
    // outputToFileInt("segment.bin", segment.m_data.data(), {long(segment.m_data.size())});

    // // Write float tensors to files
    // outputToFileFloat("japa_mask1.bin", japa_mask1.m_data.data(), {long(japa_mask1.m_data.size())});
    // outputToFileFloat("japa_mask2.bin", japa_mask2.m_data.data(), {long(japa_mask2.m_data.size())});
    // outputToFileFloat("hira_mask1.bin", hira_mask1.m_data.data(), {long(hira_mask1.m_data.size())});
    // outputToFileFloat("hira_mask2.bin", hira_mask2.m_data.data(), {long(hira_mask2.m_data.size())});

    //auto start_keibert_inference = std::chrono::system_clock::now();
    std::vector<CustomTensor<int64_t>> outputs = model->operator()(japa,kouho_japa,kouho_hira,kouho_len,
                                                                japa_mask1,japa_mask2,hira_mask1,hira_mask2,
                                                                pre_info,post_info,segment);
    //auto end_keibert_inference = std::chrono::system_clock::now();
    CustomTensor<int64_t> label_argsorted, hinshi_output, label_output;
    //CustomTensor<float> logits;//label_argsorted, hinshi_output, label_output;
    // logits = outputs[0];
    // outputToFileFloat("logits_out.bin",logits.m_data.data(),{long(logits.m_data.size())});
    label_argsorted = outputs[0];
    hinshi_output = outputs[1];
    label_output = outputs[2];

    // convert custom tensor to std::vector
    std::vector<std::vector<int64_t>> label_argsorted_ids = reshape2D(label_argsorted.m_data,label_argsorted.shape());
    // //////print("label_argsorted_ids size : ",label_argsorted_ids.size(),label_argsorted_ids[0].size());
    // for (auto ids : label_argsorted_ids){
    //     //////print(ids[0]);
    // }
    std::vector<int64_t> hinshi_pred_ids = hinshi_output.m_data;
    std::vector<int64_t> label_pred_ids = label_output.m_data;
    // ////print("label_pred_ids size : ",label_pred_ids.size());
    // for (auto ids : label_pred_ids){
    //     ////print(ids);
    // }
    // ////print("hinshi_pred_ids size : ",hinshi_pred_ids.size());
    // for (auto ids : hinshi_pred_ids){
    //     ////print(ids);
    // }

    int leng = label_pred_ids.size();
    std::wstring michigo_tmp = L"";
    std::vector<std::wstring> out_japa_list, out_hira_list, out_hinshi_list;
    int pos_cnt = 0;

    for (int i = 0; i < leng; ++i) {
        int64_t hinshi_pred_id = hinshi_pred_ids[i];
        ////print("hinshi_pred_id",hinshi_pred_id);
        int64_t label_pred_id = label_pred_ids[i];
        ////print("label_pred_id",label_pred_id);
        std::wstring ja = std::wstring(1,text[i]);

        if (label_pred_id == -1) { // Unrecognized character
            //print("AAAAAAAA");
            if (pos_cnt > i) {
                continue;
            }
            //print("未知語: ", wstr_to_utf8(ja));

            if (!michigo_tmp.empty()) {
                int64_t michigo_hinshi_id = hinshi_pred_ids[i - michigo_tmp.length()];
                std::wstring michigo_hinshi = hinshi_D_list[michigo_hinshi_id];
                //print("pushbackA",wstr_to_utf8(michigo_tmp));
                out_japa_list.push_back(michigo_tmp);
                pos_cnt += michigo_tmp.length();
                ////print("try_get_yomi A");
                std::wstring pred_hira = try_get_yomi(michigo_tmp);
                out_hira_list.push_back(pred_hira);
                out_hinshi_list.push_back(michigo_hinshi);
                michigo_tmp.clear();
            }
            michigo_tmp += text[i];
        } else if (label_pred_id == -2) {
            //print("BBBBBBBB");
            if (!michigo_tmp.empty()) {
                michigo_tmp += text[i];
                ////print("michigo_tmp: ", wstr_to_utf8(michigo_tmp));
            } else {
                if (pos_cnt <= i) {
                    ////print("穴あき");
                    int pos_ = 0;
                    while (label_pred_ids[i + pos_] == -2) {
                        pos_++;
                        if (i + pos_ == leng) {
                            break;
                        }
                    }
                    ////print("ana_size : ", pos_);
                    auto ana_keitaisos = get_ana_replace_keitaiso(label_argsorted_ids, hinshi_pred_ids, m_kouho_list_padded, i, pos_);
                    if (ana_keitaisos.empty()) {
                        ////print("michigo: ", wstr_to_utf8(ja));
                        michigo_tmp += text[i];
                    } else {
                        for (const auto& keitaiso : ana_keitaisos) {
                            //print("pushbackB",wstr_to_utf8(keitaiso[0]));
                            out_japa_list.push_back(keitaiso[0]);
                            out_hira_list.push_back(keitaiso[1]);
                            out_hinshi_list.push_back(keitaiso[2]);
                            pos_cnt += keitaiso[0].length();
                        }
                    }
                }
            }
        } else if (label_pred_id > -1) {
            //print("CCCCCCCC");
            if (!michigo_tmp.empty()) {
                int64_t michigo_hinshi_id = hinshi_pred_ids[i - michigo_tmp.length()];
                std::wstring michigo_hinshi = hinshi_D_list[michigo_hinshi_id];
                //print("pushbackC",wstr_to_utf8(michigo_tmp));
                out_japa_list.push_back(michigo_tmp);
                pos_cnt += michigo_tmp.length();
                ////print("try_get_yomi B");
                std::wstring pred_hira = try_get_yomi(michigo_tmp);
                //////print("未知語：",wstr_to_utf8(michigo_tmp));
                //////print("未知語読み：",wstr_to_utf8(pred_hira));
                out_hira_list.push_back(pred_hira);
                out_hinshi_list.push_back(michigo_hinshi);
                michigo_tmp.clear();
            }
            
            auto pred_kouho = m_kouho_list_padded[i][label_pred_id];
            std::wstring pred_hinshi = hinshi_D_list[hinshi_pred_id];
            std::wstring pred_japa = pred_kouho.first;
            std::wstring pred_hira = pred_kouho.second;
            //print("pred_japa",wstr_to_utf8(pred_japa));
            //print("pred_hira",wstr_to_utf8(pred_hira));

            // 20240613追加 kouho_Dに存在せず、total_Dの1番目の読みじゃなかった場合、1番目の読みに強制的に置き換え
            if (dicts->kouho_D.find(pred_japa) == dicts->kouho_D.end()) {
                // Check if pred_japa is in total_d
                auto it = dicts->total_D.find(pred_japa);
                if (it != dicts->total_D.end()) {
                    // Extract sorted yomis (assuming the first element of the tuple is the yomi)
                    std::vector<std::wstring> sorted_yomis;
                    for (const auto& tuple : it->second) {
                        sorted_yomis.push_back(std::get<0>(tuple));
                    }

                    // Check if pred_hira is in sorted_yomis and not equal to the first element
                    if (std::find(sorted_yomis.begin(), sorted_yomis.end(), pred_hira) != sorted_yomis.end() && pred_hira != sorted_yomis[0]) {
                        ////std::wcout << L"矯正読み置き換え " << pred_japa << L" " << pred_hira << L" => " << sorted_yomis[0] << std::endl;
                        //print("矯正読み置き換え",wstr_to_utf8(pred_japa),wstr_to_utf8(pred_hira)," => ",wstr_to_utf8(sorted_yomis[0]));
                        pred_hira = sorted_yomis[0];
                    }
                }
            }

            int overlap_num = 0;

            if (pos_cnt > i) {
                ////print("前方被り ", i, pos_cnt);
                if (pos_cnt >= i + pred_japa.length()) {
                    ////print("内包スキップ ", wstr_to_utf8(pred_japa), pos_cnt);
                    continue;
                } else {
                    overlap_num = pred_japa.length() - (i + pred_japa.length() - pos_cnt);
                    std::wstring trimed_pred_japa = pred_japa.substr(overlap_num);
                    ////print("trimed_pred_japa: ", wstr_to_utf8(trimed_pred_japa));
                    auto new_kouho = get_kouho(m_kouho_list_padded[i + overlap_num], trimed_pred_japa);
                    //////print("new_kouho: " << (new_kouho ? new_kouho->first : L"None") << std::endl;
                    if (new_kouho) {
                        pred_kouho = *new_kouho;
                        pred_japa = pred_kouho.first;
                        pred_hira = pred_kouho.second;
                    } else {
                        pred_japa = trimed_pred_japa;
                        ////print("try_get_yomi C");
                        pred_hira = try_get_yomi(pred_japa);
                    }
                }
            }
            
            ////std::wcout << pred_kouho.first << L" " << pred_hinshi << std::endl;
            ////print(wstr_to_utf8(pred_kouho.first),wstr_to_utf8(pred_kouho.second),wstr_to_utf8(pred_hinshi));
            //print("pushbackD",wstr_to_utf8(pred_japa));
            out_japa_list.push_back(pred_japa);
            out_hira_list.push_back(pred_hira);
            out_hinshi_list.push_back(pred_hinshi);
            pos_cnt += pred_japa.length();
        }
    }

    if (!michigo_tmp.empty()) {
        int64_t michigo_hinshi_id = hinshi_pred_ids[leng - michigo_tmp.length()];
        std::wstring michigo_hinshi = hinshi_D_list[michigo_hinshi_id];
        //print("pushbackE",wstr_to_utf8(michigo_tmp));
        out_japa_list.push_back(michigo_tmp);
        pos_cnt += michigo_tmp.length();
        //print("try_get_yomi D");
        std::wstring pred_hira = try_get_yomi(michigo_tmp);
        out_hira_list.push_back(pred_hira);
        out_hinshi_list.push_back(michigo_hinshi);
    }

    return {out_japa_list, out_hira_list, out_hinshi_list};
}

std::wstring InferKeiYomiBERT::get_hinshi_by_inference(const std::wstring& ja) {
    // Append a period to the input text for inference
    std::wstring input_text = ja + L"。";

    // Perform inference on the modified text
    std::vector<wstring> japas,hiras,hinshis;
    std::tie(japas,hiras,hinshis) = inference(input_text);

    // Determine the part of speech; default to "名詞" if none is found
    std::wstring this_hinshi = hinshis.empty() ? L"名詞" : hinshis[0];

    return this_hinshi;
}

std::tuple<std::vector<std::wstring>, std::vector<std::wstring>, std::vector<std::wstring>>
InferKeiYomiBERT::hira_split_with_hira(const std::vector<std::wstring>& japa_list,
                                        const std::vector<std::wstring>& hira_list,
                                        const std::vector<std::wstring>& hinshi_list) {
    //print("hira_split_with_hira called");
    
    if (japa_list.empty() || japa_list.size() != hinshi_list.size() || japa_list.size() != hira_list.size()) {
        return std::make_tuple(japa_list, hira_list, hinshi_list);
    }

    std::vector<std::wstring> out_japa_list;
    std::vector<std::wstring> out_hinshi_list;
    std::vector<std::wstring> out_hira_list;

    for (size_t i = 0; i < japa_list.size(); ++i) {
        const std::wstring& ja = japa_list[i];
        const std::wstring& hin = hinshi_list[i];
        const std::wstring& hi = hira_list[i];

        std::wstring ja_normed_for_alpha = std::regex_replace(ja, std::wregex(L"\\s+|'"), L"");
        if (dicts->total_D.find(ja) == dicts->total_D.end() && 
        (&dicts->user_D == nullptr || dicts->user_D.find(ja) == dicts->user_D.end())){
        //if (dicts->total_D.find(ja) == dicts->total_D.end()) {
            //////print("not in", wstr_to_utf8(ja));
            std::wsmatch match;

            std::vector<std::wstring> num_parts;
            std::wsregex_iterator iter(ja.begin(), ja.end(), num_p);
            std::wsregex_iterator end;

            while (iter != end) {
                num_parts.push_back(iter->str());
                ++iter;
            }

            if (std::regex_match(ja, match, hira_p)) {
                //////print("辞書なし　ひらだけ");
                auto tmp_japa_list = info_split(ja);
                std::vector<std::wstring> tmp_hinshi_list;
                std::vector<std::wstring> tmp_hira_list = search_hira(tmp_japa_list, dicts->total_D, &dicts->user_D);
                for (const auto& tmp_ja : tmp_japa_list) {
                    auto this_hinshi = get_hinshi_by_inference(tmp_ja);
                    tmp_hinshi_list.push_back(this_hinshi);
                }
                out_japa_list.insert(out_japa_list.end(), tmp_japa_list.begin(), tmp_japa_list.end());
                out_hinshi_list.insert(out_hinshi_list.end(), tmp_hinshi_list.begin(), tmp_hinshi_list.end());
                out_hira_list.insert(out_hira_list.end(), tmp_hira_list.begin(), tmp_hira_list.end());
                continue;
            }

            else if (std::regex_match(ja_normed_for_alpha, match, alpha_p) && alphaToYomi->alpha2yomi(ja).size() > 0) {
                //////print("アルファベットだけ");
                std::wstring ja_capitalized = ja.substr(0, 1);
                std::transform(ja_capitalized.begin(), ja_capitalized.end(), ja_capitalized.begin(), ::toupper);
                if (ja.size() > 2 && dicts->total_D.find(ja_capitalized + ja.substr(1)) != dicts->total_D.end()) {
                    auto yomis = dicts->total_D[ja_capitalized + ja.substr(1)];
                    if (!yomis.empty()) {
                        std::wstring yomi = std::get<0>(yomis[0]); // Get the first reading from the dictionary
                        std::wstring this_hinshi = get_hinshi_by_inference(ja);
                        out_japa_list.push_back(ja);
                        out_hinshi_list.push_back(this_hinshi);
                        out_hira_list.push_back(yomi);
                        continue;
                    }
                }

                // Split the original string by spaces and process each part
                std::wistringstream iss(ja);
                std::wstring part;
                while (iss >> part) {
                    std::wstring this_hinshi = get_hinshi_by_inference(part);
                    out_japa_list.push_back(part);
                    out_hinshi_list.push_back(this_hinshi);
                    std::vector<std::wstring> hira_search = search_hira({part}, dicts->total_D, &dicts->user_D);
                    out_hira_list.insert(out_hira_list.end(), hira_search.begin(), hira_search.end());
                }
                continue;
            }

            else if (std::regex_match(ja, match, num_p) || std::regex_match(ja, match, num_and_mark_p)) {
                //////print("辞書なし　数字だけ");
                std::wstring this_hinshi = get_hinshi_by_inference(ja);
                //////print("this_hinshi",wstr_to_utf8(this_hinshi));
                std::vector<std::wstring> hira_search = search_hira({ja}, dicts->total_D, &dicts->user_D);
                //////print("hira_search",wstr_to_utf8(hira_search[0]));
                out_japa_list.push_back(ja);
                out_hinshi_list.push_back(this_hinshi);
                out_hira_list.push_back(hira_search[0]);
                continue;
            }

            else if (std::regex_match(ja, match, kan_p)) {
                // Assume info_split is a method that breaks down the kanji into understandable parts
                auto tmp_japa_list = info_split(ja);
                std::vector<std::wstring> tmp_hinshi_list;
                std::vector<std::wstring> tmp_hira_list;

                for (const auto& tmp_ja : tmp_japa_list) {
                    auto this_hinshi = get_hinshi_by_inference(tmp_ja);
                    tmp_hinshi_list.push_back(this_hinshi);
                    // Assuming search_hira is a method that returns a list of hiragana readings for the given list
                    auto hira_results = search_hira({tmp_ja}, dicts->total_D, &dicts->user_D);
                    tmp_hira_list.insert(tmp_hira_list.end(), hira_results.begin(), hira_results.end());
                }

                out_japa_list.insert(out_japa_list.end(), tmp_japa_list.begin(), tmp_japa_list.end());
                out_hinshi_list.insert(out_hinshi_list.end(), tmp_hinshi_list.begin(), tmp_hinshi_list.end());
                out_hira_list.insert(out_hira_list.end(), tmp_hira_list.begin(), tmp_hira_list.end());
                continue;
            }

            // Handle case where the input is recognized as a valid yomi (this might involve specific readings or formats)
            else if (std::regex_match(ja, match, yomi_p)) {
                auto this_hinshi = get_hinshi_by_inference(ja);
                out_japa_list.push_back(ja);
                out_hinshi_list.push_back(this_hinshi);
                auto hira_results = search_hira({ja}, dicts->total_D, &dicts->user_D);
                out_hira_list.insert(out_hira_list.end(), hira_results.begin(), hira_results.end());
                continue;
            }

            else if (!num_parts.empty() && ja.substr(0, num_parts[0].length()) == num_parts[0] && dicts->total_D.find(ja.substr(num_parts[0].length()))!=dicts->total_D.end()) {
                ////std::wcout << L"数字＋登録済形態素" << std::endl;
                //////print("数字＋登録済形態素");
                std::vector<std::wstring> tmp_japa_list = {ja.substr(0, num_parts[0].length()), ja.substr(num_parts[0].length())};
                std::vector<std::wstring> tmp_hira_list = search_hira(tmp_japa_list, dicts->total_D, &dicts->user_D);

                std::vector<std::wstring> tmp_hinshi_list;
                for (const auto& tmp_ja : tmp_japa_list) {
                    std::wstring this_hinshi = get_hinshi_by_inference(tmp_ja);
                    tmp_hinshi_list.push_back(this_hinshi);
                }

                out_japa_list.insert(out_japa_list.end(), tmp_japa_list.begin(), tmp_japa_list.end());
                out_hinshi_list.insert(out_hinshi_list.end(), tmp_hinshi_list.begin(), tmp_hinshi_list.end());
                out_hira_list.insert(out_hira_list.end(), tmp_hira_list.begin(), tmp_hira_list.end());
                continue;
            }

            else if (ja.length() > 1 && std::regex_search(ja.substr(0, 1), hira_p) && dicts->total_D.find(ja.substr(1)) != dicts->total_D.end()) {
                //////print("頭ひらがな＋登録済形態素ケース");
                ////std::wcout << L"tmp: [" << ja.substr(0, 1) << L", " << ja.substr(1) << L"]" << std::endl;
                std::vector<std::wstring> tmp_japa_list = {ja.substr(0, 1), ja.substr(1)};
                std::vector<std::wstring> tmp_hira_list = search_hira(tmp_japa_list, dicts->total_D, &dicts->user_D);
                
                std::vector<std::wstring> tmp_hinshi_list;
                for (const auto& tmp_ja : tmp_japa_list) {
                    std::wstring this_hinshi = get_hinshi_by_inference(tmp_ja);
                    tmp_hinshi_list.push_back(this_hinshi);
                }

                out_japa_list.insert(out_japa_list.end(), tmp_japa_list.begin(), tmp_japa_list.end());
                out_hinshi_list.insert(out_hinshi_list.end(), tmp_hinshi_list.begin(), tmp_hinshi_list.end());
                out_hira_list.insert(out_hira_list.end(), tmp_hira_list.begin(), tmp_hira_list.end());
                continue;
            }

            else if (ja.length() > 1){
                //////print("その他");

                if (dicts->total_D.find(ja.substr(ja.length() - 1)) != dicts->total_D.end() &&
                    dicts->total_D.find(ja.substr(0, ja.length() - 1)) != dicts->total_D.end()) {
                    //////print("最後1文字とそれ以外にわけられるケース");
                    std::vector<std::wstring> tmp_japa_list = {ja.substr(0, ja.length() - 1), ja.substr(ja.length() - 1)};
                    std::vector<std::wstring> tmp_hira_list = search_hira(tmp_japa_list, dicts->total_D, &dicts->user_D);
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
                    out_hira_list.insert(out_hira_list.end(), tmp_hira_list.begin(), tmp_hira_list.end());
                    continue;
                } else if (dicts->total_D.find(ja.substr(0, 1)) != dicts->total_D.end() && 
                            dicts->total_D.find(ja.substr(1)) != dicts->total_D.end()) {
                    //////print("頭1文字とそれ以外にわけられるケース");
                    std::vector<std::wstring> tmp_japa_list = {ja.substr(0, 1), ja.substr(1)};
                    std::vector<std::wstring> tmp_hira_list = search_hira(tmp_japa_list, dicts->total_D, &dicts->user_D);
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
                    out_hira_list.insert(out_hira_list.end(), tmp_hira_list.begin(), tmp_hira_list.end());
                    continue;
                }
                else{
                    //////print("aaaaaaaaaaaaaaaa");
                    if (std::regex_match(ja, alpha_p)) {
                        //print("英単語スキップ");
                        out_japa_list.push_back(ja);
                        // Assuming `hin` is a predetermined or inferred part of speech for English words
                        std::wstring hin = L"名詞"; // Example placeholder, adjust as necessary
                        out_hinshi_list.push_back(hin);
                        auto hira_res = search_hira({ja},dicts->total_D, &dicts->user_D)[0];
                        out_hira_list.push_back(hira_res);
                        continue;
                    }

                    // Process numeric and counter word combinations
                    std::wsmatch num_match;
                    if (std::regex_search(ja, num_match, num_p)) {
                        std::wstring num_parts_ = num_match.str(0);
                        if (ja.substr(0, num_parts_.length()) == num_parts_ && dicts->suusi_D.find(ja.substr(num_parts_.length())) != dicts->suusi_D.end()) {
                            std::wstring josuusi = ja.substr(num_parts_.length());
                            //print("数字＋助数詞! ");
                            out_japa_list.push_back(num_parts_);
                            out_japa_list.push_back(josuusi);
                            out_hinshi_list.push_back(L"名詞");
                            out_hinshi_list.push_back(L"名詞");
                            auto hira_res = search_hira({num_parts_,josuusi},dicts->total_D, &dicts->user_D);
                            out_hira_list.insert(out_hira_list.end(),hira_res.begin(),hira_res.end());
                            continue;
                        }
                    }

                    //////print("最終分割");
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
                    std::vector<std::wstring> tmp_hira_list = search_hira(tmp_japa_list, dicts->total_D, &dicts->user_D);

                    out_japa_list.insert(out_japa_list.end(), tmp_japa_list.begin(), tmp_japa_list.end());
                    out_hinshi_list.insert(out_hinshi_list.end(), tmp_hinshi_list.begin(), tmp_hinshi_list.end());
                    out_hira_list.insert(out_hira_list.end(), tmp_hira_list.begin(), tmp_hira_list.end());
                    continue;
                }
            }

            else if (std::regex_search(ja, hira_p)) {
                std::wcout << L"ひらあり" << std::endl;
                if (std::regex_search(ja, kan_p) || std::regex_search(ja, kata_p)) {
                    // ひらがなでスプリット
                    std::wcout << L"辞書なし 漢カタ+ひらでスプリット" << std::endl;
                    std::vector<std::wstring> tmp_japa_list;
                    std::wstring tmp = L"";
                    bool prev_hira = false;

                    for (wchar_t j : ja) {
                        if (std::regex_match(std::wstring(1, j), hira_p)) {
                            if (!prev_hira && !tmp.empty()) {
                                tmp_japa_list.push_back(tmp);
                                tmp.clear();
                            }
                            tmp += j;
                            prev_hira = true;
                        } else {
                            if (prev_hira && !tmp.empty()) {
                                tmp_japa_list.push_back(tmp);
                                tmp.clear();
                            }
                            tmp += j;
                            prev_hira = false;
                        }
                    }
                    if (!tmp.empty()) {
                        tmp_japa_list.push_back(tmp);
                    }
                    if (!tmp_japa_list.empty() && tmp_japa_list.front().empty()) {
                        tmp_japa_list.erase(tmp_japa_list.begin());
                    }

                    std::vector<std::wstring> tmp_hinshi_list;
                    for (const auto& tmp_ja : tmp_japa_list) {
                        std::wstring this_hinshi = get_hinshi_by_inference(tmp_ja);
                        tmp_hinshi_list.push_back(this_hinshi);
                    }

                    out_japa_list.insert(out_japa_list.end(), tmp_japa_list.begin(), tmp_japa_list.end());
                    out_hinshi_list.insert(out_hinshi_list.end(), tmp_hinshi_list.begin(), tmp_hinshi_list.end());
                    out_hira_list.insert(out_hira_list.end(), search_hira(tmp_japa_list, dicts->total_D).begin(), search_hira(tmp_japa_list, dicts->total_D).end());

                    continue; // Pythonの continue に相当
                }
            }
        }
        // If the text is found in the dictionary, just add it to the output lists
        out_japa_list.push_back(ja);
        out_hinshi_list.push_back(hin);
        out_hira_list.push_back(hi);
    }
    return std::make_tuple(out_japa_list, out_hira_list, out_hinshi_list);
}

// std::tuple<std::vector<std::wstring>, std::vector<std::wstring>, std::vector<std::wstring>> InferKeiYomiBERT::renketsu_with_hira(const std::vector<std::wstring>& japa_list, const std::vector<std::wstring>& hira_list, const std::vector<std::wstring>& hinshi_list) {
//     //print("renketsu_with_hira called");
//     if (japa_list.empty() || japa_list.size() != hinshi_list.size() || japa_list.size() != hira_list.size()) {
//         return std::make_tuple(japa_list, hira_list, hinshi_list);
//     }

//     bool prereplaced = false;
//     std::vector<std::wstring> out_japa_list = {japa_list.front()};
//     std::vector<std::wstring> out_hinshi_list = {hinshi_list.front()};
//     std::vector<std::wstring> out_hira_list = {hira_list.front()};

//     std::vector<std::wstring> renketsu_ignore_words = {L"お話し"};

//     for (size_t i = 1; i < japa_list.size(); ++i) {
//         std::wstring word = japa_list[i - 1] + japa_list[i];
//         if (dicts->kouho_D.find(japa_list[i-1]) == dicts->kouho_D.end()){
//             if (std::regex_search(word, kan_p) && std::find(renketsu_ignore_words.begin(), renketsu_ignore_words.end(), word) == renketsu_ignore_words.end()) {
//                 if (dicts->total_D.find(word) != dicts->total_D.end() && !prereplaced) {
//                     out_japa_list.back() = word;
//                     out_hira_list.back() = search_hira({word}, dicts->total_D, &dicts->user_D)[0];
//                     out_hinshi_list.back() = get_hinshi_by_inference(word);
//                     prereplaced = true;
//                     continue;
//                 }
//             }
//         }
//         //ユーザー辞書に登録されている単語の場合は、強制的に連結する
//         if (&dicts->user_D != nullptr && !dicts->user_D.empty() && dicts->user_D.find(word) != dicts->user_D.end() && !prereplaced) {
//             //print("user_D_ renketsu!!", wstr_to_utf8(word));
//             out_japa_list.back() = word;
//             out_hira_list.back() = search_hira({word}, dicts->total_D, &dicts->user_D)[0];
//             out_hinshi_list.back() = get_hinshi_by_inference(word);
//             prereplaced = true;
//             continue;
//         }

//         out_japa_list.push_back(japa_list[i]);
//         out_hinshi_list.push_back(hinshi_list[i]);
//         out_hira_list.push_back(hira_list[i]);
//         prereplaced = false;
//     }

//     return std::make_tuple(out_japa_list, out_hira_list, out_hinshi_list);
// }

std::tuple<std::vector<std::wstring>, std::vector<std::wstring>, std::vector<std::wstring>> InferKeiYomiBERT::renketsu_with_hira(const std::vector<std::wstring>& japa_list, const std::vector<std::wstring>& hira_list, const std::vector<std::wstring>& hinshi_list, int search_size) {
    //print("renketsu_with_hira called");
    if (japa_list.empty() || japa_list.size() != hinshi_list.size() || japa_list.size() != hira_list.size()) {
        return std::make_tuple(japa_list, hira_list, hinshi_list);
    }

    bool prereplaced = false;
    std::vector<std::wstring> out_japa_list = {japa_list.front()};
    std::vector<std::wstring> out_hinshi_list = {hinshi_list.front()};
    std::vector<std::wstring> out_hira_list = {hira_list.front()};

    std::vector<std::wstring> renketsu_ignore_words = {L"お話し",L"分から"};
    //std::wregex kan_p(L"[\\x4E00-\\x9FFF]+");  // Kanji pattern

    size_t i = 1;
    while (i < japa_list.size()) {
        int max_length = 1;  // Initial length set to 1
        std::wstring best_word = japa_list[i];  // Initial value is the current word
        std::wstring best_hinshi = hinshi_list[i];  // Initial value is the current part of speech
        std::wstring best_hira = hira_list[i];  // Initial value is the current hiragana

        // Search for the longest possible concatenation considering search_size
        for (int size = 2; size <= search_size; ++size) {
            if (i + size - 1 < japa_list.size()) {
                std::wstring word_candidate = L"";
                for (int j = i - 1; j < i - 1 + size; ++j) {
                    word_candidate += japa_list[j];
                }

                ////std::wcout << L"検査中のword_candidate: " << word_candidate << L" 長さ: " << size << std::endl;
                //print("検査中のword_candidate: ",wstr_to_utf8(word_candidate));

                // Priority: Check if it exists in user dictionary
                if (&dicts->user_D != nullptr && !dicts->user_D.empty() && dicts->user_D.find(word_candidate) != dicts->user_D.end() && !prereplaced) {
                    ////std::wcout << L"user_D に一致: " << word_candidate << std::endl;
                    //print("user_D に一致: ",wstr_to_utf8(word_candidate));
                    best_word = word_candidate;
                    best_hinshi = get_hinshi_by_inference(word_candidate);
                    best_hira = search_hira({word_candidate}, dicts->total_D, &dicts->user_D)[0];
                    max_length = size;
                    prereplaced = true;
                }
                // Check if it is a kanji pattern and exists in total dictionary (excluding ignore words)
                else if (std::regex_search(word_candidate, kan_p) && std::find(renketsu_ignore_words.begin(), renketsu_ignore_words.end(), word_candidate) == renketsu_ignore_words.end()) {
                    if (dicts->total_D.find(word_candidate) != dicts->total_D.end() && !prereplaced) {
                        ////std::wcout << L"total_D に一致: " << word_candidate << std::endl;
                        //print("total_D に一致: ",wstr_to_utf8(word_candidate));
                        best_word = word_candidate;
                        best_hinshi = get_hinshi_by_inference(word_candidate);
                        best_hira = search_hira({word_candidate}, dicts->total_D, &dicts->user_D)[0];
                        max_length = size;
                        prereplaced = true;
                    }
                }
            }
        }

        // If a longer concatenation is found, update the output list
        if (max_length > 1) {
            out_japa_list.back() = best_word;
            out_hira_list.back() = best_hira;
            out_hinshi_list.back() = best_hinshi;
            i += max_length - 2;  // Skip the concatenated elements
        } else {
            // If no concatenation, add the current element normally
            out_japa_list.push_back(japa_list[i]);
            out_hinshi_list.push_back(hinshi_list[i]);
            out_hira_list.push_back(hira_list[i]);
            prereplaced = false;
        }

        i += 1;
    }

    return std::make_tuple(out_japa_list, out_hira_list, out_hinshi_list);
}

    // std::vector<std::wstring> split_string(const std::wstring& str, const std::wstring& delimiter) {
    //     std::vector<std::wstring> tokens;
    //     size_t pos_start = 0, pos_end, delim_len = delimiter.length();
    //     std::wstring token;
    //     while ((pos_end = str.find(delimiter, pos_start)) != std::wstring::npos) {
    //         token = str.substr(pos_start, pos_end - pos_start);
    //         pos_start = pos_end + delim_len;
    //         tokens.push_back(token);
    //     }

    //     tokens.push_back(str.substr(pos_start));
    //     return tokens;
    // }

    // std::wstring alpha_to_yomi(const std::wstring& alpha) {
    //     // Dummy conversion function for alpha to yomi
    //     return L"Yomi_" + alpha;
    // }

    // std::wstring hira_to_kata(const std::wstring& hira) {
    //     // Dummy conversion function for Hiragana to Katakana
    //     return L"Kata_" + hira;
    // }

//     std::vector<int64_t> pred_out;
//     if (!outputs.empty()) {
//         // Assuming the first output is what we need
//         pred_out = outputs[0].m_data;  // Adjust based on actual output handling
//     }
//     // //////print("inference done");
//     // //////print(outputs);
//     //auto argmaxed = outputs.argmax(1).squeeze(0);
//     //std::vector<int64_t> output = longTensorToVector(argmaxed);
//     // //////print("argmaxed",argmaxed);
//     return pred_out;
// }

// //形態素解析のメイン関数
// std::tuple<std::vector<std::wstring>, std::vector<std::wstring>, std::vector<std::wstring>> InferKeiYomiBERT::kaiseki(std::wstring text){
//     auto pred_indices = inference(text);
//     auto processed = post_process(text,pred_indices);
//     std::vector<std::wstring> japa_list = processed.first;
//     std::vector<std::wstring> hinshi_list = processed.second;
//     std::tie(japa_list,hinshi_list) = hira_split(japa_list,hinshi_list);
//     std::tie(japa_list,hinshi_list) = renketsu(japa_list,hinshi_list);
//     std::vector<std::wstring> hira_list = search_hira(japa_list, dicts->total_D);
//     return std::make_tuple(japa_list,hira_list,hinshi_list);
// }

// std::pair<std::vector<std::wstring>, std::vector<std::wstring>> InferKeiYomiBERT::post_process(const std::wstring& text, const std::vector<int64_t>& output) {
//     std::unordered_set<std::wstring> skips = {L" "};
//     std::wstring tmp;
//     std::vector<std::wstring> wout_japa_list;
//     std::vector<std::wstring> out_hinshi_list;
//     bool first_ok = false;

//     for (size_t i = 0; i < text.size(); i++) {
//         wchar_t j = text[i];
//         int64_t res = output[i];
//         // //////print("res:", res);
//         // //////print("j:", j);

//         if (res == 1 || res == 0) {
//             tmp += j;
//         } 
//         else {
//             if (i == 0) {
//                 first_ok = true;
//             }
//             if (skips.find(tmp) == skips.end()) {
//                 wout_japa_list.push_back(tmp);
//                 std::wstring hinshi;
//                 for (const auto& el : dicts->hinshi_D) {
//                     if (el.second == res) {
//                         out_hinshi_list.push_back(el.first);
//                         break; // Breaks after finding the first match, remove if you want to find all matches
//                     }
//                 }
//             }
//             tmp.clear();
//             tmp += j;
//         }
//     }

//     if (!tmp.empty()) {
//         wout_japa_list.push_back(tmp);
//     }

//     if (first_ok) {
//         wout_japa_list.erase(wout_japa_list.begin());
//     } else {
//         out_hinshi_list.insert(out_hinshi_list.begin(), L"名詞");
//     }

//     std::vector<std::wstring> out_japa_list;
//     for (const auto& wstr : wout_japa_list) {
//         out_japa_list.push_back(wstr);
//     }

//     // for (auto ja : out_japa_list){
//     //     //////print("ja:",wstr_to_utf8(ja));
//     // }
//     // for (auto hin : out_hinshi_list){
//     //     //////print("hin:",wstr_to_utf8(hin));
//     // }
//     return std::make_pair(out_japa_list, out_hinshi_list);
// }

// std::wstring InferKeiYomiBERT::get_hinshi_by_inference(const std::wstring& ja) {
//     // Append a period to the input text for inference
//     std::wstring input_text = ja + L"。";

//     // Perform inference on the modified text
//     auto output = inference(input_text);

//     // Process the output to get Japanese text and their corresponding parts of speech
//     auto processed = post_process(input_text, output);
//     auto out_japa = processed.first; // This variable might not be used in this context
//     auto out_hinshi = processed.second;

//     // Determine the part of speech; default to "名詞" if none is found
//     std::wstring this_hinshi = out_hinshi.empty() ? L"名詞" : out_hinshi[0];

//     return this_hinshi;
// }

std::vector<std::wstring> InferKeiYomiBERT::split_by_pos(const std::wstring& ja, const std::vector<int>& pos_list) {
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

std::vector<std::wstring> InferKeiYomiBERT::info_split(const std::wstring& ja) {
    ////////print("info_split called",wstr_to_utf8(ja));
    if (ja.length() == 1) {
        std::vector<std::wstring> result;
        result.push_back(ja);
        return result;
    }
    std::vector<int64_t> pre_info_array, post_info_array;
    std::tie(pre_info_array, post_info_array) = make_info_array_keibert(dicts->weight_D,ja,&dicts->user_D);
    ////////print("pre_info_array",pre_info_array.size());
    // for (auto elem : pre_info_array){
    //     //////print(elem);
    // }
    ////////print("post_info_array",post_info_array.size());
    // for (auto elem : post_info_array){
    //     //////print(elem);
    // }
    std::vector<int> pos_list;
    pos_list.push_back(std::max_element(pre_info_array.begin(), pre_info_array.end()) - pre_info_array.begin());
    pos_list.push_back(std::max_element(post_info_array.begin(), post_info_array.end()) - post_info_array.begin() + 1);
    ////////print("pos_list",pos_list.size());
    // for (auto elem : pos_list){
    //     //////print(elem);
    // }
    std::vector<std::wstring> out_list = split_by_pos(ja, pos_list);
    ////////print("info_split end");
    ////////print("out_list len:",out_list.size());
    return out_list;
}

// std::pair<std::vector<std::wstring>, std::vector<std::wstring>> InferKeiYomiBERT::hira_split(const std::vector<std::wstring>& japa_list, const std::vector<std::wstring>& hinshi_list) {
//     //////print("hira_split called");
//     if (japa_list.empty() || japa_list.size() != hinshi_list.size()) {
//         return {japa_list, hinshi_list};
//     }

//     std::vector<std::wstring> out_japa_list;
//     std::vector<std::wstring> out_hinshi_list;

//     for (size_t i = 0; i < japa_list.size(); ++i) {
//         const std::wstring& ja = japa_list[i];
//         const std::wstring& hin = hinshi_list[i];

//         if (dicts->total_D.find(ja) == dicts->total_D.end()) {
//             //////print("not in", wstr_to_utf8(ja));
//             std::wsmatch match;

//             std::vector<std::wstring> num_parts;
//             std::wsregex_iterator iter(ja.begin(), ja.end(), num_p);
//             std::wsregex_iterator end;

//             while (iter != end) {
//                 num_parts.push_back(iter->str());
//                 ++iter;
//             }

//             if (std::regex_match(ja, match, hira_p)) {
//                 //////print("辞書なし　ひらだけ");
//                 auto tmp_japa_list = info_split(ja);
//                 std::vector<std::wstring> tmp_hinshi_list;
//                 for (const auto& tmp_ja : tmp_japa_list) {
//                     auto this_hinshi = get_hinshi_by_inference(tmp_ja);
//                     tmp_hinshi_list.push_back(this_hinshi);
//                 }
//                 out_japa_list.insert(out_japa_list.end(), tmp_japa_list.begin(), tmp_japa_list.end());
//                 out_hinshi_list.insert(out_hinshi_list.end(), tmp_hinshi_list.begin(), tmp_hinshi_list.end());
//                 continue;
//             }

//             else if (std::regex_match(ja, match, alpha_p)) {
//                 //////print("アルファベットだけ");
//                 std::vector<std::wstring> jas = wstr_split(ja,L" ");
//                 for (const auto& elem : jas){
//                     auto this_hinshi = get_hinshi_by_inference(elem);
//                     out_japa_list.push_back(elem);
//                     out_hinshi_list.push_back(this_hinshi);
//                 }
//                 continue;
//             }

//             else if (std::regex_match(ja, match, num_p) || std::regex_match(ja, match, num_and_mark_p)) {
//                 //////print("辞書なし　数字だけ");
//                 auto this_hinshi = get_hinshi_by_inference(ja);
//                 out_japa_list.push_back(ja);
//                 out_hinshi_list.push_back(this_hinshi);
//                 continue;
//             }

//             // Handle kanji only case
//             else if (std::regex_match(ja, match, kan_p)) {
//                 //////print("辞書なし　漢だけ");
//                 auto tmp_japa_list = info_split(ja);
//                 std::vector<std::wstring> tmp_hinshi_list;
//                 for (const auto& tmp_ja : tmp_japa_list) {
//                     auto this_hinshi = get_hinshi_by_inference(tmp_ja);
//                     tmp_hinshi_list.push_back(this_hinshi);
//                 }
//                 out_japa_list.insert(out_japa_list.end(), tmp_japa_list.begin(), tmp_japa_list.end());
//                 out_hinshi_list.insert(out_hinshi_list.end(), tmp_hinshi_list.begin(), tmp_hinshi_list.end());
//                 continue;
//             }

//             else if (std::regex_match(ja, match, yomi_p)) {
//                 //////print("yomiOK");
//                 auto this_hinshi = get_hinshi_by_inference(ja);
//                 out_japa_list.push_back(ja);
//                 out_hinshi_list.push_back(this_hinshi);
//                 continue;
//             }

//             else if (!num_parts.empty() && ja.substr(0, num_parts[0].length()) == num_parts[0] && dicts->total_D.find(ja.substr(num_parts[0].length()))!=dicts->total_D.end()) {
//                 ////std::wcout << L"数字＋登録済形態素" << std::endl;
//                 //////print("数字＋登録済形態素");
//                 std::vector<std::wstring> tmp_japa_list = {ja.substr(0, num_parts[0].length()), ja.substr(num_parts[0].length())};
                
//                 std::vector<std::wstring> tmp_hinshi_list;
//                 for (const auto& tmp_ja : tmp_japa_list) {
//                     std::wstring this_hinshi = get_hinshi_by_inference(tmp_ja);
//                     tmp_hinshi_list.push_back(this_hinshi);
//                 }

//                 out_japa_list.insert(out_japa_list.end(), tmp_japa_list.begin(), tmp_japa_list.end());
//                 out_hinshi_list.insert(out_hinshi_list.end(), tmp_hinshi_list.begin(), tmp_hinshi_list.end());
//                 continue;
//             }

//             else if (ja.length() > 1 && std::regex_search(ja.substr(0, 1), hira_p) && dicts->total_D.find(ja.substr(1)) != dicts->total_D.end()) {
//                 //////print("頭ひらがな＋登録済形態素ケース");
//                 ////std::wcout << L"tmp: [" << ja.substr(0, 1) << L", " << ja.substr(1) << L"]" << std::endl;
//                 std::vector<std::wstring> tmp_japa_list = {ja.substr(0, 1), ja.substr(1)};
                
//                 std::vector<std::wstring> tmp_hinshi_list;
//                 for (const auto& tmp_ja : tmp_japa_list) {
//                     std::wstring this_hinshi = get_hinshi_by_inference(tmp_ja);
//                     tmp_hinshi_list.push_back(this_hinshi);
//                 }

//                 out_japa_list.insert(out_japa_list.end(), tmp_japa_list.begin(), tmp_japa_list.end());
//                 out_hinshi_list.insert(out_hinshi_list.end(), tmp_hinshi_list.begin(), tmp_hinshi_list.end());
//                 continue;
//             }

//             else if (ja.length() > 1){
//                 //////print("その他");

//                 if (dicts->total_D.find(ja.substr(ja.length() - 1)) != dicts->total_D.end() &&
//                     dicts->total_D.find(ja.substr(0, ja.length() - 1)) != dicts->total_D.end()) {
//                     //////print("最後1文字とそれ以外にわけられるケース");
//                     std::vector<std::wstring> tmp_japa_list = {ja.substr(0, ja.length() - 1), ja.substr(ja.length() - 1)};
//                     // //std::wcout << L"tmp: ";
//                     // for (const auto& wstr : tmp_japa_list) //std::wcout << wstr << L" ";
//                     // //std::wcout << std::endl;

//                     std::vector<std::wstring> tmp_hinshi_list;
//                     for (const auto& tmp_ja : tmp_japa_list) {
//                         std::wstring this_hinshi = get_hinshi_by_inference(tmp_ja);
//                         tmp_hinshi_list.push_back(this_hinshi);
//                     }

//                     out_japa_list.insert(out_japa_list.end(), tmp_japa_list.begin(), tmp_japa_list.end());
//                     out_hinshi_list.insert(out_hinshi_list.end(), tmp_hinshi_list.begin(), tmp_hinshi_list.end());
//                     continue;
//                 } else if (dicts->total_D.find(ja.substr(0, 1)) != dicts->total_D.end() && 
//                             dicts->total_D.find(ja.substr(1)) != dicts->total_D.end()) {
//                     //////print("頭1文字とそれ以外にわけられるケース");
//                     std::vector<std::wstring> tmp_japa_list = {ja.substr(0, 1), ja.substr(1)};
//                     // //std::wcout << L"tmp: ";
//                     // for (const auto& wstr : tmp_japa_list) //std::wcout << wstr << L" ";
//                     // //std::wcout << std::endl;

//                     std::vector<std::wstring> tmp_hinshi_list;
//                     for (const auto& tmp_ja : tmp_japa_list) {
//                         std::wstring this_hinshi = get_hinshi_by_inference(tmp_ja);
//                         tmp_hinshi_list.push_back(this_hinshi);
//                     }

//                     out_japa_list.insert(out_japa_list.end(), tmp_japa_list.begin(), tmp_japa_list.end());
//                     out_hinshi_list.insert(out_hinshi_list.end(), tmp_hinshi_list.begin(), tmp_hinshi_list.end());
//                     continue;
//                 }
//                 else{
//                     //////print("aaaaaaaaaaaaaaaa");
//                     if (std::regex_match(ja, alpha_p)) {
//                         //std::wcout << L"英単語スキップ" << std::endl;
//                         out_japa_list.push_back(ja);
//                         // Assuming `hin` is a predetermined or inferred part of speech for English words
//                         std::wstring hin = L"名詞"; // Example placeholder, adjust as necessary
//                         out_hinshi_list.push_back(hin);
//                         continue;
//                     }

//                     // Process numeric and counter word combinations
//                     std::wsmatch num_match;
//                     if (std::regex_search(ja, num_match, num_p)) {
//                         std::wstring num_parts_ = num_match.str(0);
//                         if (ja.substr(0, num_parts_.length()) == num_parts_ && dicts->suusi_D.find(ja.substr(num_parts_.length())) != dicts->suusi_D.end()) {
//                             std::wstring josuusi = ja.substr(num_parts_.length());
//                             //std::wcout << L"数字＋助数詞! " << num_parts_ << L" " << josuusi << std::endl;
//                             out_japa_list.push_back(num_parts_);
//                             out_japa_list.push_back(josuusi);
//                             out_hinshi_list.push_back(L"名詞");
//                             out_hinshi_list.push_back(L"名詞");
//                             continue;
//                         }
//                     }

//                     //////print("最終分割");
//                     std::wstring ori_ja = ja; // Direct copy, no need for deepcopy for simple types like std::wstring
//                     size_t tmp_len = 0;
//                     std::vector<std::wstring> tmp_japa_list;

//                     while (tmp_len < ori_ja.length()) {
//                         for (size_t i = 0; i < ja.length()+1; ++i) { // Start from 1, omitting the continue
//                             if (i == 0){continue;}

//                             if (dicts->total_D.find(ja.substr(tmp_len)) != dicts->total_D.end() && ja.substr(tmp_len).length() > 0) {
//                                 tmp_japa_list.push_back(ja.substr(tmp_len));
//                                 tmp_len += tmp_japa_list.back().length();
//                                 continue;
//                             }

//                             if (dicts->total_D.find(ja.substr(tmp_len, ja.length() - i + tmp_len - tmp_len)) != dicts->total_D.end() && ja.substr(tmp_len, ja.length() - i + tmp_len - tmp_len).length() > 0) {
//                                 // Uncomment for debugging
//                                 // //std::wcout << L"tmp_len: " << tmp_len << std::endl;
//                                 // //std::wcout << L"tmp_ja: " << ja.substr(tmp_len, ja.length() - i + tmp_len - tmp_len) << std::endl;
                                
//                                 tmp_japa_list.push_back(ja.substr(tmp_len, ja.length() - i + tmp_len - tmp_len));
//                                 tmp_len += tmp_japa_list.back().length();
//                                 continue;
//                             }

//                             if (ja.substr(tmp_len, ja.length() - i + tmp_len - tmp_len).length() == 0) {
//                                 // Uncomment for debugging
//                                 // //std::wcout << L"kyousei" << std::endl;
//                                 if (ja.substr(tmp_len, 2).length() > 0) {
//                                     tmp_japa_list.push_back(ja.substr(tmp_len, 1));
//                                     tmp_len += 1;
//                                 }
//                             }
//                             // if (dicts->total_D.find(ja.substr(tmp_len)) != dicts->total_D.end() && !ja.substr(tmp_len).empty()) {
//                             //     tmp_japa_list.push_back(ja.substr(tmp_len));
//                             //     tmp_len += tmp_japa_list.back().length();
//                             //     continue;
//                             // }
//                             // if (tmp_len + i <= ja.length() && dicts->total_D.find(ja.substr(tmp_len, ja.length() - tmp_len - i + tmp_len)) != dicts->total_D.end() && !ja.substr(tmp_len, ja.length() - tmp_len - i + tmp_len).empty()) {
//                             //     tmp_japa_list.push_back(ja.substr(tmp_len, ja.length() - tmp_len - i + tmp_len));
//                             //     tmp_len += tmp_japa_list.back().length();
//                             //     continue;
//                             // }
//                             // if (ja.substr(tmp_len,-i).empty() && ja.substr(tmp_len, 2).length() > 0) {
//                             //     tmp_japa_list.push_back(ja.substr(tmp_len, 1));
//                             //     tmp_len += 1;
//                             // }
//                         }
//                     }

//                     std::vector<std::wstring> tmp_hinshi_list;
//                     for (const auto& tmp_ja : tmp_japa_list) {
//                         std::wstring this_hinshi = get_hinshi_by_inference(tmp_ja);
//                         tmp_hinshi_list.push_back(this_hinshi);
//                     }

//                     out_japa_list.insert(out_japa_list.end(), tmp_japa_list.begin(), tmp_japa_list.end());
//                     out_hinshi_list.insert(out_hinshi_list.end(), tmp_hinshi_list.begin(), tmp_hinshi_list.end());
//                 }
//             }

//             // else if (std::regex_search(ja, hira_p)) {
//             //     if (std::regex_search(ja, kan_p) || std::regex_search(ja, kata_p)) {
//             //         // Split based on Hiragana, considering Kanji or Katakana presence
//             //         std::vector<std::wstring> tmp_japa_list;
//             //         std::wstring tmp = L"";
//             //         bool prev_hira = false;
//             //         for (wchar_t j : ja) {
//             //             if (std::regex_match(std::wstring(1, j), hira_p)) {
//             //                 if (!prev_hira && !tmp.empty()) {
//             //                     tmp_japa_list.push_back(tmp);
//             //                     tmp.clear();
//             //                 }
//             //                 tmp += j;
//             //                 prev_hira = true;
//             //             } else {
//             //                 if (prev_hira && !tmp.empty()) {
//             //                     tmp_japa_list.push_back(tmp);
//             //                     tmp.clear();
//             //                 }
//             //                 tmp += j;
//             //                 prev_hira = false;
//             //             }
//             //         }
//             //         if (!tmp.empty()) {
//             //             tmp_japa_list.push_back(tmp);
//             //         }
//             //         if (!tmp_japa_list.empty() && tmp_japa_list[0].empty()) {
//             //             tmp_japa_list.erase(tmp_japa_list.begin());
//             //         }

//             //         std::vector<std::wstring> tmp_hinshi_list;
//             //         for (const auto& tmp_ja : tmp_japa_list) {
//             //             std::wstring this_hinshi = get_hinshi_by_inference(tmp_ja);
//             //             tmp_hinshi_list.push_back(this_hinshi);
//             //         }
//             //         out_japa_list.insert(out_japa_list.end(), tmp_japa_list.begin(), tmp_japa_list.end());
//             //         out_hinshi_list.insert(out_hinshi_list.end(), tmp_hinshi_list.begin(), tmp_hinshi_list.end());
//             //     }
//             // }
//             else{
//                 //////print("bbbbbbbbbbbbbbbbbbbbbbbb");
//             }
//             // Additional cases as necessary based on Python code logic
//             // ...
//         }
//         else {
//             // If the text is found in the dictionary, just add it to the output lists
//             out_japa_list.push_back(ja);
//             out_hinshi_list.push_back(hin);
//         }
//     }

//     return {out_japa_list, out_hinshi_list};
// }

// std::pair<std::vector<std::wstring>, std::vector<std::wstring>> InferKeiYomiBERT::renketsu(const std::vector<std::wstring>& japa_list, const std::vector<std::wstring>& hinshi_list) {
//     //////print("renketsu called");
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
//                 // if (user_d.contains(wstr_to_utf8(word)) && !prereplaced) {
//                 //     out_japa_list.back() = word;
//                 //     auto output = inference(word + L"。");
//                 //     auto processed = post_process(word + L"。", output);
//                 //     std::wstring this_hinshi = !processed.second.empty() ? processed.second.front() : L"名詞";
//                 //     out_hinshi_list.back() = this_hinshi;
//                 //     prereplaced = true;
//                 //     continue;
//                 // }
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

std::vector<std::wstring> InferKeiYomiBERT::search_hira(const std::vector<std::wstring>& japa_list, const total_D_type& total_D, const total_D_type* user_D, bool prior_user_dict) {
    std::vector<std::wstring> out_hira_list;
    //////print("search_hira called");

    for (const auto& ja : japa_list) {
        std::wstring hira;
        const std::string ja_str = wstr_to_utf8(ja);
        if (total_D.find(ja) != total_D.end()) {
            //////print("contains!!",ja_str);
            // const auto& hira_infos = total_D[ja];
            auto it = total_D.find(ja);
            const auto& hira_infos = it->second;
            //////print("hira_infos get");
            if (hira_infos.size() == 0) {
                hira = L"▁";
            } else {
                // hira = L"▁";
                hira = std::get<0>(hira_infos[0]);
                // for (const auto& [k, v] : hira_infos.items()) {
                //     //v[3] で先頭（最優先順位）の要素を取得
                //     //////print("loop1");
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
            // //////print("not contains!!");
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
                //     //////print("loop2");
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