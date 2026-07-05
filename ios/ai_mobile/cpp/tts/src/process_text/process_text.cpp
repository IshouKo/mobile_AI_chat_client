#include "process_text.h"

std::wstring hankaku_filter(const std::wstring& text) {
    std::unordered_map<wchar_t, wchar_t> hankaku_map;
    
    // 全角記号・英数字を半角に変換
    for (int i = 0; i < 94; ++i) {
        hankaku_map[static_cast<wchar_t>(0xFF01 + i)] = static_cast<wchar_t>(0x21 + i);
    }

    // 全角スペースを半角スペースに変換
    hankaku_map[static_cast<wchar_t>(0x3000)] = static_cast<wchar_t>(0x20);

    std::wstring result = text;
    for (wchar_t& c : result) {
        auto it = hankaku_map.find(c);
        if (it != hankaku_map.end()) {
            c = it->second;
        }
    }
    return result;
}

std::wstring replace_kigou(const std::wstring& text) {
    std::wstring result = text;
    std::wstring nglist[] = { L"&", L"+", L"..." };
    std::wstring replacements[] = { L"あんど", L"ぷらす", L"てんてんてん" };

    for (int i = 0; i < sizeof(nglist) / sizeof(nglist[0]); ++i) {
        size_t pos = result.find(nglist[i]);
        while (pos != std::wstring::npos) {
            result.replace(pos, nglist[i].length(), replacements[i]);
            pos = result.find(nglist[i], pos + replacements[i].length());
        }
    }

    return result;
}

std::wstring delete_between(const std::wstring& texts, const std::wstring& list_1, const std::wstring& list_2) {
    int cnt = 0;
    std::wstring res;
    for (wchar_t s : texts) {
        if (list_1.find(s) != std::wstring::npos) {
            cnt++;
        }
        if (list_2.find(s) != std::wstring::npos) {
            cnt--;
            continue;
        }
        if (cnt == 0) {
            res += s;
        }
    }
    return res;
}

std::wstring replace_to_space(const std::wstring& text) {
    static const std::unordered_set<wchar_t> replace_chars = {
        L'[', L'{', L'<', L'(', L'「', L'｛', L'【', L'『', L'（', L'［', L'〈', L'《', L'〔', L'«', L'‹', L'〘', L'〚', L'・', L'|', L' ',
        L']', L'}', L'>', L')', L'」', L'｝', L'】', L'』', L'）', L'］', L'〉', L'》', L'〕', L'»', L'›', L'〙', L'〛'
    };

    std::wstring result = text;
    for (wchar_t& c : result) {
        if (replace_chars.count(c)) {
            c = L'、';
        }
    }
    return result;
}

ProcessText::ProcessText(const std::shared_ptr<Dicts> dicts_, const json hp_)
    : dicts(dicts_)
    , hp(hp_)
{
    keitaiso_mode = hp["keitaiso_mode"].get<std::string>();
    if (keitaiso_mode == "keibert") {
        kanji2hiraer = std::make_shared<Kanji2hiraerKeibert>(this->dicts,this->hp);//hp["vocoderfast"]["config_path"].get<std::string>());
    }
    else if (keitaiso_mode == "keiyomi") {
        kanji2hiraer = std::make_shared<Kanji2hiraerKeiyomi>(this->dicts,this->hp);//hp["vocoderfast"]["config_path"].get<std::string>());
    }
    //print("ProcessText constructor called");
    japa_vocab_size = dicts->japa_D.size();
    alpha_yomi_vocab_size = dicts->alpha_yomi_D.size();
    yomi_vocab_size = dicts->yomi_D.size();
    hinshi_vocab_size = dicts->hinshi_D.size();
    pitch_vocab_size = dicts->pitch_D.size();
}

