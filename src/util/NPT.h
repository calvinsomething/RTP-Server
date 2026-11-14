#pragma once

#include <string>

class NPT
{
  public:
    static std::pair<float, float> parse_range_header(std::string header_value);

    NPT() = default;
    NPT(float t);
    ~NPT();

    float get_time() const;

    std::string sec() const;
    std::string hhmmss() const;

    bool is_empty();
    operator bool();

  private:
    float t = 0;
};
