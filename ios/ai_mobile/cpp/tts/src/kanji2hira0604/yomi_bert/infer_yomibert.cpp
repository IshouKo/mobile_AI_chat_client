#include "infer_yomibert.h"

InferYomiBERT::InferYomiBERT(std::shared_ptr<Dicts> dicts_, json hp_, const std::string& device)
    :dicts(dicts_)
    ,device(device) {
    print("InferYomiBERT constructor called");

    hp = hp_;
    // japa_d = dicts_->japa_D;
    // hira_d = dicts_->yomi_D;
    // hinshi_d = dicts_->hinshi_D;
    // kouho_d = dicts_->kouho_D;
    // total_d = dicts_->total_D;
    // user_d = dicts_->user_D;
    src_vocab_size = dicts->japa_D.size();
    trg_vocab_size = dicts->yomi_D.size();
    hinshi_vocab_size = dicts->hinshi_D.size();
    pad_idx = (int64_t)dicts->japa_D[L"<PAD>"];
    kouho_pad_idx = (int64_t)dicts->yomi_D[L"▁"];
    }

void InferYomiBERT::load_model(const std::string& ckpt_path, const std::string& ckpt_path_kouho, const std::string& device){
    print("InferYomiBERT load_model called");
    model.reset(); // Clear the existing model if any
    model.reset(new Ort::YomiBERTSessionHandler(ckpt_path.c_str()));
    model_kouho.reset(); // Clear the existing model if any
    model_kouho.reset(new Ort::YomiBERTKouhoSessionHandler(ckpt_path_kouho.c_str()));
    print("Model loaded successfully");
}

std::pair<std::vector<float>, std::vector<float>> InferYomiBERT::get_embed_mask(const std::wstring& kouho) {
    // print("get_embed_mask called");
    int this_len = kouho.size();
    // print("this_len",this_len);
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
        //     print("a:",a[i],"b:",b[i]);
        // }

        return mask;
    }
}