std::tuple<CustomTensor<int64_t>, CustomTensor<int64_t>, CustomTensor<int64_t>,
    CustomTensor<int64_t>, CustomTensor<int64_t>, CustomTensor<int64_t>,
    CustomTensor<int64_t>, std::vector<std::wstring>, std::vector<std::wstring>, std::vector<std::wstring>,
    std::vector<std::wstring>> ProcessText::prepare_input(std::wstring& text,
                                                        const std::wstring& emotion,
                                                        bool return_info)
{
    //print("prepare_input called");
        ////print("text : ",text);

        //20250604add LLMが指定した特殊読みケースを検出
        text = parse_phonetic_xml_add_to_user_D(text,dicts);

        //process_pre TODO
        text = process_pre(text);

        // kanji2hiraer
        std::vector<std::wstring> japa_list, hira_list, hinshi_list, roma_list, taco_list;
        std::tie(japa_list, hira_list, hinshi_list) = kanji2hiraer->yomu(text);
        std::wstring hira = join(hira_list,L"*");

        //word checker TODO
        std::tie(japa_list, hira_list, hinshi_list) = word_checker(japa_list,hira_list,hinshi_list);

        // make_taco_list hira2roma TODO
        taco_list = make_taco_list(japa_list,hira_list);
        for (auto h:taco_list){
            //print("taco : ",wstr_to_utf8(h));
            std::wstring ro = conv.hira2roma(h);
            roma_list.push_back(ro);
        }
        std::wstring roma = join(roma_list,L"*");
        
        //std::wstring roma = L"kyou*wa*totemo*teNki*ga*yoi*node*,*saNpo*ni*dekake*tai*desu*.";
        roma_list = split(roma, L"*");
        for (auto ro : roma_list){
            print("ro : ", wstr_to_utf8(ro));
        }

        // get tensor 
        CustomTensor<int64_t> hira_array = get_index(roma,dicts->alpha_yomi_D); //(batch,timesteps)
        ////print("hira_array",hira_array.shape());
        CustomTensor<int64_t> japa_array = get_japa_with_pad(japa_list,roma_list,dicts->japa_D);
        ////print("japa_array",japa_array.shape());
        CustomTensor<int64_t> hinshi_array = get_hinshi_with_pad(hinshi_list,roma_list,dicts->hinshi_D);
        ////print("hinshi_array",hinshi_array.shape());
        // //print("hria_array : ",hira_array);
        // //print("japa_array : ",japa_array);
        // //print("hinshi_array : ",hinshi_array);

        CustomTensor<int64_t> pitch_array = get_dict_pitch(japa_list,hira_list,roma_list,dicts->total_D,dicts->pitch_D,&dicts->user_D); //(batch,pitch_dim,timesteps)
        ////print("pitch_array",pitch_array.shape());
        CustomTensor<int64_t> acc_array = get_acc_pitch(japa_list,hira_list,roma_list,dicts->total_D,dicts->pitch_D,&dicts->user_D);
        ////print("acc_array",acc_array.shape());
        CustomTensor<int64_t> segment = ones_like(hira_array);

        // emo_array = None
        // if emotion is not None:
        //     emo_array = get_emo_array(emotion,self.dicts.emo_D)
        CustomTensor<int64_t> emo_array;

        return std::make_tuple(japa_array, hira_array, hinshi_array, pitch_array, acc_array,
                                emo_array, segment, japa_list, hira_list, hinshi_list, roma_list);
}


// std::wstring ProcessText::remove_emoji(const std::wstring& text) {
//     std::wregex emoji_p(L"\\p{Emoji_Presentation=Yes}+");  
//     std::wstring replacement = L"[emoji]";
//     return std::regex_replace(text, emoji_p, replacement);
// }

std::wstring ProcessText::process_pre(const std::wstring& text) {
    // 改行を削除
    std::wstring cleaned_text = text;
    cleaned_text.erase(std::remove_if(cleaned_text.begin(), cleaned_text.end(),
        [](wchar_t c) { return c == L'\n' || c == L'\r'; }), cleaned_text.end());

    std::wstring processed_text = hankaku_filter(cleaned_text);
    processed_text = replace_to_space(processed_text);

    if (!processed_text.empty() && processed_text[0] == L'、') {
        processed_text = processed_text.substr(1);
    }

    //processed_text = replace_kigou(processed_text);

    if (!processed_text.empty() && processed_text.back() != L'。' &&
        processed_text.back() != L'?' && processed_text.back() != L'、') {
        processed_text += L'。';
    }

    return processed_text;
}

std::tuple<std::vector<std::wstring>, std::vector<std::wstring>, std::vector<std::wstring>> ProcessText::word_checker(
                                                                 std::vector<std::wstring>& japa_list, 
                                                                 std::vector<std::wstring>& hira_list, 
                                                                 std::vector<std::wstring>& hinshi_list) {
    std::vector<std::wstring> out_japa_list;
    std::vector<std::wstring> out_hira_list;
    //print("word_checker called");
    std::wregex ng_p(L"[^\\u30A1-\\u30FF。、?？！ー「」]+");
    std::wsmatch match;

    for (size_t idx = 0; idx < japa_list.size(); ++idx) {
        const std::wstring& this_japa = japa_list[idx];
        const std::wstring& this_hira = hira_list[idx];
        if (this_hira.empty() || std::regex_search(this_hira, match, ng_p)) {
            continue;
        }
        else if (this_japa == L"w") {
            out_hira_list.push_back(L"、");
            out_japa_list.push_back(L"、");
        }
        else {
            out_hira_list.push_back(this_hira);
            out_japa_list.push_back(this_japa);
        }

        // If japa is longer than hira, forcibly adjust japa's length to match hira's length
        if (out_japa_list.back().length() > conv.hira2roma(out_hira_list.back()).length()) {
            //print("japa hira length error !!!!!");
            out_japa_list.back().resize(out_hira_list.back().length());
        }
    }

    if (out_hira_list.empty()) {
        out_hira_list.push_back(L"。");
        if (out_japa_list.empty()) {
            out_japa_list.push_back(L"。");
        }
        if (hinshi_list.empty()) {
            hinshi_list.push_back(L"記号");
        }
    }
    else if (out_hira_list.back() != L"。" && out_hira_list.back() != L"、" && out_hira_list.back() != L"?") {
        out_hira_list.push_back(L"。");
        out_japa_list.push_back(L"。");
        hinshi_list.push_back(L"記号");
    }

    return std::make_tuple(out_japa_list, out_hira_list, hinshi_list);
}