#pragma once

#include <string>

extern "C"
{
#include <libavformat/avformat.h>
}

class Stream
{
    static constexpr int64_t VIDEO_SAMPLE_RATE = 90000;

  public:
    using MediaType = AVMediaType;
    class Packet
    {
      public:
        Packet() = default;
        Packet(Packet &&other) noexcept;
        Packet(AVPacket *packet, size_t i, int64_t timestamp, int64_t duration, size_t session_generation);
        ~Packet();

        operator bool();

        std::pair<uint8_t *, int> get_data();

        size_t stream_index = -1, session_generation = 0;
        int64_t timestamp = 0, duration = 0;

        bool eof = 0;

      private:
        AVPacket *packet = 0;
    };

    static Packet read_frame(Stream **streams, size_t n, size_t session_generation);

    Stream() = default;
    Stream(Stream &&other) noexcept;
    Stream &operator=(Stream &&other) noexcept;

    ~Stream();

    void swap(Stream &other) noexcept;

    void load(const char *file_name);
    void load(const char *file_name, MediaType media_type);

    float get_duration_sec() const;

    void seek(float timestamp);

    float sample_rate_to_npt(int64_t timestamp) const;
    int64_t npt_to_sample_rate(float npt) const;

    std::string get_sdp();

  private:
    AVFormatContext *ctx = 0;
    AVStream *stream = 0;

    int stream_index = 0;
    int64_t sample_rate = 0;
};
