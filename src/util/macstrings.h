#pragma once

#include <compare>
#include <cstddef>
#include <cwchar>
#include <ios>
#include <string>
#include <string_view>
#include <rsys/filesystem.h>
#include <base/mactype.h>

namespace Executor
{

/* Character traits for strings of MacRoman bytes.  The standard library
 * defines std::char_traits only for the character types (char, wchar_t,
 * char8_t, char16_t, char32_t); libc++ 19 removed the generic fallback that
 * std::basic_string<unsigned char> used to rely on, and specializing
 * std::char_traits for unsigned char is not allowed.  So Mac strings name
 * their traits. */
struct mac_char_traits
{
    using char_type = unsigned char;
    using int_type = int;
    using off_type = std::streamoff;
    using pos_type = std::streampos;
    using state_type = std::mbstate_t;
    using comparison_category = std::strong_ordering;

    static constexpr void assign(char_type &r, const char_type &a) noexcept { r = a; }
    static constexpr bool eq(char_type a, char_type b) noexcept { return a == b; }
    static constexpr bool lt(char_type a, char_type b) noexcept { return a < b; }

    static constexpr int compare(const char_type *a, const char_type *b, std::size_t n)
    {
        for(std::size_t i = 0; i < n; i++)
            if(a[i] != b[i])
                return a[i] < b[i] ? -1 : 1;
        return 0;
    }
    static constexpr std::size_t length(const char_type *s)
    {
        std::size_t n = 0;
        while(s[n])
            n++;
        return n;
    }
    static constexpr const char_type *find(const char_type *s, std::size_t n,
                                           const char_type &c)
    {
        for(std::size_t i = 0; i < n; i++)
            if(s[i] == c)
                return s + i;
        return nullptr;
    }
    /* move allows overlapping ranges; copy does not. */
    static constexpr char_type *move(char_type *dst, const char_type *src, std::size_t n)
    {
        if(dst < src)
            for(std::size_t i = 0; i < n; i++)
                dst[i] = src[i];
        else
            for(std::size_t i = n; i > 0; i--)
                dst[i - 1] = src[i - 1];
        return dst;
    }
    static constexpr char_type *copy(char_type *dst, const char_type *src, std::size_t n)
    {
        for(std::size_t i = 0; i < n; i++)
            dst[i] = src[i];
        return dst;
    }
    static constexpr char_type *assign(char_type *s, std::size_t n, char_type c)
    {
        for(std::size_t i = 0; i < n; i++)
            s[i] = c;
        return s;
    }

    static constexpr int_type eof() noexcept { return -1; }
    static constexpr int_type not_eof(int_type c) noexcept { return c == eof() ? 0 : c; }
    static constexpr char_type to_char_type(int_type c) noexcept { return char_type(c); }
    static constexpr int_type to_int_type(char_type c) noexcept { return c; }
    static constexpr bool eq_int_type(int_type a, int_type b) noexcept { return a == b; }
};

using mac_string = std::basic_string<unsigned char, mac_char_traits>;
using mac_basic_string_view = std::basic_string_view<unsigned char, mac_char_traits>;

struct mac_string_view : mac_basic_string_view
{
    mac_string_view() = default;
    mac_string_view(const unsigned char* pascalString)
    {
        if(pascalString)
            *this = mac_string_view(pascalString + 1, pascalString[0]);
    }
    mac_string_view(GUEST<unsigned char*> pascalString)
        : mac_string_view(toHost(pascalString))
    {
    }
    mac_string_view(GUEST<const unsigned char*> pascalString)
        : mac_string_view(toHost(pascalString))
    {
    }

    mac_string_view(const unsigned char* p, size_t n)
        : basic_string_view(p,n)
    {
    }

    mac_string_view(mac_basic_string_view v)
        : basic_string_view(std::move(v))
    {
    }
    mac_string_view(const mac_string& v)
        : basic_string_view(v)
    {
    }

    template<class It>
    mac_string_view(It p, It q)
        : basic_string_view(&*p,q-p)
    {
    }
};

inline mac_string_view PascalStringView(const unsigned char *s)
{
    if(s)
        return mac_string_view(s+1, (size_t)s[0]);
    else
        return mac_string_view();
}

unsigned char *assignPString(unsigned char* s, mac_string_view v, int max = 255);

std::u32string toUnicode(mac_string_view sv);
mac_string toMacRoman(const std::u32string& s);

fs::path toUnicodeFilename(mac_string_view sv);
mac_string toMacRomanFilename(const fs::path& s, int index = 0);

bool matchesMacRomanFilename(const fs::path& s, mac_string_view sv);

bool equalCaseInsensitive(mac_string_view s1, mac_string_view s2);
}
