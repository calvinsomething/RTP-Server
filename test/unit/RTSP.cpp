#include <gtest/gtest.h>

#include "../test_common.h"
#include "Server/Exception.h"
#include "Server/RTPTransport.h"
#include "Server/RTSPRequest.h"
#include "Server/Stream.h"

TEST(RTSPRequestTest, ParseRequestLine)
{
    RTSPRequest request(describe_test_message);

    ASSERT_EQ(request.get_method(), "DESCRIBE");

    ASSERT_EQ(request.get_url(), "rtsp://192.168.1.100:8554/sample");

    ASSERT_EQ(request.get_version(), "RTSP/1.0");
}

TEST(RTSPRequestTest, ParseHeaders)
{
    RTSPRequest request(describe_test_message);

    ASSERT_EQ(request.get_header("cseq"), "2");

    ASSERT_EQ(request.get_header("user-agent"), "LibVLC/3.0.18 (Live555 Streaming Media v2016.11.28)");

    ASSERT_EQ(request.get_header("accept"), "application/sdp");
}

TEST(RTSPRequestTest, DuplicateHeader)
{
    RTSPRequest request(duplicate_header_test);

    ASSERT_EQ(request.get_header("accept"), "application/sdp, application/rtsl, text/html");
}

TEST(RTSPRequestTest, RequestException)
{
    ASSERT_THROW(RTSPRequest{broken_header_message}, Exception);
}

TEST(RTPTransportTest, RTPTransport)
{
    RTPTransport transport{sockaddr_in6{}, "RTP/AVP;unicast;client_port=4588-4589"};
}

TEST(CreateSDPTest, CreateSDP)
{
    Stream s;
    s.load(MEDIA_DIRECTORY "/sample.mp4", Stream::MediaType::AVMEDIA_TYPE_VIDEO);

    std::string sdp = s.get_sdp();

    ASSERT_EQ(sdp, R"(v=0
o=- 0 0 IN IP4 127.0.0.1
s=No Name
t=0 0
a=tool:libavformat 58.76.100
m=video 0 RTP/AVP 96
b=AS:6650
a=rtpmap:96 H264/90000
a=fmtp:96 packetization-mode=1; sprop-parameter-sets=Z2QAKqzZQHgCJ+WEAAADAAQAAAMB4Dxgxlg=,aOvhcsiw; profile-level-id=64002A
a=control:streamid=0
m=audio 0 RTP/AVP 97
b=AS:128
a=rtpmap:97 MPEG4-GENERIC/48000/2
a=fmtp:97 profile-level-id=1;mode=AAC-hbr;sizelength=13;indexlength=3;indexdeltalength=3; config=119056E500
a=control:streamid=1
)");
}