std::tuple<CustomTensor<int64_t>,CustomTensor<int64_t>,
            CustomTensor<float>,CustomTensor<float>,
            CustomTensor<int64_t>,CustomTensor<int64_t>> InferYomiBERT::make_input_tensor(const std::vector<std::wstring>& japa_list, 
                                                                            const std::vector<std::wstring>& hira_list, 
                                                                            const std::vector<std::wstring>& hinshi_list)
{
    print("make_input_tensor called");
    size_t japa_max = std::max_element(japa_list.begin(), japa_list.end(), [](const std::wstring& a, const std::wstring& b) {
        return a.size() < b.size();
    })->size();
    //print("japa_max : ",japa_max);
    std::vector<int64_t> segment_list(japa_list.size(), 1);
    std::vector<std::vector<int64_t>> japa_idx_list;
    std::vector<int64_t> src_onkun_idx_list;
    std::vector<std::vector<float>> src_mask1_padded(japa_list.size(), std::vector<float>(japa_max, 0.0));
    std::vector<std::vector<float>> src_mask2_padded(japa_list.size(), std::vector<float>(japa_max, 0.0));
    std::vector<int64_t> hinshi_idx_list;

    for (size_t i = 0; i < japa_list.size(); ++i) {
        const std::wstring& ja = japa_list[i];
        const std::wstring& hi = hira_list[i];
        auto ja_str = wstr_to_utf8(ja);
        auto hi_str = wstr_to_utf8(hi);
        std::vector<int64_t> japa_idx_row;
        for (const wchar_t& ja_ : ja) {
            std::wstring ja_wstr(1,ja_);
            // auto idx = accessDictInt(japa_d, wstr_to_utf8(ja_wstr));
            // print("idx",idx);
            japa_idx_row.push_back((int64_t)accessDictInt(dicts->japa_D, ja_wstr) + ((japa_max - ja.size()) * pad_idx));
        }
        japa_idx_row.resize(japa_max, pad_idx);
        japa_idx_list.push_back(japa_idx_row);
        hinshi_idx_list.push_back((int64_t)accessDictInt(dicts->hinshi_D, hinshi_list[i]));

        std::vector<float> src_mask1, src_mask2;
        std::tie(src_mask1, src_mask2) = get_embed_mask(ja);
        std::copy(src_mask1.begin(), src_mask1.end(), src_mask1_padded[i].begin());
        std::copy(src_mask2.begin(), src_mask2.end(), src_mask2_padded[i].begin());

        int onkun_idx;
        if (dicts->kouho_D.find(ja) != dicts->kouho_D.end()) {
            //print("kouho onkun!!!");
            onkun_idx = 1;
        } else {
            onkun_idx = 2;
            auto it = dicts->total_D.find(ja);
            if (it != dicts->total_D.end()) {
                for (const auto& tuple : it->second) {
                    if (std::get<0>(tuple) == hi) {
                        onkun_idx = std::get<3>(tuple) + 2;
                        break;
                    }
                }
            } else {
                onkun_idx = 2;
            }
        }
        src_onkun_idx_list.push_back((int64_t)onkun_idx);
    }
    // print("src_onkun_idx_list len : ",src_onkun_idx_list.size());
    // for (auto elem : src_onkun_idx_list){
    //     print(elem);
    // }
    // print("hinshi_idx_list len : ",hinshi_idx_list.size());
    // for (auto elem : hinshi_idx_list){
    //     print(elem);
    // }

    std::vector<int64_t> japa_idx_list_flatten = flattenVector(japa_idx_list);
    std::vector<float> src_mask1_padded_flatten = flattenVector(src_mask1_padded);
    std::vector<float> src_mask2_padded_flatten = flattenVector(src_mask2_padded);
    // print("japa_idx_list_flatten",japa_idx_list_flatten);
    // print(" ");
    // print("src_mask1_padded_flatten",src_mask1_padded_flatten);
    // print(" ");
    // print("src_mask2_padded_flatten",src_mask2_padded_flatten);

    // Convert to CustomTensor
    print("Convert to CustomTensor");
    CustomTensor<int64_t> japa_idx_tensor(japa_idx_list_flatten, {1, static_cast<int64_t>(japa_idx_list.size()), static_cast<int64_t>(japa_max)});
    print("11111");
    CustomTensor<int64_t> segment_tensor(segment_list, {1, static_cast<int64_t>(segment_list.size())});
    print("11111");
    CustomTensor<int64_t> hinshi_idx_tensor(hinshi_idx_list, {1, static_cast<int64_t>(hinshi_idx_list.size())});
    print("11111");
    CustomTensor<int64_t> src_onkun_idx_tensor(src_onkun_idx_list, {1, static_cast<int64_t>(src_onkun_idx_list.size())});
    print("11111");

    CustomTensor<float> src_emb_mask1_tensor(src_mask1_padded_flatten, {1, static_cast<int64_t>(src_mask1_padded.size()), static_cast<int64_t>(japa_max)});
    print("11111");
    CustomTensor<float> src_emb_mask2_tensor(src_mask2_padded_flatten, {1, static_cast<int64_t>(src_mask2_padded.size()), static_cast<int64_t>(japa_max)});
    print("11111");
    // std::vector<torch::jit::IValue> inputs;
    // inputs.push_back(japa_idx_array);
    // inputs.push_back(segment_array);
    // inputs.push_back(src_emb_mask1_array);
    // inputs.push_back(src_emb_mask2_array);
    // inputs.push_back(hinshi_idx_array);
    // inputs.push_back(src_onkun_idx_array);
    print("done");
    return std::make_tuple(japa_idx_tensor,
                            segment_tensor,
                            src_emb_mask1_tensor,
                            src_emb_mask2_tensor,
                            hinshi_idx_tensor,
                            src_onkun_idx_tensor);
    //return inputs;
}

