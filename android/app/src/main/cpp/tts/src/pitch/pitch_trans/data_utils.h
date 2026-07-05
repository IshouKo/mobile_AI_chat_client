#include <iostream>
#include <string>
#include <vector>
#include <unordered_map>
#include <dict_class.h>
#include <vector_utils.h>

// inline torch::Tensor get_index(const std::wstring& x, const json& d, bool one_hot = false) {

//     std::vector<int64_t> index_list;
//     for (const wchar_t& xx : x) {
//         std::wstring xx_wstr(1,xx);
//         index_list.push_back((int64_t)accessDictInt(d, wstr_to_utf8(xx_wstr)));
//     }

//     torch::Tensor index_array = torch::tensor(index_list, torch::kLong);

//     if (one_hot) {
//         size_t dictSize = d.size();
//         torch::Tensor eyeTensor = torch::eye(dictSize);
//         index_array = eyeTensor.index({index_array}).to(torch::kFloat32).t();
//         return index_array;
//     } else {
//         return index_array;
//     }
// }

inline CustomTensor<int64_t> get_index(const std::wstring& x, const normal_D_type& d, bool one_hot = false) {
    std::vector<int64_t> index_list;
    for (const wchar_t& xx : x) {
        std::wstring xx_wstr(1,xx);
        index_list.push_back(accessDictInt(d, xx_wstr));
    }

    if (one_hot) {
        size_t dictSize = d.size();
        std::vector<int64_t> one_hot_data(dictSize * index_list.size(), 0); // Initialize all to 0
        for (size_t i = 0; i < index_list.size(); ++i) {
            if (index_list[i] < static_cast<int64_t>(dictSize)) {
                one_hot_data[i * dictSize + index_list[i]] = 1;
            }
        }
        return CustomTensor<int64_t>(one_hot_data, {static_cast<int64_t>(index_list.size()), static_cast<int64_t>(dictSize)});
    } else {
        return CustomTensor<int64_t>(index_list, {static_cast<int64_t>(index_list.size())});
    }
}

// inline torch::Tensor get_japa_with_pad(const std::vector<std::wstring>& japa_list,
//                                const std::vector<std::wstring>& hira_list,
//                                const json& japa_D,
//                                bool one_hot = false) {
//     std::vector<int64_t> index_list;

//     for (size_t i = 0; i < hira_list.size(); ++i) {
//         for (const wchar_t& ja : japa_list[i]) {
//             std::wstring ja_wstr(1, ja);
//             index_list.push_back((int64_t)accessDictInt(japa_D, wstr_to_utf8(ja_wstr)));
//         }

//         // Calculate the difference in sizes between hira_list[i] and japa_list[i]
//         int64_t size_diff = hira_list[i].size() - japa_list[i].size();

//         // Ensure size_diff is non-negative before inserting elements
//         if (size_diff > 0) {
//             index_list.insert(index_list.end(), size_diff, (int64_t)accessDictInt(japa_D, "▁"));
//         }

//         if (i + 1 < hira_list.size()) {
//             index_list.push_back((int64_t)accessDictInt(japa_D, "▁"));
//         }
//     }

//     torch::Tensor index_array = torch::tensor(index_list, torch::kLong);

//     if (one_hot) {
//         size_t dictSize = japa_D.size();
//         torch::Tensor eyeTensor = torch::eye(dictSize);
//         index_array = eyeTensor.index({ index_array }).to(torch::kFloat32).t();
//         return index_array;
//     } else {
//         return index_array;
//     }
// }

