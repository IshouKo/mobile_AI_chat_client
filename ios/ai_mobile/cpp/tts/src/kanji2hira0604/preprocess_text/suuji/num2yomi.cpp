#include "num2yomi.h"
#include <print.h>

std::wstring thousand_to_hira(wchar_t n) {
    switch(n) {
        case L'1': return L"イッセン";
        case L'2': return L"ニセン";
        case L'3': return L"サンゼン";
        case L'4': return L"ヨンセン";
        case L'5': return L"ゴセン";
        case L'6': return L"ロクセン";
        case L'7': return L"ナナセン";
        case L'8': return L"ハッセン";
        case L'9': return L"キュウセン";
        case L'0': return L"";
        default: return L"";
    }
}

std::wstring hundred_to_hira(wchar_t n) {
    switch(n) {
        case L'1': return L"ヒャク";
        case L'2': return L"ニヒャク";
        case L'3': return L"サンビャク";
        case L'4': return L"ヨンヒャク";
        case L'5': return L"ゴヒャク";
        case L'6': return L"ロッピャク";
        case L'7': return L"ナナヒャク";
        case L'8': return L"ハッピャク";
        case L'9': return L"キュウヒャク";
        case L'0': return L"";
        default: return L"";
    }
}

std::wstring ten_to_hira(wchar_t n) {
    switch(n) {
        case L'1': return L"ジュウ";
        case L'2': return L"ニジュウ";
        case L'3': return L"サンジュウ";
        case L'4': return L"ヨンジュウ";
        case L'5': return L"ゴジュウ";
        case L'6': return L"ロクジュウ";
        case L'7': return L"ナナジュウ";
        case L'8': return L"ハチジュウ";
        case L'9': return L"キュウジュウ";
        case L'0': return L"";
        default: return L"";
    }
}

std::wstring num_to_hira(const std::wstring& n, bool simple, bool ignore_zero) {
    wchar_t first_char = n[0];
    if (simple) {
        switch(first_char) {
            case L'1': return L"イチ";
            case L'2': return L"ニイ";
            case L'3': return L"サン";
            case L'4': return L"ヨン";
            case L'5': return L"ゴオ";
            case L'6': return L"ロク";
            case L'7': return L"ナナ";
            case L'8': return L"ハチ";
            case L'9': return L"キュウ";
            case L'0': return ignore_zero ? L"" : L"ゼロ";
            default: return L"";
        }
    } else {
        switch(first_char) {
            case L'1': return L"イチ";
            case L'2': return L"ニ";
            case L'3': return L"サン";
            case L'4': return L"ヨン";
            case L'5': return L"ゴ";
            case L'6': return L"ロク";
            case L'7': return L"ナナ";
            case L'8': return L"ハチ";
            case L'9': return L"キュウ";
            case L'0': return L"";
            default: return L"";
        }
    }
}

// inline std::wstring num2yomi_cell(const std::wstring& num, int level, bool last_simple = false) {
//     std::wstring output = L"";
//     for (size_t i = num.size(); i > 0; --i) {
//         std::wstring out;
//         if (i == 1) {
//             if (last_simple) {
//                 out = num_to_hira(num.substr(i - 1,1), true, true);
//             } else {
//                 out = num_to_hira(num.substr(i - 1,1));
//             }
//         } else if (i == 2) {
//             out = ten_to_hira(num.substr(i - 1,1));
//         } else if (i == 3) {
//             out = hundred_to_hira(num.substr(i - 1,1));
//         } else if (i == 4) {
//             out = thousand_to_hira(num.substr(i - 1,1));
//         }
//         output += out;
//     }
//     if (!output.empty()) {
//         if (level == 1) {
//             output += L"マン";
//         } else if (level == 2) {
//             output += L"オク";
//         } else if (level == 3) {
//             output += L"チョウ";
//         }
//     }
//     return output;
// }

std::wstring num2yomi_cell(const std::wstring& num, int level, bool last_simple) {
    print("level",level);
    std::wstring output = L"";
    for (int i = num.length() - 1; i >= 0; --i) {
        std::wstring out = L"";
        int reverseIndex = num.length() - 1 - i;
        switch (reverseIndex) {
            case 0:
                if (last_simple) {
                    out = num_to_hira(num.substr(i, 1), true, true);
                } else {
                    out = num_to_hira(num.substr(i, 1));
                }
                break;
            case 1:
                out = ten_to_hira(num[i]);
                break;
            case 2:
                out = hundred_to_hira(num[i]);
                break;
            case 3:
                out = thousand_to_hira(num[i]);
                break;
            default:
                // Handle error or unexpected case
                break;
        }
        output = out + output;
    }

    if (!output.empty()) {
        switch (level) {
            case 1:
                output += L"マン";
                break;
            case 2:
                output += L"オク";
                break;
            case 3:
                output += L"チョウ";
                break;
            // Add more cases if needed for larger numbers
            default:
                break;
        }
    }

    return output;
}

