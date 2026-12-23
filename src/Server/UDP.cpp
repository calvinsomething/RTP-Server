#include "UDP.h"

#include <iostream>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cstdint>
#include <queue>
#include <type_traits>

#include "../util/Locker.h"
#include "Exception.h"

auto even_ports = new Locker<std::queue<uint16_t>>;
struct InitPorts
{
    InitPorts()
    {
        even_ports->use([](std::remove_reference_t<decltype(*even_ports)>::type &ep) {
            // 15 pairs of ports
            for (uint16_t port : {
                     5004,
                     5006,
                     5008,
                     5010,
                     5012,
                     5014,
                     5016,
                     5018,
                     5020,
                     5022,
                     5024,
                     5026,
                     5028,
                     5030,
                     5032,
                     5034,
                 })
            {
                ep.push(port);
            }
        });
    }
};
static InitPorts __init_ports;

namespace UDP
{
uint16_t get_even_port()
{
    uint16_t port = 0;

    even_ports->use([&port](std::remove_reference_t<decltype(*even_ports)>::type &ep) {
        if (!ep.empty())
        {
            port = ep.front();
            ep.pop();
        }
    });

    return port;
}

void insert_even_port(uint16_t port)
{
    even_ports->use([=](std::remove_pointer_t<decltype(even_ports)>::type &ep) { ep.push(port); });
}

// Socket
Socket::Socket(Socket &&other) noexcept
{
    swap(other);
}

void Socket::swap(Socket &other) noexcept
{
    std::swap(socket_fd, other.socket_fd);
    std::swap(port, other.port);
}

Socket &Socket::operator=(Socket other)
{
    reset();
    swap(other);
    return *this;
}

Socket::~Socket()
{
    reset();
}

void Socket::reset() noexcept
{
    if (port && port % 2 == 0)
    {
        insert_even_port(port);
    }

    if (socket_fd >= 0)
    {
        close(socket_fd);
    }

    port = 0;
    socket_fd = -1;
}

bool Socket::bind()
{
    return bind(get_even_port());
}

bool Socket::bind(uint16_t port)
{
    reset();

    socket_fd = socket(AF_INET6, SOCK_DGRAM, IPPROTO_UDP);
    if (socket_fd < 0)
    {
        throw Exception(strerror(errno));
    }

    sockaddr_in6 address{};
    address.sin6_addr = in6addr_any;
    address.sin6_port = htons(port);
    address.sin6_family = AF_INET6;

    if (::bind(socket_fd, reinterpret_cast<sockaddr *>(&address), sizeof(address)) < 0)
    {
        throw Exception(strerror(errno));
    }

    Socket::port = port;

    return true;
}

void Socket::connect(sockaddr_in6 client_addr)
{
    if (::connect(socket_fd, reinterpret_cast<sockaddr *>(&client_addr), sizeof(client_addr)) < 0)
    {
        throw Exception(Exception::Prefix{"Failed to connect UDP socket: "}, strerror(errno));
    }
    std::cout << "Connected on client port " << ntohs(client_addr.sin6_port) << "\n";

    for (char c : client_addr.sin6_addr.s6_addr)
    {
        std::cout << int(c);
    }
    std::cout << "\n";
}

void Socket::send(uint8_t *data, size_t size)
{
    if (::send(socket_fd, data, size, 0) < 0)
    {
        throw Exception(Exception::Prefix{"Failed to send on UDP socket: "}, strerror(errno));
    }
}

uint16_t Socket::get_port()
{
    return port;
}

}; // namespace UDP
