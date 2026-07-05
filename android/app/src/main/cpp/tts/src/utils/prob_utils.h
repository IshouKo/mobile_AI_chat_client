#ifndef PROB_UTILS_HPP
#define PROB_UTILS_HPP
#pragma once

#include <fstream>
#include <iostream>
#include <vector>
#include <string>

struct Prob {
    std::wstring src;
    std::vector<float> pitch_prob;
    std::vector<float> energy_prob;
    std::vector<float> dur_prob;
};

inline std::vector<float> readProbVector(std::ifstream& file) {
    unsigned int size;
    file.read(reinterpret_cast<char*>(&size), sizeof(size));
    std::vector<float> v(size);
    for (unsigned int i = 0; i < size; ++i) {
        file.read(reinterpret_cast<char*>(&v[i]), sizeof(float));
    }
    return v;
}

inline std::vector<Prob> readProbList(const std::string& path) {
    std::vector<Prob> probs;
    std::ifstream file(path, std::ios::binary);
    if (!file.is_open()) {
        std::cerr << "Failed to open file" << std::endl;
        return probs; // Return empty list if file cannot be opened
    }

    while (!file.eof()) {
        unsigned int src_len;
        file.read(reinterpret_cast<char*>(&src_len), sizeof(src_len));
        if(file.eof()) break; // Check for EOF
        
        std::vector<wchar_t> src_buffer(src_len / sizeof(wchar_t) + 1);
        file.read(reinterpret_cast<char*>(src_buffer.data()), src_len);
        Prob prob;
        prob.src = std::wstring(src_buffer.data(), src_buffer.size() - 1);
        prob.pitch_prob = readProbVector(file);
        prob.energy_prob = readProbVector(file);
        prob.dur_prob = readProbVector(file);

        probs.push_back(prob);
    }

    file.close();
    return probs;
}
#endif  // PROB_UTILS_HPP