#pragma once

#include <atomic>
#include <netinet/in.h>
#include <queue>

#include "../util/RNG.h"
#include "RTPTransport.h"
#include "Stream.h"
#include "util/NPT.h"

class Track
{
    static constexpr float frame_buffer_size_seconds = 1.0f;

  public:
    static bool read_frames(std::vector<Track> &tracks, std::atomic<float> &play_time, size_t session_generation);

    Track(sockaddr_in6 client_addr, const std::string &basename, const std::string &control_id,
          std::string_view transport_header_value);
    Track(Track &&other);

    RTPTransport transport;

    void send_frames(size_t session_generation);

    void set_play_time(float npt);
    void set_play_range_end(NPT npt);

    void set_play_range(std::pair<NPT, NPT> play_range);

    uint32_t get_timestamp();
    std::string_view get_control_id();
    uint16_t get_sequence_number();

  private:
    std::string_view control_id;
    bool is_video = 0;
    uint16_t sequence_number = 0, initial_timestamp;
    uint32_t ssrc = 0;

    static RNG<uint32_t> rng;

    std::string_view get_id_from_uri(std::string_view uri);

    Stream stream;

    NPT duration;

    std::atomic<NPT> play_time, play_range_end;

    std::pair<NPT, NPT> play_range;

    std::queue<Stream::Packet> packet_queue;
};
