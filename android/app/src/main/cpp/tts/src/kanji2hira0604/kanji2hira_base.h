#ifndef KANJI2HIRA_BASE_H
#define KANJI2HIRA_BASE_H
#include <string>
#include <vector>

class Kanji2hiraerBase {
public:
    virtual ~Kanji2hiraerBase() = default;

    virtual void load_model(const std::string& keibert_checkpoint_path = "", const std::string& yomibert_checkpoint_path = "", const std::string& device = "cpu") = 0;
    // virtual void load_model(const std::string& keiyomi_bert_checkpoint_path = "", const std::string& device = "cpu") = 0;
    virtual std::tuple<std::vector<std::wstring>, std::vector<std::wstring>, std::vector<std::wstring>> yomu(std::wstring& text, bool yomi_bert = true, bool return_hinshi = false) = 0;
};

#endif //KANJI2HIRA_BASE_H