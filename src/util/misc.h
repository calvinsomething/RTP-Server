#pragma once

#include <charconv>
#include <chrono>
#include <cstddef>
#include <cstring>
#include <initializer_list>
#include <string>
#include <type_traits>
#include <vector>

#ifdef _TO_STR
#undef _TO_STR
#endif
#define _TO_STR(val) #val

#ifdef TO_STR
#undef TO_STR
#endif
#define TO_STR(val) _TO_STR(val)

#ifdef DEBUG_STR
#undef DEBUG_STR
#endif
#define DEBUG_STR(str) __FILE__ ":" TO_STR(__LINE__) str

namespace util
{

template <typename T, size_t N> constexpr size_t array_size(T (&)[N])
{
    return N;
}

template <typename T, typename = std::enable_if_t<std::is_integral<T>::value>> std::string int_to_string(T i)
{
    std::string buffer(20, 0);
    auto result = std::to_chars(buffer.begin().base(), buffer.end().base(), i);

    if (result.ec != std::errc{})
    {
        return "";
    }

    buffer.resize(result.ptr - buffer.data());

    return buffer;
}

template <typename T, typename = std::enable_if_t<std::is_floating_point<T>::value>> std::string float_to_string(T f)
{
    std::string buffer(48, 0);
    auto result = std::to_chars(buffer.begin().base(), buffer.end().base(), f);

    if (result.ec != std::errc{})
    {
        return "";
    }

    buffer.resize(result.ptr - buffer.data());

    return buffer;
}

std::string get_date_string(std::chrono::time_point<std::chrono::system_clock> timestamp);

std::vector<std::string_view> split(std::string_view str, char c);

// join
//
std::string join(const std::string *parts, size_t part_count, const std::string_view sep);

std::string join(const std::string_view *parts, size_t part_count, const std::string_view sep);

template <typename T, typename U> std::string join(std::initializer_list<T> parts, U sep)
{
    return join(parts.begin(), parts.size(), sep);
}
//

size_t find_nth_of(std::string_view, char, size_t);

void replace_all(std::string &str, std::string_view prev, std::string_view next);

}; // namespace util
