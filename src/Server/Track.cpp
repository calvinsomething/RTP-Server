#include "Track.h"

#include <algorithm>
#include <cstdint>

#include "Exception.h"
#include "RTPPacket.h"
#include "Server/Media.h"
#include "Stream.h"

/*
// sdp example:
// m=video 0 RTP/AVP 96
// b=AS:6650
// a=rtpmap:96 H264/90000
// a=fmtp:96 packetization-mode=1; sprop-parameter-sets=Z2QAKqzZQHgCJ+WEAAADAAQAAAMB4Dxgxlg=,aOvhcsiw;
profile-level-id=64002A
// a=control:streamid=0
// m=audio 0 RTP/AVP 97
// b=AS:128
// a=rtpmap:97 MPEG4-GENERIC/48000/2
// a=fmtp:97 profile-level-id=1;mode=AAC-hbr;sizelength=13;indexlength=3;indexdeltalength=3; config=119056E500
// a=control:streamid=1
*/

Track::Track(sockaddr_in6 client_addr, const std::string &basename, const std::string &control_id,
             std::string_view transport_header_value)
    : transport(client_addr, transport_header_value)
{
    auto media = Media::by_basename.find(basename);
    if (media == Media::by_basename.end())
    {
        throw Exception(Exception::Prefix{"Invalid presentation name: "}, basename);
    }

    auto stream_type = media->second->stream_type_by_control_id.find(control_id);

    if (stream_type == media->second->stream_type_by_control_id.end())
    {
        throw Exception(Exception::Prefix{"unknown control id: "}, control_id);
    }

    this->control_id = stream_type->first;

    is_video = stream_type->second == Stream::MediaType::AVMEDIA_TYPE_VIDEO;

    // load file
    stream.load(media->second->file_name.c_str(), stream_type->second);

    ssrc = rng.get();
    sequence_number = rng.get();
    initial_timestamp = rng.get();

    duration = stream.get_duration_sec();
}

Track::Track(Track &&other) : transport(std::move(other.transport)), stream(std::move(other.stream))
{
    control_id = other.control_id;
    is_video = other.is_video;
    sequence_number = other.sequence_number;
    ssrc = other.ssrc;
    duration = other.duration;

    other.control_id = "";

    play_time.store(other.play_time.load());
    play_range_end.store(other.play_range_end.load());
}

std::string_view Track::get_id_from_uri(std::string_view uri)
{
    std::string_view key_str("a=control:");

    size_t i = uri.find(key_str);
    if (i == std::string::npos || i + key_str.size() == uri.size())
    {
        throw Exception(Exception::Prefix{"Invalid URI: "}, uri);
    }

    return std::string_view(uri.begin() + i + key_str.size(), uri.end());
}

bool Track::read_frames(std::vector<Track> &tracks, std::atomic<float> &play_time, size_t session_generation)
{
    if (tracks.empty())
    {
        throw Exception("send_frames called with 0 tracks");
    }

    Stream **streams = static_cast<Stream **>(alloca(tracks.size() * sizeof(nullptr)));
    for (size_t i = 0; i < tracks.size(); ++i)
    {
        streams[i] = &tracks[i].stream;
    }

    float pt = play_time.load(), cutoff = pt + frame_buffer_size_seconds;
    NPT end = std::min(tracks[0].play_range_end.load(), tracks[0].duration);

    if (end)
    {
        cutoff = end < cutoff ? static_cast<float>(end) : cutoff;
    }

    int64_t *play_times = static_cast<decltype(play_times)>(alloca(tracks.size() * sizeof(*play_times)));
    for (size_t i = 0; i < tracks.size(); ++i)
    {
        play_times[i] = -1;
    }

    while (pt < cutoff)
    {
        Stream::Packet packet = Stream::read_frame(streams, tracks.size(), session_generation);
        if (!packet)
        {
            if (packet.eof)
            {
                return false;
            }

            throw Exception("Failed to read packet from stream.");
        }

        tracks[packet.stream_index].packet_queue.emplace(std::move(packet));

        play_times[packet.stream_index] = packet.timestamp;

        int64_t min_play_time = packet.timestamp;
        for (size_t i = 0; i < tracks.size(); ++i)
        {
            if (play_times[i] != -1)
            {
                min_play_time = play_times[i] < min_play_time ? play_times[i] : min_play_time;
            }
        }

        pt = tracks[packet.stream_index].stream.sample_rate_to_npt(packet.timestamp + packet.duration);
    }

    play_time.store(pt);

    return true;
}

void Track::send_frames(size_t session_generation)
{
    while (!packet_queue.empty())
    {
        Stream::Packet &frame = packet_queue.front();

        if (frame.session_generation == session_generation)
        {
            auto [data, bytes_to_send] = frame.get_next_media_unit();

            if (bytes_to_send)
            {
                uint32_t offset = 0;

                while (offset < uint32_t(bytes_to_send))
                {
                    RTPPacket packet(ssrc, initial_timestamp + frame.timestamp, bytes_to_send, data, offset,
                                     sequence_number++, is_video);

                    if (!packet.size)
                    {
                        throw Exception("RTPPacket::size == 0");
                    }

                    transport.send(packet.data, packet.size);

                    offset += packet.payload_size;
                }

                play_time = stream.sample_rate_to_npt(frame.timestamp);
            }
        }

        packet_queue.pop();
    }
}

uint32_t Track::get_timestamp()
{
    return initial_timestamp + stream.npt_to_sample_rate(play_time.load().get_time());
}

std::string_view Track::get_control_id()
{
    return control_id;
}

uint16_t Track::get_sequence_number()
{
    return sequence_number;
}

void Track::set_play_range(std::pair<NPT, NPT> play_range)
{
}

void Track::set_play_time(float npt)
{
    stream.seek(stream.npt_to_sample_rate(npt));

    play_time.store(npt);
}

void Track::set_play_range_end(NPT npt)
{
    play_range_end.store(npt);
}