std::tuple<CustomTensor<int64_t>,CustomTensor<int64_t>,
            CustomTensor<float>,CustomTensor<float>> InferYomiBERT::make_kouho_tensor(const std::vector<std::wstring>& kouhos, const std::wstring& ja)
{
    // print("make_kouho_tensor called");
    // print("kouho_pad_idx:",kouho_pad_idx);
    std::vector<std::vector<int64_t>> kouho_idx_list;
    std::vector<int64_t> kouho_onkun_idx_list;
    size_t kouho_max = 0;
    auto ja_str = wstr_to_utf8(ja);

    // Find maximum length of kouhos
    for (const std::wstring& kouho : kouhos) {
        kouho_max = std::max(kouho_max, kouho.size());
    }
    // print("kouho_max : ",kouho_max);

    std::vector<std::vector<float>> trg_mask1_padded(kouhos.size(), std::vector<float>(kouho_max, 0.0));
    std::vector<std::vector<float>> trg_mask2_padded(kouhos.size(), std::vector<float>(kouho_max, 0.0));

    for (size_t i = 0; i < kouhos.size(); i++) {
        const std::wstring& kouho = kouhos[i];
        auto kouho_str = wstr_to_utf8(kouho);
        std::vector<int64_t> kouho_idx;
        
        // Convert kouho to index list
        for (const wchar_t& ko__ : kouho) {
            std::wstring ko_wstr(1,ko__);
            kouho_idx.push_back((int64_t)accessDictInt(dicts->yomi_D, ko_wstr));
        }
        kouho_idx.resize(kouho_max, kouho_pad_idx);
        
        kouho_idx_list.push_back(kouho_idx);
        
        int onkun_idx = 2; // Default value
        auto ja_it = dicts->total_D.find(ja);
        if (ja_it != dicts->total_D.end()) {
            // If ja_str is found, iterate over its associated vector
            for (const auto& entry : ja_it->second) {
                // Check if the first element of the tuple matches kouho_str
                if (std::get<0>(entry) == kouho) {
                    // Found matching kouho_str, now access the integer value
                    int elem = std::get<3>(entry); // Directly access the int value
                    onkun_idx = elem + 2;
                    break; // Break after finding the first match
                }
            }
        }
        
        kouho_onkun_idx_list.push_back((int64_t)onkun_idx);

        // Get embed mask for kouho
        std::vector<float> trg_mask1, trg_mask2;
        std::tie(trg_mask1, trg_mask2) = get_embed_mask(kouho);
        std::copy(trg_mask1.begin(), trg_mask1.end(), trg_mask1_padded[i].begin());
        std::copy(trg_mask2.begin(), trg_mask2.end(), trg_mask2_padded[i].begin());
    }

    std::vector<int64_t> kouho_idx_list_flatten = flattenVector(kouho_idx_list);
    std::vector<float> trg_mask1_padded_flatten = flattenVector(trg_mask1_padded);
    std::vector<float> trg_mask2_padded_flatten = flattenVector(trg_mask2_padded);
    // torch::Tensor kouho_idx_array = torch::from_blob(kouho_idx_list_flatten.data(), {1, static_cast<long>(kouho_idx_list.size()), 1, static_cast<long>(kouho_max)}, torch::kLong).clone().to(device);
    // torch::Tensor kouho_onkun_idx_array = torch::from_blob(kouho_onkun_idx_list.data(), {1, static_cast<long>(kouho_onkun_idx_list.size())}, torch::kLong).clone().to(device);
    // torch::Tensor trg_emb_mask1_array = torch::from_blob(trg_mask1_padded_flatten.data(), {1, static_cast<long>(trg_mask1_padded.size()), 1, static_cast<long>(kouho_max)}, torch::kFloat32).clone().to(device);
    // torch::Tensor trg_emb_mask2_array = torch::from_blob(trg_mask2_padded_flatten.data(), {1, static_cast<long>(trg_mask2_padded.size()), 1, static_cast<long>(kouho_max)}, torch::kFloat32).clone().to(device);
    
    CustomTensor<int64_t> kouho_idx_tensor(
        kouho_idx_list_flatten, // The flattened data vector
        {1, static_cast<long>(kouho_idx_list.size()), 1, static_cast<long>(kouho_max)} // Shape of the tensor
    );

    // Convert kouho onkun indices to CustomTensor<int64_t>
    CustomTensor<int64_t> kouho_onkun_idx_tensor(
        kouho_onkun_idx_list, // The data vector
        {1, static_cast<long>(kouho_onkun_idx_list.size())} // Shape of the tensor
    );

    // Convert trg mask1 padded and flattened to CustomTensor<float>
    CustomTensor<float> trg_emb_mask1_tensor(
        trg_mask1_padded_flatten, // The flattened data vector
        {1, static_cast<long>(trg_mask1_padded.size()), 1, static_cast<long>(kouho_max)} // Shape of the tensor
    );

    // Convert trg mask2 padded and flattened to CustomTensor<float>
    CustomTensor<float> trg_emb_mask2_tensor(
        trg_mask2_padded_flatten, // The flattened data vector
        {1, static_cast<long>(trg_mask2_padded.size()), 1, static_cast<long>(kouho_max)} // Shape of the tensor
    );
    // std::vector<torch::jit::IValue> inputs;
    // inputs.push_back(kouho_idx_array);
    // inputs.push_back(kouho_onkun_idx_array);
    // inputs.push_back(trg_emb_mask1_array);
    // inputs.push_back(trg_emb_mask2_array);
    // print("inputs created");
    // print("kouho_idx_array",kouho_idx_array.sizes());
    // print("kouho_onkun_idx_array",kouho_onkun_idx_array.sizes());
    // print("trg_emb_mask1_array",trg_emb_mask1_array.sizes());
    // print("trg_emb_mask2_array",trg_emb_mask2_array.sizes());
    //torch::jit::IValue output;
    //auto outputs = model.get_kouho_embedding(inputs);

    //候補embedding取得のための推論実行
    //torch::Tensor kouho_embed = model.run_method("get_kouho_embedding", kouho_idx_array,kouho_onkun_idx_array,trg_emb_mask1_array,trg_emb_mask2_array).toTensor();
    // print("kouho_embed",kouho_embed);
    //auto kouho_embed = model_kouho->operator()(kouho_idx_tensor,kouho_onkun_idx_tensor,trg_emb_mask1_tensor,trg_emb_mask2_tensor,pred_out);
    return std::make_tuple(kouho_idx_tensor,
                            kouho_onkun_idx_tensor,
                            trg_emb_mask1_tensor,
                            trg_emb_mask2_tensor);
}

