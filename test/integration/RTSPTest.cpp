#include "RTSPTest.h"

#include <netinet/in.h>
#include <sys/poll.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <thread>

#include "../src/Server/Server.h"

bool do_sleep()
{
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
    return true;
}

RTSPTest::RTSPTest()
{
    start_server();

    fd = socket(AF_INET6, SOCK_STREAM, IPPROTO_TCP);
    HANDLE_INT_RESULT(fd);

    struct sockaddr_in6 addr{};
    addr.sin6_port = htons(RTSP_PORT);
    addr.sin6_addr = in6addr_loopback;
    addr.sin6_family = AF_INET6;

    int connection;
    do
    {
        connection = connect(fd, reinterpret_cast<sockaddr *>(&addr), sizeof(addr));
    } while (connection == -1 && errno == ECONNREFUSED && do_sleep());

    HANDLE_INT_RESULT(connection);
}

RTSPTest::~RTSPTest()
{
    close(fd);

    HANDLE_INT_RESULT(kill(child_pid, SIGINT));

    int status = 0;
    HANDLE_INT_RESULT(waitpid(child_pid, &status, 0));

    if (WIFSIGNALED(status))
    {
        std::cout << "Child killed by signal: " << WTERMSIG(status) << "\n";
    }
}

int RTSPTest::get_fd() const
{
    return fd;
}

void RTSPTest::start_server()
{
    child_pid = fork();
    HANDLE_INT_RESULT(child_pid);

    if (!child_pid)
    {
        // child process execution path
        HANDLE_INT_RESULT(execl(BINARY_DIR "/RTP-Server", "RTP-Server", nullptr));
    }
}

int RTSPTest::receive(char *buffer, size_t buffer_size)
{
    struct pollfd config{};
    config.fd = fd;
    config.events = POLLIN;

    int event_count = poll(&config, 1, 1000);

    if (event_count < 1)
    {
        return event_count;
    }

    return recv(fd, buffer, buffer_size, 0);
}

std::string RTSPTest::get_session_id(const std::string &response)
{
    const char *prefix = "Session: ";

    size_t session_index = response.find(prefix);

    if (session_index == std::string::npos)
    {
        EXPECT_NE(session_index, std::string::npos);
        return "";
    }

    session_index += sizeof("Session: ") - 1;

    size_t session_end = response.find('\n', session_index);

    if (session_end == std::string::npos)
    {
        EXPECT_NE(session_end, std::string::npos);
        return "";
    }

    size_t session_id_len = session_end - session_index;

    return response.substr(session_index, session_id_len);
}

std::string RTSPTest::build_control_message(const std::string &response, const char *message_fmt,
                                            size_t message_fmt_size)
{
    std::string session_id = get_session_id(response);

    size_t message_size = message_fmt_size - sizeof("%s") + session_id.size(); // size of test message fmt + session ID

    std::string message(message_size, 0);

    std::sprintf(message.data(), message_fmt, session_id.c_str());

    return message;
}
