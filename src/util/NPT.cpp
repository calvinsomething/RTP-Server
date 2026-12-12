#include "NPT.h"

#include "Server/Exception.h"
#include "util/misc.h"

#define DEC_1 10
#define DEC_2 100
#define DEC_3 1000
#define DEC_4 10000

#define DECIMAL_PLACES(value, n) (float(int(value * DEC_##n)) / DEC_##n)

// npt-range    =   ( npt-time "-" [ npt-time ] ) | ( "-" npt-time )
// npt-time     =   npt-sec | npt-hhmmss // "now" omited, as it may only be used for live streams
// npt-sec      =   1*DIGIT [ "." *DIGIT ]
// npt-hhmmss   =   npt-hh ":" npt-mm ":" npt-ss [ "." *DIGIT ]
// npt-hh       =   1*DIGIT     ; any positive number
// npt-mm       =   1*2DIGIT    ; 0-59
// npt-ss       =   1*2DIGIT    ; 0-59

std::pair<NPT, NPT> NPT::parse_range_header(std::string header_value)
{
    size_t npt_index = header_value.find("npt=");

    if (npt_index == std::string::npos)
    {
        return {};
    }

    auto range_str = header_value.substr(npt_index + 4);

    auto parts = util::split(range_str, '-');

    if (parts.size() != 2)
    {
        return {};
    }

    NPT range[2] = {};

    for (size_t i = 0; i < 2; ++i)
    {
        if (!parts[i].empty())
        {
            auto result = std::from_chars(parts[i].cbegin(), parts[i].cend(), range[i].t);
            THROW_IF_FALSE((result.ec == std::errc{}), parts[i]);
        }
    }

    return {range[0], range[1]};
}

std::string NPT::format_range(const std::pair<NPT, NPT> &range)
{
    std::string formatted;
    formatted.reserve(64);

    formatted += std::string("npt=");
    if (range.first)
    {
        formatted += range.first.sec();
    }

    formatted += '-';

    if (range.second)
    {
        formatted += range.second.sec();
    }

    return formatted;
}

NPT::NPT() : t(-1)
{
}

NPT::NPT(float t) : t(t)
{
}

float NPT::get_time() const
{
    return t;
}

bool NPT::is_empty() const
{
    return t < 0;
}

NPT::operator float() const
{
    return t;
}

NPT::operator bool() const
{
    return !is_empty();
}

bool NPT::operator<(const NPT &other) const
{
    return !is_empty() && (other.is_empty() || t < other.t);
}

bool NPT::operator<(float other) const
{
    return !is_empty() && t < other;
}

std::string NPT::sec() const
{
    return util::float_to_string(DECIMAL_PLACES(t, 2));
}

std::string NPT::hhmmss() const
{
    int t_int = t;

    int hh_mm_ss[3] = {t_int / 3600}, t_mod_h = t_int - hh_mm_ss[0] * 3600;
    hh_mm_ss[1] = t_mod_h / 60;
    hh_mm_ss[2] = t_mod_h - hh_mm_ss[1] * 60;

    return util::join(
        {
            util::int_to_string(hh_mm_ss[0]),
            util::int_to_string(hh_mm_ss[1]),
            util::int_to_string(hh_mm_ss[2]),
        },
        ":");
}
