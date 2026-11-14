#include "Stream.h"

#include "Exception.h"
#include "util/Defer.h"
#include "util/misc.h"
#include <iostream>
#include <libavutil/avutil.h>
#include <libavutil/samplefmt.h>
#include <syncstream>

extern "C"
{
#include <libavutil/error.h>
}

#define HANDLE_AV_ERR(fn)                                                                                              \
    {                                                                                                                  \
        int result = fn;                                                                                               \
        if (result < 0)                                                                                                \
        {                                                                                                              \
            char buf[512] = {};                                                                                        \
            throw Exception(Exception::Prefix{__FILE__ ":" TO_STR(__LINE__) ": "},                                     \
                            av_make_error_string(buf, sizeof(buf), result));                                           \
        }                                                                                                              \
    }

void Stream::load(const char *file_name)
{
    if (avformat_open_input(&ctx, file_name, nullptr, nullptr) < 0)
    {
        throw Exception("Failed to open media file: %s", file_name);
    }
}

void Stream::load(const char *file_name, MediaType media_type)
{
    load(file_name);

    stream_index = av_find_best_stream(ctx, media_type, -1, -1, nullptr, 0);
    if (stream_index < 0)
    {
        char msg[256] = {};
        sprintf(msg, "Failed to find %s stream in input file '%s'", av_get_media_type_string(media_type), file_name);
        throw Exception(msg);
    }

    stream = ctx->streams[stream_index];

    sample_rate = media_type == AVMEDIA_TYPE_AUDIO ? stream->codecpar->sample_rate : VIDEO_SAMPLE_RATE;
}

std::string Stream::get_sdp()
{
    std::string buffer(512, 0);

    if (av_sdp_create(&ctx, 1, buffer.data(), buffer.size()) < 0)
    {
        throw Exception("Failed to create SDP");
    }

    size_t n = strlen(buffer.data()), count = 0;
    int start = -1;

    for (size_t i = 0; i <= n; ++i)
    {
        if (i == n || buffer[i] == '\r')
        {
            if (start != -1)
            {
                memmove(&buffer[start - count], &buffer[start + 1], i - start);
                ++count;
            }

            start = i;
        }
    }

    return buffer;
}

Stream::Stream(Stream &&other)
{
    ctx = other.ctx;
    stream = other.stream;
    stream_index = other.stream_index;

    other.ctx = 0;
    other.stream = 0;
    other.stream_index = 0;
}

Stream::~Stream()
{
    if (ctx)
    {
        avformat_close_input(&ctx);
        avformat_free_context(ctx);
    }
}

void Stream::jump_to(float timestamp)
{
    HANDLE_AV_ERR(
        av_seek_frame(ctx, stream_index, av_rescale_q(timestamp * sample_rate, {1, 1}, stream->time_base), 0));
}

float Stream::sample_rate_to_npt(int64_t timestamp)
{
    return float(timestamp) / sample_rate;
}

int64_t Stream::npt_to_sample_rate(float npt)
{
    return npt * sample_rate;
}

Stream::Packet::Packet(AVPacket *packet, size_t i, int64_t timestamp, size_t session_generation)
    : stream_index(i), session_generation(session_generation), timestamp(timestamp), packet(packet)
{
}

Stream::Packet::Packet(Stream::Packet &&other) noexcept
    : stream_index(other.stream_index), session_generation(other.session_generation), timestamp(other.timestamp),
      packet(std::exchange(other.packet, nullptr))
{
}

Stream::Packet::~Packet()
{
    if (packet)
    {
        av_packet_free(&packet);
    }
}

std::pair<uint8_t *, int> Stream::Packet::get_data()
{
    return {packet->data, packet->size};
}

Stream::Packet::operator bool()
{
    return !!packet;
}

Stream::Packet Stream::read_frame(Stream **streams, size_t n, size_t session_generation)
{
    std::osyncstream(std::cout) << "n = " << n << "\n";

    AVPacket *packet = av_packet_alloc();
    if (!packet)
    {
        throw Exception("Failed to allocate packet");
    }

    Defer _d0([&packet]() {
        if (packet)
        {
            av_packet_free(&packet);
        }
    });

    if (av_read_frame(streams[0]->ctx, packet) >= 0)
    {
        for (size_t i = 0; i < n; ++i)
        {
            std::osyncstream(std::cout) << i << " stream = " << streams[i] << " (packet = " << packet->stream_index
                                        << ")\n";
            if (streams[i]->stream_index == packet->stream_index)
            {
                Packet p = {
                    packet,
                    i,
                    av_rescale_q(packet->pts, streams[i]->stream->time_base, {1, int(streams[i]->sample_rate)}),
                    session_generation,
                };
                packet = 0; // prevent packet from being freed
                return p;
            }
        }
    }

    return {};
}