inline CustomTensor<int64_t> get_japa_with_pad(const std::vector<std::wstring>& japa_list,
                               const std::vector<std::wstring>& hira_list,
                               const normal_D_type& japa_D,
                               bool one_hot = false) {
    std::vector<int64_t> index_list;

    for (size_t i = 0; i < hira_list.size(); ++i) {
        std::wstring ja = japa_list[i];
        size_t hira_len = hira_list[i].size();
        size_t ja_len = ja.size();

        if (hira_len < ja_len) {
            ja = ja.substr(0, hira_len);
        }

        for (wchar_t c : ja) {
            std::wstring wstr(1, c);
            index_list.push_back((int64_t)accessDictInt(japa_D, wstr));
        }

        int64_t pad_count = hira_len > ja_len ? hira_len - ja_len : 0;
        for (int64_t j = 0; j < pad_count; ++j) {
            index_list.push_back((int64_t)accessDictInt(japa_D, L"▁"));
        }

        if (i + 1 < hira_list.size()) {
            index_list.push_back((int64_t)accessDictInt(japa_D, L"*"));
        }
    }

    if (one_hot) {
        size_t dictSize = japa_D.size();
        std::vector<int64_t> one_hot_data(dictSize * index_list.size(), 0);
        for (size_t i = 0; i < index_list.size(); ++i) {
            if (index_list[i] < static_cast<int64_t>(dictSize)) {
                one_hot_data[i * dictSize + index_list[i]] = 1;
            }
        }
        return CustomTensor<int64_t>(one_hot_data, {static_cast<int64_t>(dictSize), static_cast<int64_t>(index_list.size())});
    } else {
        return CustomTensor<int64_t>(index_list, {static_cast<int64_t>(index_list.size())});
    }
}

// inline torch::Tensor get_hinshi_with_pad(const std::vector<std::wstring>& hinshi_list,
//                                   const std::vector<std::wstring>& hira_list,
//                                   const json& hinshi_D,
//                                   bool one_hot = false) {
//     std::vector<int64_t> index_list;

//     for (size_t i = 0; i < hira_list.size(); ++i) {
//         index_list.push_back((int64_t)accessDictInt(hinshi_D, wstr_to_utf8(hinshi_list[i])));
//         index_list.insert(index_list.end(), hira_list[i].size() - 1, (int64_t)accessDictInt(hinshi_D, "▁"));

//         if (i + 1 < hira_list.size()) {
//             index_list.push_back((int64_t)accessDictInt(hinshi_D, "▁"));
//         }
//     }

//     torch::Tensor index_array = torch::tensor(index_list, torch::kLong);

//     if (one_hot) {
//         size_t dictSize = hinshi_D.size();
//         torch::Tensor eyeTensor = torch::eye(dictSize);
//         index_array = eyeTensor.index({ index_array }).to(torch::kFloat32).t();
//         return index_array;
//     } else {
//         return index_array;
//     }
// }

inline CustomTensor<int64_t> get_hinshi_with_pad(const std::vector<std::wstring>& hinshi_list,
                                  const std::vector<std::wstring>& hira_list,
                                  const normal_D_type& hinshi_D,
                                  bool one_hot = false) {
    std::vector<int64_t> index_list;

    for (size_t i = 0; i < hira_list.size(); ++i) {
        size_t hira_len = hira_list[i].size();
        index_list.push_back((int64_t)accessDictInt(hinshi_D, hinshi_list[i]));

        for (size_t j = 1; j < hira_len; ++j) {
            index_list.push_back((int64_t)accessDictInt(hinshi_D, L"▁"));
        }

        if (i + 1 < hira_list.size()) {
            index_list.push_back((int64_t)accessDictInt(hinshi_D, L"*"));
        }
    }

    if (one_hot) {
        size_t dictSize = hinshi_D.size();
        std::vector<int64_t> one_hot_data(dictSize * index_list.size(), 0);
        for (size_t i = 0; i < index_list.size(); ++i) {
            if (index_list[i] < static_cast<int64_t>(dictSize)) {
                one_hot_data[i * dictSize + index_list[i]] = 1;
            }
        }
        return CustomTensor<int64_t>(one_hot_data, {static_cast<int64_t>(dictSize), static_cast<int64_t>(index_list.size())});
    } else {
        return CustomTensor<int64_t>(index_list, {static_cast<int64_t>(index_list.size())});
    }
}

