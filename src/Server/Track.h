#pragma once

#include <atomic>
#include <netinet/in.h>

#include "../util/RNG.h"
#include "RTPTransport.h"
#include "Stream.h"

class Track
{
    static constexpr float frame_buffer_size_seconds = 10;

  public:
    Track(sockaddr_in6 client_addr, std::string_view basename, std::string_view control_id,
          std::string_view transport_header_value);
    Track(Track &&other);

    RTPTransport transport;

    bool send_frames();

    float get_play_time();
    float set_play_time(float npt);
    float set_play_range_end(float npt);

  private:
    bool is_video = 0;
    uint16_t sequence_number = 0;
    uint32_t ssrc = 0;

    static RNG<uint32_t> rng;

    std::string_view get_id_from_uri(std::string_view uri);

    Stream stream;

    std::atomic<bool> interrupt;
    std::atomic<float> play_time, play_range_end;
};
