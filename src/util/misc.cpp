#include "misc.h"

#include <ctime>
#include <iomanip>

namespace util
{

std::string get_date_string(std::chrono::system_clock::time_point timestamp)
{
    auto t = std::chrono::system_clock::to_time_t(timestamp);

    std::stringstream ss;
    ss << std::put_time(gmtime(&t), "%d %b %Y %H:%M:%S %Z");

    return ss.str();
}

std::vector<std::string_view> split(std::string_view str, char c)
{
    std::vector<std::string_view> output;

    for (size_t i = 0; i <= str.size();)
    {
        size_t j = str.find(c, i);
        if (j == std::string::npos)
        {
            j = str.size();
        }

        auto begin = str.begin();
        output.push_back({begin + i, begin + j});

        i = j + 1;
    }

    return output;
}

template <typename String> std::string _join(String *parts, size_t part_count, std::string_view sep)
{
    size_t n = -sep.size();

    for (size_t i = 0; i < part_count; ++i)
    {
        n += parts[i].size() + sep.size();
    }

    std::string buffer(n, 0);

    auto it = buffer.begin();
    size_t sep_size = 0;

    for (size_t i = 0; i < part_count; ++i)
    {
        std::memcpy(it.base(), sep.data(), sep_size);
        it += sep_size;
        sep_size = sep.size();

        std::memcpy(it.base(), parts[i].data(), parts[i].size());
        it += parts[i].size();
    }

    return buffer;
}

std::string join(const std::string *parts, size_t part_count, std::string_view sep)
{
    return _join(parts, part_count, sep);
}

std::string join(const std::string_view *parts, size_t part_count, std::string_view sep)
{
    return _join(parts, part_count, sep);
}

size_t find_nth_of(std::string_view s, char c, size_t n)
{
    if (!n)
    {
        return std::string::npos;
    }

    size_t remaining = n, i = 0;

    for (char sc : s)
    {
        if (sc == c)
        {
            if (remaining == 1)
            {
                return i;
            }

            --remaining;
        }

        ++i;
    }

    return remaining ? std::string::npos : i;
}

void accomodate_larger_substrings(std::string &str, std::vector<size_t> &indices, size_t substr_size, int diff)
{
    size_t n = str.size();

    int diff_acc = diff * indices.size();
    size_t size = n + diff_acc;

    str.resize(size);

    for (int j = indices.size() - 1; j >= 0; --j)
    {
        char *src = str.data() + indices[j] + substr_size;

        char *dst = src + diff_acc;

        n -= indices[j] + substr_size;

        std::memmove(dst, src, n);

        n = indices[j];

        diff_acc -= diff;

        indices[j] += diff_acc;
    }
}

void accomodate_smaller_substrings(std::string &str, std::vector<size_t> &indices, size_t substr_size, int diff)
{
    int diff_acc = 0;

    for (size_t i = 0; i < indices.size(); ++i)
    {
        size_t substr_end = indices[i] + substr_size;

        char *src = str.data() + substr_end;

        indices[i] += diff_acc;

        diff_acc += diff;

        char *dst = src + diff_acc;

        size_t n = (indices.size() > i + 1 ? indices[i + 1] : str.size()) - substr_end;

        std::memmove(dst, src, n);
    }

    str.resize(str.size() + diff_acc);
}

void replace_all(std::string &str, std::string_view prev, std::string_view next)
{
    std::vector<size_t> indices;
    indices.reserve(32);

    size_t i = 0;
    while ((i = str.find(prev, i)) != std::string::npos)
    {
        indices.push_back(i);
        i += prev.size();
    }

    int diff = next.size() - prev.size();

    if (diff > 0)
    {
        accomodate_larger_substrings(str, indices, prev.size(), diff);
    }
    else if (diff < 0)
    {
        accomodate_smaller_substrings(str, indices, prev.size(), diff);
    }

    for (size_t i : indices)
    {
        str.replace(i, next.size(), next);
    }
}

}; // namespace util
