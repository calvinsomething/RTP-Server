#include "RTPPacket.h"

#include <algorithm>
#include <netinet/in.h>
#include <string.h>
#include <utility>

//	  0                   1                   2                   3
//    0 1 2 3 4 5 6 7 8 9 0 1 2 3 4 5 6 7 8 9 0 1 2 3 4 5 6 7 8 9 0 1
//   +-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
//   |V=2|P|X|  CC   |M|     PT      |       sequence number         |
//   +-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
//   |                           timestamp                           |
//   +-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
//   |           synchronization source (SSRC) identifier            |
//   +=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+
//   |            contributing source (CSRC) identifiers             |
//   |                             ....                              |
//   +-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
//
//   0                   1                   2                   3
//   0 1 2 3 4 5 6 7 8 9 0 1 2 3 4 5 6 7 8 9 0 1 2 3 4 5 6 7 8 9 0 1
//  +-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
//  |F|NRI|  Type   |                                               |
//  +-+-+-+-+-+-+-+-+                                               |
//  |                                                               |
//  |             one or more aggregation units                     |
//  |                                                               |
//  |                               +-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
//  |                               :...OPTIONAL RTP padding        |
//  +-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
//
// NAL Header / FU Indicator
// +---------------+
// |0|1|2|3|4|5|6|7|
// +-+-+-+-+-+-+-+-+
// |F|NRI|  Type   |
// +---------------+
//
// FU Header
// +---------------+
// |0|1|2|3|4|5|6|7|
// +-+-+-+-+-+-+-+-+
// |S|E|R|  Type   |
// +---------------+

// (P) padding, (X) header extension, (CC) CSRC, all == 0
RTPPacket::RTPPacket(int32_t ssrc, int32_t timestamp, int size, uint8_t *data, uint32_t offset,
                     uint16_t sequence_number, bool is_video)
{
    constexpr uint32_t version_bits = 2u << 30;
    constexpr uint32_t payload_type_video_bits = 32u << 16;
    constexpr uint32_t marker_bit = 1u << 23;

    uint32_t header[3] = {
        htonl(version_bits | (payload_type_video_bits * is_video) | sequence_number),
        htonl(timestamp),
        htonl(ssrc),
    };

    this->data = new uint8_t[sizeof(header) + max_size];

    write(header, sizeof(header));

    if (is_video)
    {
        load_avcc(ssrc, timestamp, size, data, offset);
    }
    else
    {
        load_aac(ssrc, timestamp, size, data, offset);
    }

    write(data + offset, payload_size);
}

void RTPPacket::load_avcc(int32_t ssrc, int32_t timestamp, int size, uint8_t *data, uint32_t offset)
{
    int remaining = size - offset;

    if (remaining > int(max_size) || offset) // sending Fragmentation Unit
    {
        payload_size = std::min<uint32_t>(remaining, max_size - 2); // 2 bytes for FU header + FU indicator

        // S = 1 for first fragment
        // E = 1 for last fragment
        // R = 0 reserved bit always ignored
        uint8_t SER = 0;
        if (!offset)
        {
            SER = 1 << 7;
        }
        else if (size_t(remaining) <= payload_size)
        {
            SER = 1 << 6;
        }

        constexpr uint8_t fu_a_type =
            28; // Values equal to 28 and 29 in the type field of the FU indicator octet
                // identify an FU-A and an FU-B, respectively. (FU-B is for interleaved packets)

        uint8_t nal_header = *data;

        // FU Indicator
        write(uint8_t((nal_header & (0x0F << 4)) | fu_a_type));

        // FU Header
        write(uint8_t(SER | (nal_header & 0x0F)));
    }
    else // sending Single NAL Unit Packet or Aggregation Packet
    {
        payload_size = size;
    }
}

// MPEG-4 Elementary Streams:
// If the AU-header is not configured empty, then the AU-
// headers-length is a two octet field that specifies the length in bits
// of the immediately following AU-headers, excluding the padding bits.
//
// When present, the AU Header Section consists of the AU-headers-length
// field, followed by a number of AU-headers.
// +-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+- .. -+-+-+-+-+-+-+-+-+-+
// |AU-headers-length|AU-header|AU-header|      |AU-header|padding|
// |                 |   (1)   |   (2)   |      |   (n)   | bits  |
// +-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+- .. -+-+-+-+-+-+-+-+-+-+
// AAC-hbr:
// For each AAC frame contained in the payload, there MUST be an AU-header
// in the AU Header Section to provide:
//
// a) the size of each AAC frame in the payload and
//
// b) index information for computing the sequence (and hence timing) of
// each AAC frame.
//
// To code the maximum size of an AAC frame requires 13 bits.
// Therefore, in this configuration 13 bits are allocated to the AU-
// size, and 3 bits to the AU-Index(-delta) field.  Thus, each AU-header
// has a size of 2 octets.  Each AU-Index field MUST be coded with the
// value 0.
void RTPPacket::load_aac(int32_t ssrc, int32_t timestamp, int size, uint8_t *data, uint32_t offset)
{
    constexpr size_t max_frame_size = 8191; // bytes/octets

    uint16_t au_headers_length = 16u, au_header = uint16_t(size) << 3;

    write(htons(au_headers_length));
    write(htons(au_header));

    int remaining = size - offset;

    if (remaining > int(max_size) || offset) // sending Fragmentation Unit
    {
        payload_size = std::min<uint32_t>(remaining, max_size - 4); // 4 bytes for AU headers length + AU header
    }
    else
    {
        payload_size = size;
    }
}

void RTPPacket::write(void *bytes, size_t n)
{
    memcpy(this->data, bytes, n);
    this->size += n;
}

void RTPPacket::swap(RTPPacket &other) noexcept
{
    std::swap(data, other.data);
    std::swap(payload_size, other.payload_size);
    std::swap(size, other.size);
}

RTPPacket::RTPPacket(RTPPacket &&other) noexcept
{
    swap(other);
}

RTPPacket &RTPPacket::operator=(RTPPacket other) noexcept
{
    swap(other);
    return *this;
}

RTPPacket::~RTPPacket()
{
    if (data)
    {
        delete[] data;
    }
}
