#pragma once

#include <cstddef>
#include <cstdint>
#include <type_traits>

class RTPPacket
{
    static constexpr size_t max_size = 1472; // typical default max RTP packet size: MTU ~= 1500

  public:
    RTPPacket(int32_t ssrc, int32_t timestamp, int size, uint8_t *data, uint32_t offset, uint16_t sequence_number,
              bool is_video);

    RTPPacket(RTPPacket &&other) noexcept;
    RTPPacket &operator=(RTPPacket other) noexcept;

    ~RTPPacket();

    uint8_t *data = 0;
    uint32_t size = 0, payload_size = 0;

  private:
    // Video
    void load_avcc(int32_t ssrc, int32_t timestamp, int size, uint8_t *data, uint32_t offset);

    // Audio
    void load_aac(int32_t ssrc, int32_t timestamp, int size, uint8_t *data, uint32_t offset);

    template <typename T, typename enable = void> void write(T t)
    {
    }

    template <typename T, std::enable_if<!std::is_pointer_v<T>> enable> void write(const T &t)
    {
        *reinterpret_cast<T *>(this->data + size) = t;
        size += sizeof(T);
    }

    void swap(RTPPacket &other) noexcept;

    void write(void *bytes, size_t n);
};