inline CustomTensor<int64_t> get_acc_pitch(
    std::vector<std::wstring>& j_list, 
    std::vector<std::wstring>& h_list, 
    std::vector<std::wstring>& r_list, 
    total_D_type& D, 
    normal_D_type& pitch_D, 
    total_D_type* user_D=nullptr) 
    {
    std::vector<std::wstring> p_list;
    for (size_t i = 0; i < j_list.size(); ++i) {
        std::wstring this_j = j_list[i];
        std::wstring this_h = h_list[i];
        std::wstring this_r = r_list[i];
        std::wstring p;

        auto findPitch = [&](const total_D_type& dict) -> std::wstring {
            auto it = dict.find(this_j);
            if (it != dict.end()) {
                for (const auto& tuple : it->second) {
                    if (std::get<0>(tuple) == this_h) {
                        std::string p_str = std::get<2>(tuple); // get acc_pitch element
                        if (!p_str.empty()) {
                            return utf8_to_wstr(p_str);
                        }
                    }
                }
            }
            return std::wstring(L"").append(this_r.length(), L'▁');
        };

        p = findPitch(D);

        if (user_D) {
            std::wstring user_p = findPitch(*user_D);
            if (!user_p.empty() && user_p != std::wstring(this_r.length(), L'▁')) {
                p = user_p;
            }
        }

        // Adjust pitch string length to match the reading string length
        if (p.length() > this_r.length()) {
            p = p.substr(0, this_r.length());
        } else if (p.length() < this_r.length()) {
            size_t pad_len = this_r.length() - p.length();
            p.append(pad_len, L'▁');
        }

        p_list.push_back(p);
    }

    // Create a custom join function here
    std::wstring pitch = join(p_list, L"*");
    print("acc_pitch: ",wstr_to_utf8(pitch),pitch.size());

    // Assuming accessDict function exists and is implemented appropriately
    std::vector<int64_t> index_list;
    for (const wchar_t& p : pitch) {
        std::wstring p_wstr(1,p);
        index_list.push_back((int64_t)accessDictInt(pitch_D, p_wstr));
    }

    // Convert the vector to a Torch tensor and return
    return CustomTensor<int64_t>(index_list, {static_cast<int64_t>(index_list.size())});
}

inline CustomTensor<int64_t> get_dict_pitch(
    std::vector<std::wstring>& j_list, 
    std::vector<std::wstring>& h_list, 
    std::vector<std::wstring>& r_list, 
    total_D_type& D, 
    normal_D_type& pitch_D, 
    total_D_type* user_D=nullptr) 
    {
    std::vector<std::wstring> p_list;
    for (size_t i = 0; i < j_list.size(); ++i) {
        std::wstring this_j = j_list[i];
        std::wstring this_h = h_list[i];
        std::wstring this_r = r_list[i];
        std::wstring p;

        auto findPitch = [&](const total_D_type& dict) -> std::wstring {
            auto it = dict.find(this_j);
            if (it != dict.end()) {
                for (const auto& tuple : it->second) {
                    if (std::get<0>(tuple) == this_h) {
                        std::string p_str = std::get<1>(tuple); // get dict_pitch element
                        if (!p_str.empty()) {
                            return utf8_to_wstr(p_str);
                        }
                    }
                }
            }
            return std::wstring(L"").append(this_r.length(), L'▁');
        };

        p = findPitch(D);

        if (user_D) {
            std::wstring user_p = findPitch(*user_D);
            if (!user_p.empty() && user_p != std::wstring(this_r.length(), L'▁')) {
                p = user_p;
            }
        }

        // Adjust pitch string length to match the reading string length
        if (p.length() > this_r.length()) {
            p = p.substr(0, this_r.length());
        } else if (p.length() < this_r.length()) {
            size_t pad_len = this_r.length() - p.length();
            p.append(pad_len, L'▁');
        }

        p_list.push_back(p);
    }

    // Create a custom join function here
    std::wstring pitch = join(p_list, L"*");
    print("dict_pitch : ",wstr_to_utf8(pitch),pitch.size());

    // Assuming accessDict function exists and is implemented appropriately
    std::vector<int64_t> index_list;
    for (const wchar_t& p : pitch) {
        std::wstring p_wstr(1,p);
        index_list.push_back((int64_t)accessDictInt(pitch_D, p_wstr));
    }

    // Convert the vector to a Torch tensor and return
    return CustomTensor<int64_t>(index_list, {static_cast<int64_t>(index_list.size())});
}