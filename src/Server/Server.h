#pragma once

#include <atomic>
#include <mutex>
#include <netinet/in.h>

#include <chrono>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <unordered_map>

#include "RTSPRequest.h"
#include "RTSPResponse.h"
#include "util/Locker.h"

// 554 is default, but would require root user priveleges
inline constexpr unsigned RTSP_PORT = 8554;

#define HANDLE_INT_RESULT(result)                                                                                      \
    {                                                                                                                  \
        if (result == -1)                                                                                              \
        {                                                                                                              \
            char buf[512] = {};                                                                                        \
            sprintf(buf, "%s:%d", __FILE__, __LINE__);                                                                 \
            perror(buf);                                                                                               \
            exit(EXIT_FAILURE);                                                                                        \
        }                                                                                                              \
    }

class Server
{
    class Connection
    {
      public:
        Connection(int fd, sockaddr_in6 socket_address);
        ~Connection();

        Connection(const Connection &other) = delete;
        Connection operator=(const Connection &other) = delete;

        Connection(Connection &&other);
        Connection &operator=(Connection &&other);

        int get_fd() const;

        void clear_message();
        void append_to_message(const char *b, size_t n);

        const RTSPRequest &get_request() const;

        void set_expires(std::chrono::steady_clock::time_point time = {});

        bool is_expired();

        std::mutex mutex;

      private:
        int fd = 0;
        const sockaddr_in6 socket_address{};

        std::atomic<std::chrono::steady_clock::time_point> expires;

        std::string message_buffer;

        RTSPRequest request;
    };

  public:
    void listen();
    void serve();
    void interrupt();

  private:
    int listener_socket = 0, rtsp_socket = 0, rtp_socket = 0, rtcp_socket = 0;
    int interrupt_fd = 0, epoll_fd = 0;

    RTSPResponse dispatch(const RTSPRequest &request);

    int get_expected_message_length(int connection, char *b, size_t n);

    void prune_expired_connections();

    RWLocker<std::unordered_map<int, Connection>> connections;
    std::atomic<size_t> expired_connection_count;
};

// rtsp_socket = socket(AF_INET6, SOCK_STREAM, IPPROTO_TCP);
// HANDLE_INT_RESULT(rtsp_socket);

// rtp_socket = socket(AF_INET6, SOCK_DGRAM, IPPROTO_UDP);
// HANDLE_INT_RESULT(rtp_socket);

// rtcp_socket = socket(AF_INET6, SOCK_DGRAM, IPPROTO_UDP);
// HANDLE_INT_RESULT(rtcp_socket);
