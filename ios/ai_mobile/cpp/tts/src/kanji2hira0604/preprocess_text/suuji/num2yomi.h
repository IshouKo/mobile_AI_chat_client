#ifndef NUM2YOMI_H
#define NUM2YOMI_H
#pragma once
#include <iostream>
#include <string>
#include <text_utils.h>
#include <algorithm>

std::wstring thousand_to_hira(wchar_t n);
std::wstring hundred_to_hira(wchar_t n);
std::wstring ten_to_hira(wchar_t n);
std::wstring num_to_hira(const std::wstring& n, bool simple = false, bool ignore_zero = false);

std::wstring num2yomi_cell(const std::wstring& num, int level, bool last_simple = false);

std::wstring dot_yomi(const std::wstring& num);

std::wstring num2yomi(const std::wstring& num, bool simple = false, bool last_simple = false, bool last_kanji = false, bool onekanji = false);

#endif // NUM2YOMI_H