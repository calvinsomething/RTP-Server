#pragma once

#include <string>
#include <string_view>
#include <unordered_map>

#include "Server/Stream.h"

struct Media
{
    static std::unordered_map<std::string_view, Media *> by_basename;

    std::string basename, file_name, sdp;

    // cannot touch this after loading if we want to keep (const char*) or std::string_view
    // in Track that points to control_id here
    std::unordered_map<std::string, Stream::MediaType> stream_type_by_control_id;
};
