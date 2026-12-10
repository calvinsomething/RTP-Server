#include "RTSPTest.h"

#include <syncstream>
#include <sys/socket.h>

#include <cstdio>

#include "../src/Server/Server.h"
#include "../test_common.h"

TEST_F(RTSPTest, DescribeRequest)
{
    int result = send(get_fd(), describe_test_message, sizeof(describe_test_message) - 1, 0);
    HANDLE_INT_RESULT(result);

    std::string b(2048, 0);

    result = receive(b.data(), b.size());
    HANDLE_INT_RESULT(result);

    for (auto p : describe_test_response_parts)
    {
        ASSERT_NE(b.find(p), std::string::npos);
    }
}

TEST_F(RTSPTest, SplitDescribeRequest)
{
    int n = sizeof(describe_test_message) - 1;
    size_t half = n / 2;

    HANDLE_INT_RESULT(send(get_fd(), describe_test_message, half, 0));

    HANDLE_INT_RESULT(send(get_fd(), describe_test_message + half, n - half, 0));

    std::string b(2048, 0);
    n = receive(b.data(), b.size());
    HANDLE_INT_RESULT(n);

    std::cout << b;

    for (auto p : describe_test_response_parts)
    {
        std::cout << "finding: " << p;
        ASSERT_NE(b.find(p), std::string::npos);
    }
}

TEST_F(RTSPTest, OptionsRequest)
{
    HANDLE_INT_RESULT(send(get_fd(), options_test_message, sizeof(options_test_message) - 1, 0));

    std::string buffer(2048, 0);

    int n = receive(buffer.data(), buffer.size());
    HANDLE_INT_RESULT(n);

    for (auto p : options_test_response_parts)
    {
        ASSERT_NE(buffer.find(p), std::string::npos);
    }
}

TEST_F(RTSPTest, SetupRequest)
{
    std::string response = make_request(setup_test_message, sizeof(setup_test_message) - 1);

    for (auto p : setup_test_response_parts)
    {
        ASSERT_NE(response.find(p), std::string::npos);
    }
}

TEST_F(RTSPTest, PlayNonAggregateRequest)
{
    std::string setup_response = make_request(setup_test_message, sizeof(setup_test_message) - 1);

    std::string session_id = get_session_id(setup_response);

    std::string setup_2_message =
        build_control_message(session_id, setup_test_message_fmt, sizeof(setup_test_message_fmt));

    make_request(setup_2_message.data(), setup_2_message.size());

    std::string play_message =
        build_control_message(session_id, play_test_message_non_aggr_fmt, sizeof(play_test_message_non_aggr_fmt));

    std::string play_response = make_request(play_message.data(), play_message.size());

    ASSERT_EQ(play_response, "RTSP/1.0 460 Only Aggregate Operation Allowed\r\nCSeq: 302\r\n\r\n");
}

TEST_F(RTSPTest, PlayRequest)
{
    int udp_fd = bind_udp_socket(4588);
    int udp_2_fd = bind_udp_socket(4590);

    std::string setup_response = make_request(setup_test_message, sizeof(setup_test_message) - 1);

    std::string session_id = get_session_id(setup_response);

    std::string setup_2_message =
        build_control_message(session_id, setup_test_message_fmt, sizeof(setup_test_message_fmt));

    make_request(setup_2_message.data(), setup_2_message.size());

    std::string play_message = build_control_message(session_id, play_test_message_fmt, sizeof(play_test_message_fmt));

    std::string play_response = make_request(play_message.data(), play_message.size());

    for (auto p : play_test_response_parts)
    {
        ASSERT_NE(play_response.find(p), std::string::npos);
    }

    std::string udp_response = receive_udp(udp_fd);
    std::string udp_response_2 = receive_udp(udp_2_fd);

    std::cout << "UDP: " << udp_response;
}

TEST_F(RTSPTest, PauseRequest)
{
    std::string setup_response = make_request(setup_test_message, sizeof(setup_test_message) - 1);

    std::string session_id = get_session_id(setup_response);

    std::string pause_message =
        build_control_message(session_id, pause_test_message_fmt, sizeof(pause_test_message_fmt));

    std::string pause_response = make_request(pause_message.data(), pause_message.size());

    for (auto p : pause_test_response_parts)
    {
        ASSERT_NE(pause_response.find(p), std::string::npos);
    }
}