//複数読み候補が含まれるかの判定関数
bool InferYomiBERT::check(std::vector<std::wstring> japa_list) {
    bool judge = false;
    for (const std::wstring japa : japa_list) {
        if (dicts->kouho_D.find(japa) != dicts->kouho_D.end()) {
            judge = true;
        }
    }
    return judge;
}

std::pair<std::vector<std::wstring>,std::vector<std::wstring>> InferYomiBERT::inference(const std::vector<std::wstring>& japa_list, 
                                        const std::vector<std::wstring>& hira_list, 
                                        const std::vector<std::wstring>& hinshi_list)
{
    bool judge = check(japa_list);
    if (judge){
        print("kouho include!!!!!");
        std::vector<std::wstring> new_hira_list;
        CustomTensor<int64_t> japa,segment,hinshi,src_onkun;
        CustomTensor<float> japa_mask1,japa_mask2;
        std::tie(japa,segment,japa_mask1,japa_mask2,hinshi,src_onkun) = make_input_tensor(japa_list,hira_list,hinshi_list);
        //torch::Tensor outputs = model.forward(inputs).toTensor();
        //YomiBERT推論実行
        CustomTensor<float> output = model->operator()(japa,segment,japa_mask1,japa_mask2,hinshi,src_onkun);
        std::vector<int64_t> shape_ = output.shape();
        std::cout << "Shape: [";
        for (size_t i = 0; i < shape_.size(); i++) {
            std::cout << shape_[i] << (i < shape_.size() - 1 ? ", " : "");
        }
        std::cout << "]" << std::endl;
        //候補対象箇所だけ候補とYomiBERTの結果からモデルを実行して推論結果読みを取得
        for (int idx = 0; idx < japa_list.size(); idx++){
            const std::wstring ja = japa_list[idx];
            auto ja_str = wstr_to_utf8(ja);
            if (dicts->kouho_D.find(ja) != dicts->kouho_D.end()){
                print("候補あり",ja_str);
                std::vector<std::wstring> kouhos;
                print("kouho_d[ja_str]",dicts->kouho_D[ja].size());
                for (auto elem : dicts->kouho_D[ja]){
                    //print(elem);
                    kouhos.push_back(elem);
                }
                if (kouhos.empty()){
                    new_hira_list.push_back(hira_list[idx]);
                    continue;
                }
                CustomTensor<int64_t> kouho,kouho_onkun;
                CustomTensor<float> kouho_mask1,kouho_mask2;
                //候補モデルの入力テンソル準備
                std::tie(kouho,kouho_onkun,kouho_mask1,kouho_mask2) = make_kouho_tensor(kouhos,ja);
                //yomibert出力から対象箇所をスライス
                int64_t hidden_dim = output.shape()[2];
                print("hidden_dim",hidden_dim);
                std::vector<float> sliced_out(output.m_data.begin()+(hidden_dim*idx),output.m_data.begin()+(hidden_dim*(idx+1)));
                print("sliced_out size",sliced_out.size());
                CustomTensor<float> sliced_tensor(sliced_out,{hidden_dim});
                //候補とmatmul＝＞予測候補インデックスを取得
                CustomTensor<int64_t> pred_out = model_kouho->operator()(kouho,kouho_onkun,kouho_mask1,kouho_mask2,sliced_tensor);
                print("model_kouho done");
                int pred_idx = pred_out.m_data[0];
                print("pred_idx",pred_idx);
                // torch::Tensor out = outputs[idx].matmul(kouho_tensor);
                // out.masked_fill_(out.eq(0), std::numeric_limits<float>::min());
                // torch::Tensor argmaxed = out.softmax(0).argmax(0);
                // int pred_idx = argmaxed.item<int>();
                //予測候補文字を取得
                std::wstring pred_hira = kouhos[pred_idx];
                print("pred_hira:",wstr_to_utf8(pred_hira));
                //std::wstring pred_hira = L"";
                new_hira_list.push_back(pred_hira);
            }
            else{
                new_hira_list.push_back(hira_list[idx]);
            }
        }

        return std::make_pair(japa_list,new_hira_list);
    }
    return std::make_pair(japa_list,hira_list);
}