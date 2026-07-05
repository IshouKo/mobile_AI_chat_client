//
//  print.h
//  infomanagertest
//
//  Created by souta on 2022/08/20.
//
#ifndef PRINT_H
#define PRINT_H

#include <iostream>
#include <iostream>
#include <string>
#include <locale>
#include <codecvt>

// Function to convert std::wstring to UTF-8 std::string
inline std::string wstr_to_utf8_print(const std::wstring &wstr)
{
    std::wstring_convert<std::codecvt_utf8<wchar_t>> conv;
    return conv.to_bytes(wstr);
}

inline void print() { std::cout << '\n'; }

// Variadic template print function
template<typename T, typename... TAIL>
inline void print(const T &t, TAIL... tail)
{
    if constexpr (std::is_same_v<T, std::wstring>)
    {
        std::cout << wstr_to_utf8_print(t) << ' ';
    }
    else
    {
        std::cout << t << ' ';
    }
    print(tail...);
}

#include <iostream>
#include <chrono>
#include <functional>

#ifdef __ANDROID__
#include <android/log.h>
#include <sstream>
#include <vector>

#define TTS_LOG_TAG "TTS_Native"

// Android-specific logging helpers
namespace AndroidLog {
    inline void logStr(const std::string& msg) {
        __android_log_print(ANDROID_LOG_INFO, TTS_LOG_TAG, "%s", msg.c_str());
    }

    template<typename T>
    inline std::string toStr(const T& val) {
        std::ostringstream oss;
        oss << val;
        return oss.str();
    }

    template<>
    inline std::string toStr<std::wstring>(const std::wstring& val) {
        return wstr_to_utf8_print(val);
    }
}
#endif // __ANDROID__

#ifdef __APPLE__
#include <os/log.h>
#include <sstream>
#include <vector>

#define TTS_LOG_TAG "TTS_Native"

// Apple/iOS-specific logging helpers
namespace AppleLog {
    inline void logStr(const std::string& msg) {
        os_log_info(OS_LOG_DEFAULT, "%{public}s", msg.c_str());
    }

    template<typename T>
    inline std::string toStr(const T& val) {
        std::ostringstream oss;
        oss << val;
        return oss.str();
    }

    template<>
    inline std::string toStr<std::wstring>(const std::wstring& val) {
        return wstr_to_utf8_print(val);
    }
}
#endif // __APPLE__

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#include <vector>

// WASM Logger class for browser console output
class WasmLogger {
public:
    static void log(const std::string& message) {
        #ifdef __EMSCRIPTEN__
        EM_ASM({
            console.log(UTF8ToString($0));
        }, message.c_str());
        #endif
    }
    
    static void log(const std::wstring& message) {
        log(wstr_to_utf8_print(message));
    }
    
    // Log vector of wstrings
    static void logVector(const std::string& name, const std::vector<std::wstring>& vec) {
        std::string output = name + ": [";
        for (size_t i = 0; i < vec.size(); ++i) {
            output += wstr_to_utf8_print(vec[i]);
            if (i < vec.size() - 1) output += ", ";
        }
        output += "]";
        log(output);
    }
};
#endif

template<typename Func, typename... Args>
inline void print_time(const std::string& name, Func&& func, Args&&... args) {
    auto start = std::chrono::high_resolution_clock::now();
    std::forward<Func>(func)(std::forward<Args>(args)...);
    auto end = std::chrono::high_resolution_clock::now();
    std::chrono::duration<double> elapsed = end - start;
    std::cout << "Elapsed time for " << name << ": " << elapsed.count() << " seconds" << std::endl;
}
// Function to print shape (vector<int64_t>)
inline void print_shape(const std::vector<int64_t>& shape) {
    std::cout << "Shape: [";
    for (size_t i = 0; i < shape.size(); ++i) {
        std::cout << shape[i];
        if (i + 1 < shape.size()) std::cout << ", ";
    }
    std::cout << "]" << std::endl;
}

#endif /* print_h */
