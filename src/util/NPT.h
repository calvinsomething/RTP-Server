#pragma once

#include <string>

class NPT
{
  public:
    static std::pair<NPT, NPT> parse_range_header(std::string header_value);
    static std::string format_range(const std::pair<NPT, NPT> &range);

    NPT();
    NPT(float t);

    float get_time() const;

    std::string sec() const;
    std::string hhmmss() const;

    bool is_empty() const;
    operator bool() const;

    explicit operator float() const;

    bool operator<(const NPT &other) const;
    bool operator<(float other) const;

  private:
    float t = 0;
};
