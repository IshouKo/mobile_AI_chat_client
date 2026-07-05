#ifndef VECTOR_UTILS_HPP
#define VECTOR_UTILS_HPP
#pragma once

#include "text_utils.h"
#include <vector>
#include <string>
#include <fstream>
#include "print.h"
#include <cstdint>
#include <utility>
#include <locale>
#include <codecvt>
#include <unordered_set>
#include <regex>

template <typename T>
void clamp_vec(std::vector<T>& input_image, const T& min_value, const T& max_value) {
    std::transform(std::begin(input_image), std::end(input_image), std::begin(input_image),
        [&](const T& v) { return std::clamp(v, min_value, max_value); });
}

template<typename T>
std::vector<T> flattenVector(const std::vector<std::vector<T>>& nestedVector) {
    size_t totalSize = 0;
    for (const std::vector<T>& innerVector : nestedVector) {
        totalSize += innerVector.size();
    }
    
    std::vector<T> flattenedVector;
    flattenedVector.reserve(totalSize);
    
    for (const std::vector<T>& innerVector : nestedVector) {
        flattenedVector.insert(flattenedVector.end(), innerVector.begin(), innerVector.end());
    }
    
    return flattenedVector;
}

template<typename T>
std::vector<T> flattenVectorTriple(const std::vector<std::vector<std::vector<T>>>& tripleNestedVector) {
    size_t totalSize = 0;
    for (const auto& doubleNestedVector : tripleNestedVector) {
        for (const auto& innerVector : doubleNestedVector) {
            totalSize += innerVector.size();
        }
    }

    std::vector<T> flattenedVector;
    flattenedVector.reserve(totalSize);

    for (const auto& doubleNestedVector : tripleNestedVector) {
        for (const auto& innerVector : doubleNestedVector) {
            flattenedVector.insert(flattenedVector.end(), innerVector.begin(), innerVector.end());
        }
    }

    return flattenedVector;
}

inline void print_each_char(std::string str)
{
    using namespace std;

    int pos;
    unsigned char lead;
    int char_size;

    for (pos = 0; pos < (int)str.size(); pos += char_size) {

        lead = str[pos];

        if (lead < 0x80) {
            char_size = 1;
        }
        else if (lead < 0xE0) {
            char_size = 2;
        }
        else if (lead < 0xF0) {
            char_size = 3;
        }
        else {
            char_size = 4;
        }

        print(str.substr(pos, char_size));
    }
}

template<typename T>
std::vector<std::vector<T>> reshape2D(const std::vector<T>& input, const std::vector<int64_t>& shape) {
    if (shape.size() != 2 || shape[0] * shape[1] != input.size()) {
        throw std::invalid_argument("Invalid shape for 2D reshape.");
    }

    std::vector<std::vector<T>> result;
    int64_t rows = shape[0];
    int64_t cols = shape[1];

    for (int64_t i = 0; i < rows; ++i) {
        std::vector<T> row(input.begin() + i * cols, input.begin() + (i + 1) * cols);
        result.push_back(row);
    }

    return result;
}

// Template function for 3D reshaping
template<typename T>
std::vector<std::vector<std::vector<T>>> reshape3D(const std::vector<T>& input, const std::vector<int64_t>& shape) {
    if (shape.size() != 3 || shape[0] * shape[1] * shape[2] != input.size()) {
        throw std::invalid_argument("Invalid shape for 3D reshape.");
    }

    std::vector<std::vector<std::vector<T>>> result;
    int64_t depth = shape[0];
    int64_t rows = shape[1];
    int64_t cols = shape[2];

    for (int64_t d = 0; d < depth; ++d) {
        std::vector<std::vector<T>> layer;
        for (int64_t r = 0; r < rows; ++r) {
            std::vector<T> row(input.begin() + (d * rows * cols) + (r * cols), input.begin() + (d * rows * cols) + (r * cols) + cols);
            layer.push_back(row);
        }
        result.push_back(layer);
    }

    return result;
}

// Template function for 4D reshaping
template<typename T>
std::vector<std::vector<std::vector<std::vector<T>>>> reshape4D(const std::vector<T>& input, const std::vector<int64_t>& shape) {
    if (shape.size() != 4 || shape[0] * shape[1] * shape[2] * shape[3] != input.size()) {
        throw std::invalid_argument("Invalid shape for 4D reshape.");
    }

    std::vector<std::vector<std::vector<std::vector<T>>>> result;
    int64_t blocks = shape[0];
    int64_t depth = shape[1];
    int64_t rows = shape[2];
    int64_t cols = shape[3];

    for (int64_t b = 0; b < blocks; ++b) {
        std::vector<std::vector<std::vector<T>>> block;
        for (int64_t d = 0; d < depth; ++d) {
            std::vector<std::vector<T>> layer;
            for (int64_t r = 0; r < rows; ++r) {
                std::vector<T> row(input.begin() + (b * depth * rows * cols) + (d * rows * cols) + (r * cols),
                                   input.begin() + (b * depth * rows * cols) + (d * rows * cols) + (r * cols) + cols);
                layer.push_back(row);
            }
            block.push_back(layer);
        }
        result.push_back(block);
    }

    return result;
}

// inline std::vector<int64_t> text2array(std::wstring text, json D) {
//     std::vector<int64_t> outputs;
//     for (const wchar_t& ja_ : text) {
//         std::wstring ja_wstr(1,ja_);
//         outputs.push_back((int64_t)accessDictInt(D, wstr_to_utf8(ja_wstr)));
//     }
//     return outputs;
// }

