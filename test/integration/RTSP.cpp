#include "RTSPTest.h"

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

    for (auto p : describe_test_response_parts)
    {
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
    const char setup_message_2[] = "SETUP rtsp://example.com/sample/streamid=1 RTSP/1.0\n"
                                   "CSeq: 303\n"
                                   "Transport: RTP/AVP;unicast;client_port=4588-4589\n\n";

    std::string response = make_request(setup_test_message, sizeof(setup_test_message) - 1);
    std::string response_2 = make_request(setup_message_2, sizeof(setup_message_2) - 1);

    std::string play_message =
        build_control_message(response, play_test_message_non_aggr_fmt, sizeof(play_test_message_non_aggr_fmt));

    HANDLE_INT_RESULT(send(get_fd(), play_message.data(), play_message.size(), 0));

    response.replace(0, response.size(), response.size(), 0);

    int n = receive(response.data(), response.size());
    HANDLE_INT_RESULT(n);

    response.resize(n);
    ASSERT_EQ(response, "RTSP/1.0 460 Only Aggregate Operation Allowed\n\n");
}

TEST_F(RTSPTest, PlayRequest)
{
    const char setup_message_2[] = "SETUP rtsp://example.com/sample/streamid=1 RTSP/1.0\n"
                                   "CSeq: 303\n"
                                   "Transport: RTP/AVP;unicast;client_port=4588-4589\n\n";

    int udp_fd = bind_udp_socket();

    std::string response = make_request(setup_test_message, sizeof(setup_test_message) - 1);
    std::string response_2 = make_request(setup_message_2, sizeof(setup_message_2) - 1);

    std::string play_message = build_control_message(response, play_test_message_fmt, sizeof(play_test_message_fmt));

    HANDLE_INT_RESULT(send(get_fd(), play_message.data(), play_message.size(), 0));

    response.replace(0, response.size(), response.size(), 0);

    int n = receive(response.data(), response.size());
    HANDLE_INT_RESULT(n);

    std::cout << response;

    for (auto p : play_test_response_parts)
    {
        ASSERT_NE(response.find(p), std::string::npos);
    }

    // TODO test this and break loop
    response = receive_udp(udp_fd);

    std::cout << "UDP: " << response;
}

TEST_F(RTSPTest, PauseRequest)
{
    std::string response = make_request(setup_test_message, sizeof(setup_test_message) - 1);

    std::string pause_message = build_control_message(response, pause_test_message_fmt, sizeof(pause_test_message_fmt));

    HANDLE_INT_RESULT(send(get_fd(), pause_message.data(), pause_message.size(), 0));

    response.replace(0, response.size(), response.size(), 0);

    int n = receive(response.data(), response.size());
    HANDLE_INT_RESULT(n);

    for (auto p : pause_test_response_parts)
    {
        ASSERT_NE(response.find(p), std::string::npos);
    }
}
