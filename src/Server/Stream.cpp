#include "Stream.h"

#include "Exception.h"
#include "util/Defer.h"
#include "util/misc.h"
#include <cstdint>
#include <libavcodec/codec_id.h>
#include <libavutil/avutil.h>
#include <libavutil/rational.h>
#include <libavutil/samplefmt.h>
#include <netinet/in.h>

/**
 * Print detailed information about the input or output format, such as
 * duration, bitrate, streams, container, programs, metadata, side data,
 * codec and time base.
 *
 * @param ic        the context to analyze
 * @param index     index of the stream to dump information about
 * @param url       the URL to print, such as source or destination file
 * @param is_output Select whether the specified context is an input(0) or output(1)
 *

void av_dump_format(AVFormatContext *ic,
                    int index,
                    const char *url,
                    int is_output);
*/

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

    set_media_unit_getter();
}

std::string Stream::get_sdp()
{
    std::string buffer(512, 0);

    if (av_sdp_create(&ctx, 1, buffer.data(), buffer.size()) < 0)
    {
        throw Exception("Failed to create SDP");
    }

    buffer.resize(strlen(buffer.data()));

    util::replace_all(buffer, "\r\n", "\n");

    return buffer;
}

void Stream::swap(Stream &other) noexcept
{
    std::swap(ctx, other.ctx);
    std::swap(stream, other.stream);
    std::swap(stream_index, other.stream_index);
    std::swap(sample_rate, other.sample_rate);
}

Stream &Stream::operator=(Stream &&other) noexcept
{
    swap(other);
    memset(static_cast<void *>(&other), 0, sizeof(other));

    return *this;
}

Stream::Stream(Stream &&other) noexcept
{
    swap(other);
}

Stream::~Stream()
{
    if (ctx)
    {
        avformat_close_input(&ctx);
        avformat_free_context(ctx);
    }
}

void Stream::seek(float timestamp)
{
    HANDLE_AV_ERR(
        av_seek_frame(ctx, stream_index, av_rescale_q(timestamp, {1, int(sample_rate)}, stream->time_base), 0));
}

float Stream::sample_rate_to_npt(int64_t timestamp) const
{
    return float(timestamp) / sample_rate;
}

int64_t Stream::npt_to_sample_rate(float npt) const
{
    return npt * sample_rate;
}

float Stream::get_duration_sec() const
{
    return float(ctx->duration) / AV_TIME_BASE;
}

Stream::Packet::Packet(AVPacket *packet, size_t i, int64_t timestamp, int64_t duration,
                       MediaUnitGetter media_unit_getter, size_t session_generation)
    : stream_index(i), session_generation(session_generation), timestamp(timestamp), duration(duration), packet(packet),
      data_segment(packet->data), get_media_unit(media_unit_getter)
{
}

Stream::Packet::Packet(Stream::Packet &&other) noexcept
    : stream_index(other.stream_index), session_generation(other.session_generation), timestamp(other.timestamp),
      duration(other.duration), eof(other.eof), packet(std::exchange(other.packet, nullptr)),
      data_segment(other.data_segment), get_media_unit(other.get_media_unit)
{
}

Stream::Packet::~Packet()
{
    if (packet)
    {
        av_packet_free(&packet);
    }
}

std::pair<uint8_t *, int> Stream::Packet::get_next_media_unit()
{
    if (get_media_unit && data_segment < (packet->data + packet->size - 4))
    {
        std::pair<uint8_t *, int> nal_unit = get_media_unit(data_segment);

        data_segment += nal_unit.second;

        return nal_unit;
    }
    else if (data_segment < packet->data + packet->size)
    {
        data_segment = packet->data + packet->size;

        return {packet->data, packet->size};
    }

    return {};
}

Stream::Packet::operator bool()
{
    return !!packet;
}

void Stream::set_video_unit_getter()
{
    switch (stream->codecpar->codec_id)
    {
    case AV_CODEC_ID_H264:
        if (stream->codecpar->extradata[0] == 1 && stream->codecpar->extradata_size >= 5)
        {
            media_unit_getter = get_next_unit_avcc_4;
        }
        break;
    default:
        break;
    }
}

void Stream::set_audio_unit_getter()
{
    switch (stream->codecpar->codec_id)
    {
    case AV_CODEC_ID_AAC: {
        media_unit_getter = 0;
        break;
    }
    default:
        break;
    }
}

void Stream::set_media_unit_getter()
{
    if (stream->codecpar->codec_type == AVMEDIA_TYPE_AUDIO)
    {
        return set_audio_unit_getter();
    }

    return set_video_unit_getter();
}

std::pair<uint8_t *, int> Stream::get_next_unit_avcc_4(uint8_t *data)
{
    std::pair<uint8_t *, int> output;
    output.first = data + 4;
    output.second = ntohl(*reinterpret_cast<int *>(data));

    return output;
}

Stream::Packet Stream::read_frame(Stream **streams, size_t n, size_t session_generation)
{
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

    int ret = 0;
    if ((ret = av_read_frame(streams[0]->ctx, packet)) >= 0)
    {
        for (size_t i = 0; i < n; ++i)
        {
            if (streams[i]->stream_index == packet->stream_index)
            {
                AVRational sample_rate_unit = {1, int(streams[i]->sample_rate)};
                Packet p(packet, i, av_rescale_q(packet->pts, streams[i]->stream->time_base, sample_rate_unit),
                         av_rescale_q(packet->duration, streams[i]->stream->time_base, sample_rate_unit),
                         streams[i]->media_unit_getter, session_generation);
                packet = 0; // prevent packet from being freed
                return p;
            }
        }
    }

    Packet p;
    p.eof = ret == AVERROR_EOF;

    return p;
}
