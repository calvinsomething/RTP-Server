#pragma once

#include <netinet/in.h>

#include <cstddef>
#include <cstdint>

namespace UDP
{
uint16_t get_even_port();
void insert_even_port(uint16_t port);

class Socket
{
  public:
    Socket() = default;

    Socket(const Socket &other) = delete;
    Socket(Socket &&other) noexcept;

    Socket &operator=(Socket other);

    ~Socket();

    bool bind();
    bool bind(uint16_t port);

    void connect(sockaddr_in6 client_addr);
    void send(uint8_t *data, size_t size);

    uint16_t get_port();

  private:
    int socket_fd = -1;
    uint16_t port = 0;

    void reset() noexcept;

    void swap(Socket &other) noexcept;
};
}; // namespace UDP