// inline std::vector<int64_t> text2array(std::string text, json D) {
//     std::vector<int64_t> outputs;
//     using namespace std;

//     int pos;
//     unsigned char lead;
//     int char_size;

//     for (pos = 0; pos < (int)text.size(); pos += char_size) {

//         lead = text[pos];

//         if (lead < 0x80) {
//             char_size = 1;
//         }
//         else if (lead < 0xE0) {
//             char_size = 2;
//         }
//         else if (lead < 0xF0) {
//             char_size = 3;
//         }
//         else {
//             char_size = 4;
//         }

//         print(text.substr(pos, char_size));
//         auto substr = text.substr(pos, char_size);
//         if (D.contains(substr)) {
//             outputs.emplace_back((int64_t)D[substr]);
//             print("contain", (int64_t)D[substr]);
//         }
//         else {
//             print("not contain");
//             outputs.emplace_back(0);
//         }
//     }
//     return outputs;
// }


#include <vector>
#include <numeric>
#include <iostream>
#include <type_traits>

// Helper class to calculate tensor size
class SizeCalculator {
public:
    static int64_t get_size(const std::vector<int64_t>& shape) {
        return std::accumulate(std::begin(shape), std::end(shape), 1LL, std::multiplies<int64_t>());
    }
};

// CustomTensor class definition
template<typename T>
class CustomTensor {
    static_assert(std::is_same<T, float>::value || std::is_same<T, int64_t>::value,
                  "CustomTensor can only be instantiated with float or int64_t");

private:
    //std::vector<T> m_data;
    std::vector<int64_t> m_shape;
    int64_t m_size;

public:
    // Default constructor
    std::vector<T> m_data;
    CustomTensor() : m_size(0) {}

    // Constructor with int64_t shape
    CustomTensor(const std::vector<T>& data, const std::vector<int64_t>& shape) : m_shape(shape), m_size(SizeCalculator::get_size(shape)) {
        if (data.size() != static_cast<size_t>(m_size)) {
            throw std::invalid_argument("Data size and shape size do not match.");
        }
        m_data = data;
    }

    // Constructor with size_t shape
    // CustomTensor(const std::vector<T>& data, const std::vector<size_t>& shape) {
    //     // Convert size_t shape to int64_t shape
    //     std::vector<int64_t> shape_int64(shape.begin(), shape.end());
    //     m_size = SizeCalculator::get_size(shape_int64);
    //     if (data.size() != static_cast<size_t>(m_size)) {
    //         throw std::invalid_argument("Data size and shape size do not match.");
    //     }
    //     m_data = data;
    //     m_shape = std::move(shape_int64);
    // }
    CustomTensor(T* data, const std::vector<int64_t>& shape) : m_shape(shape), m_size(SizeCalculator::get_size(shape)) {
        m_data.reserve(m_size); // Reserve space for the data
        std::copy(data, data + m_size, std::back_inserter(m_data)); // Copy data into the tensor
    }

    // const T* data() const {
    //     return m_data.data();
    // }
    // Unsqueeze method
    CustomTensor<T>& unsqueeze(int64_t dim) {
        // Adjust dim if it is negative
        if (dim < 0) {
            dim = m_shape.size() + dim + 1;
        }

        if (dim > m_shape.size() || dim < 0) {
            throw std::invalid_argument("Dimension out of range for unsqueeze operation.");
        }

        m_shape.insert(m_shape.begin() + dim, 1);
        // No need to change m_data, only m_shape is modified
        return *this; // Return reference to the current object
    }

    // Squeeze method
    CustomTensor<T>& squeeze(int64_t dim = -1) {
        if (dim < -1 || dim >= static_cast<int64_t>(m_shape.size())) {
            throw std::invalid_argument("Dimension out of range for squeeze operation.");
        }

        if (dim == -1) {
            // Remove all singleton dimensions if dim is -1
            m_shape.erase(std::remove(m_shape.begin(), m_shape.end(), 1), m_shape.end());
        } else {
            // Remove a singleton dimension at a specific position
            if (m_shape[dim] == 1) {
                m_shape.erase(m_shape.begin() + dim);
            }
        }
        // No need to change m_data, only m_shape is modified
        return *this; // Return reference to the current object
    }

    const std::vector<int64_t>& shape() const {
        return m_shape;
    }

    int64_t size() const {
        return m_size;
    }
};

template<typename T>
CustomTensor<T> ones_like(const CustomTensor<T>& input) {
    // Get the shape of the input tensor
    std::vector<int64_t> shape = input.shape();

    // Calculate the total size (number of elements) of the tensor
    int64_t size = input.size();

    // Create a vector filled with ones of the same size as the input tensor
    std::vector<T> data(size, 1);

    // Create and return a new CustomTensor with the same shape as input but filled with ones
    return CustomTensor<T>(data, shape);
}
template<typename T>
CustomTensor<T> full_like(const CustomTensor<T>& input, T fill_value) {
    // Get the shape of the input tensor
    std::vector<int64_t> shape = input.shape();

    // Calculate the total size (number of elements) of the tensor
    int64_t size = input.size();

    // Create a vector filled with the specified fill value
    std::vector<T> data(size, fill_value);

    // Create and return a new CustomTensor with the same shape as input but filled with the specified value
    return CustomTensor<T>(data, shape);
}
#endif  // VECTOR_UTILS_HPP