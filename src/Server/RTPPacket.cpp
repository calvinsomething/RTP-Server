#include "RTPPacket.h"

#include <algorithm>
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
    uint32_t header[3] = {
        version_bits | (is_video * payload_type_video_bits) | sequence_number,
        uint32_t(timestamp),
        uint32_t(ssrc),
    };

    int remaining = size - offset;

    this->data = new uint8_t[sizeof(header) + max_size];

    // RTP Header
    write(header, sizeof(header));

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

        constexpr int fu_a_type = 28; // Values equal to 28 and 29 in the type field of the FU indicator octet
                                      // identify an FU-A and an FU-B, respectively. (FU-B is for interleaved packets)

        uint8_t nal_header = *data;

        // FU Indicator
        write(uint8_t((nal_header & (15 << 4)) | fu_a_type));

        // FU Header
        write(uint8_t(SER | (nal_header & 15)));
    }
    else // sending Single NAL Unit Packet or Aggregation Packet
    {
        payload_size = size;
    }

    // NAL Payload
    write(data + offset, payload_size);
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