std::wstring dot_yomi(const std::wstring& num) {
    std::wstring result;
    std::vector<std::wstring> numParts = split(num, L".");
    
    if (numParts.size() == 2) {
        std::wstring pre = numParts[0];
        std::wstring post = numParts[1];
        std::wstring pre_yomi = num2yomi(pre, false, true);
        pre_yomi = replace_all(pre_yomi, L"ゼロ", L"レイ");

        std::wstring post_yomi;
        if (std::count(post.begin(), post.end(), L'0') > 5 || post.size() == 1) {
            post_yomi = num2yomi(post, false);
        } else {
            post_yomi = num2yomi(post, true);
            post_yomi = replace_all(post_yomi, L"ゼロ", L"レイ");
        }
        result = pre_yomi + L"テン" + post_yomi;
        result = replace_all(result, L"チテン", L"ッテン");
    } else if (numParts.size() > 2) {
        std::wstring pre = numParts[0];
        std::wstring post = numParts[numParts.size() - 1];
        std::vector<std::wstring> mids(numParts.begin() + 1, numParts.end() - 1);

        std::wstring pre_yomi = num2yomi(pre, false, true);

        std::wstring post_yomi;
        if (std::count(post.begin(), post.end(), L'0') > 3 || post.size() == 1) {
            post_yomi = num2yomi(post, false);
        } else {
            post_yomi = num2yomi(post, true);
        }
        
        std::vector<std::wstring> mid_yomis;
        for (const std::wstring& m : mids) {
            mid_yomis.push_back(num2yomi(m, false, true));
        }

        std::wstring outs = pre_yomi;
        for (const std::wstring& mid_yomi : mid_yomis) {
            outs += L"テン" + mid_yomi;
        }
        outs += L"テン" + post_yomi;
        result = replace_all(outs, L"チテン", L"ッテン");
    }

    return result;
}

// std::wstring num2yomi(const std::wstring& num, bool simple, bool last_simple, bool last_kanji, bool onekanji) {
//     // Handle the case where all characters in num are zeros
//     if (std::all_of(num.begin(), num.end(), [](wchar_t ch) { return ch == L'0'; })) {
//         simple = true;
//     }

//     std::wstring output;
//     if (simple) {
//         // Process each digit individually in simple mode
//         for (wchar_t ch : num) {
//             output += num_to_hira(std::wstring(1, ch), true);
//         }
//     } else {
//         // Handle numbers with decimal points
//         if (num.find(L'.') != std::wstring::npos) {
//             output = dot_yomi(num);
//         } else if (num.find(L',') != std::wstring::npos) {
//             // Split the number on commas and process each segment
//             std::vector<std::wstring> segments = split(num, L",");
//             for (auto& segment : segments) {
//                 output += num2yomi(segment, false, last_simple, false, false);
//             }
//         } else {
//             // Process large numbers without commas
//             std::wstring cleanedNum = num;
//             //std::replace(cleanedNum.begin(), cleanedNum.end(), L',', L'');
//             cleanedNum = replace_all(cleanedNum,L",",L"");
//             int len = cleanedNum.length();
//             int levels = (len + 3) / 4;
//             for (int i = 0; i < levels; ++i) {
//                 int start = std::max(0, len - 4 * (i + 1));
//                 int end = len - 4 * i;
//                 std::wstring part = cleanedNum.substr(start, end - start);
//                 output = num2yomi_cell(part, i, (i == levels - 1) && last_simple) + output;
//             }
//         }

//         // Adjust output for special cases
//         if (onekanji && !output.empty() && output.substr(0, 2) == L"イチ") {
//             output = output.substr(2);
//         }

//         if (output.substr(0, 2) == L"イッ") {
//             if (output.find(L"マン") == std::wstring::npos) {
//                 output = output.substr(2);
//             }
//         }
//     }

//     return output;
// }

std::wstring num2yomi(const std::wstring& num, bool simple, bool last_simple, bool last_kanji, bool onekanji) {
    // Handle the case where all characters in num are zeros
    if (std::all_of(num.begin(), num.end(), [](wchar_t ch) { return ch == L'0'; })) {
        simple = true;
    }
    
    if (simple) {
        // Process each digit individually in simple mode
        std::wstring output;
        for (size_t i = 0; i < num.length(); ++i) {
            output += num_to_hira(std::wstring(1, num[i]), true);
        }
        return output;
    } else {
        // Handle numbers with decimal points
        if (num.find(L'.') != std::wstring::npos) {
            return dot_yomi(num);
        } 

        else if (num.find(L',') != std::wstring::npos) {
            std::vector<std::wstring> segments = split(num, L",");

            // Pythonと完全一致させる: 最後のセグメントが3桁なら → カンマを除いて一括処理
            if (segments.back().length() != 3) {
                std::wstring output;
                for (size_t i = 0; i < segments.size(); ++i) {
                    if (i > 0) output += L"、";
                    output += num2yomi(segments[i], false, false, false, false);
                }
                return output;
            } else {
                std::wstring cleanedNum = replace_all(num, L",", L"");
                return num2yomi(cleanedNum, false, last_simple, last_kanji, onekanji);
            }
        }
        // Process numbers without special characters
        int split_point = (num.length() / 4) * 4;
        std::wstring num1 = num.substr(0, num.length() - split_point);
        std::wstring num2 = num.substr(num.length() - split_point);
        

        std::vector<std::wstring> nums;
        if (!num1.empty()) {
            nums.push_back(num1);
        }
        for (size_t i = 0; i < num2.length(); i += 4) {
            nums.push_back(num2.substr(i, 4));
        }

        std::reverse(nums.begin(), nums.end());

        std::wstring output;
        for (int i = static_cast<int>(nums.size()) - 1; i >= 0; --i) {
            output += num2yomi_cell(nums[i], i, last_simple); 
        }
        
        // Handle special "イッ" case
        if (output.length() >= 2 && output.substr(0, 2) == L"イッ") {
            if (output.find(L"マン") == std::wstring::npos) {
                output = output.substr(2);
            }
        }
        
        // Handle onekanji case
        if (onekanji) {
            if (output.length() >= 2 && output.substr(0, 2) == L"イチ") {
                output = output.substr(2);
            }
        }
        return output;
    }
}