#pragma once
#include <Windows.h>
#include <string>
#include <cstddef>

// Compile-time XOR obfuscation for string literals.
// Key = 0xA5 for narrow, 0xA5A5 for wide. Chosen because:
//   - not a common byte in "kernel32.dll"/"ntdll.dll" (avoids accidental collision)
//   - odd XOR on wchar keeps UTF-16 high byte non-zero (no stray nulls in .rdata)

template <size_t N>
struct XS {
    char data[N]{};
    constexpr XS(const char (&s)[N]) {
        for (size_t i = 0; i < N; ++i) data[i] = s[i] ^ 0xA5;
    }
    std::string dec() const {
        std::string out(data, N - 1);
        for (auto& c : out) c ^= 0xA5;
        return out;
    }
};

template <size_t N>
struct XSW {
    wchar_t data[N]{};
    constexpr XSW(const wchar_t (&s)[N]) {
        for (size_t i = 0; i < N; ++i) data[i] = s[i] ^ 0xA5A5;
    }
    std::wstring dec() const {
        std::wstring out(data, N - 1);
        for (auto& c : out) c ^= 0xA5A5;
        return out;
    }
};

#define XS(s)  (XS<sizeof(s)>(s).dec())
#define XSW(s) (XSW<sizeof(s)/sizeof(wchar_t)>(s).dec())
