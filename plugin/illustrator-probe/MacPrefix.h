// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vixen420. With an Adobe SDK linking exception: see LICENSE-EXCEPTION.
// Before any Adobe header, on macOS only (-include). Adobe's headers use std::basic_string<unsigned short>;
// libc++ has no std::char_traits for it since LLVM 19 (Xcode 16.3).
#pragma once
#ifdef __cplusplus
#include <algorithm>
#include <cstddef>
#include <cstring>
#include <cwchar>
#include <ios>
#include <string>
#if defined(_LIBCPP_VERSION) && _LIBCPP_VERSION >= 190000
template <> struct std::char_traits<unsigned short> {
    using char_type = unsigned short;
    using int_type = unsigned int;
    using off_type = std::streamoff;
    using pos_type = std::u16streampos;
    using state_type = std::mbstate_t;
    static constexpr void assign(char_type& a, const char_type& b) noexcept { a = b; }
    static constexpr bool eq(char_type a, char_type b) noexcept { return a == b; }
    static constexpr bool lt(char_type a, char_type b) noexcept { return a < b; }
    static constexpr int compare(const char_type* a, const char_type* b, std::size_t n) {
        for (; n; --n, ++a, ++b) { if (lt(*a, *b)) return -1; if (lt(*b, *a)) return 1; }
        return 0;
    }
    static constexpr std::size_t length(const char_type* s) { std::size_t n = 0; while (s[n]) ++n; return n; }
    static constexpr const char_type* find(const char_type* s, std::size_t n, const char_type& c) {
        for (; n; --n, ++s) if (eq(*s, c)) return s;
        return nullptr;
    }
    static char_type* move(char_type* to, const char_type* from, std::size_t n) { return n ? static_cast<char_type*>(std::memmove(to, from, n * sizeof *to)) : to; }
    static char_type* copy(char_type* to, const char_type* from, std::size_t n) { return n ? static_cast<char_type*>(std::memcpy(to, from, n * sizeof *to)) : to; }
    static char_type* assign(char_type* s, std::size_t n, char_type c) { std::fill_n(s, n, c); return s; }
    static constexpr int_type not_eof(int_type c) noexcept { return eq_int_type(c, eof()) ? 0 : c; }
    static constexpr char_type to_char_type(int_type c) noexcept { return static_cast<char_type>(c); }
    static constexpr int_type to_int_type(char_type c) noexcept { return c; }
    static constexpr bool eq_int_type(int_type a, int_type b) noexcept { return a == b; }
    static constexpr int_type eof() noexcept { return 0xFFFFFFFFu; }
};
#endif
#endif
