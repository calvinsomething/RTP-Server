#pragma once

// Requests
inline const char describe_test_message[] = "DESCRIBE rtsp://192.168.1.100:8554/sample RTSP/1.0\r\n"
                                            "CSeq: 2\r\n"
                                            "User-Agent: LibVLC/3.0.18 (Live555 Streaming Media v2016.11.28)\r\n"
                                            "Accept: application/sdp\r\n\r\n";

inline const char duplicate_header_test[] = "DESCRIBE rtsp://192.168.1.100:8554/sample RTSP/1.0\r\n"
                                            "Accept: application/sdp\r\n"
                                            "Accept: application/rtsl, text/html\r\n\r\n";

inline const char broken_header_message[] = "DESCRIBE rtsp://192.168.1.100:8554/sample RTSP/1.0\r\n"
                                            "BROKEN HEADER\r\n\r\n";

inline const char options_test_message[] = "OPTIONS rtsp://192.168.1.100:8554/sample RTSP/1.0\r\n"
                                           "CSeq: 2\r\n"
                                           "User-Agent: LibVLC/3.0.18 (Live555 Streaming Media v2016.11.28)\r\n\r\n";

inline const char setup_test_message[] = "SETUP rtsp://example.com/sample/streamid=0 RTSP/1.0\r\n"
                                         "CSeq: 302\r\n"
                                         "Transport: RTP/AVP;unicast;client_port=4588-4589\r\n\r\n";

inline const char setup_test_message_fmt[] = "SETUP rtsp://example.com/sample/streamid=1 RTSP/1.0\r\n"
                                             "CSeq: 303\r\n"
                                             "Session: %s\r\n"
                                             "Transport: RTP/AVP;unicast;client_port=4590-4591\r\n\r\n";

inline const char setup_test_message_2[] = "SETUP rtsp://example.com/sample/streamid=1 RTSP/1.0\r\n"
                                           "CSeq: 303\r\n"
                                           "Transport: RTP/AVP;unicast;client_port=4590-4591\r\n\r\n";

inline const char play_test_message_fmt[] = "PLAY rtsp://example.com/sample RTSP/1.0\r\n"
                                            "CSeq: 302\r\n"
                                            "Session: %s\r\n"
                                            "Range: npt=0-\r\n\r\n";

inline const char play_test_message_non_aggr_fmt[] = "PLAY rtsp://example.com/sample/streamid=0 RTSP/1.0\r\n"
                                                     "CSeq: 302\r\n"
                                                     "Session: %s\r\n"
                                                     "Range: npt=10-15\r\n\r\n";

inline const char pause_test_message_fmt[] = "PAUSE rtsp://example.com/sample RTSP/1.0\r\n"
                                             "CSeq: 302\r\n"
                                             "Session: %s\r\n\r\n";

// Responses
inline const char *options_test_response_parts[] = {
    "RTSP/1.0 200 OK\r\n",
    "CSeq: 2\r\n",
    "Public: OPTIONS, DESCRIBE, SETUP, TEARDOWN, PLAY, PAUSE\r\n",
};

inline const char *describe_test_response_parts[] = {
    "RTSP/1.0 200 OK\r\n",
    "CSeq: 2\r\n",
    "Content-Type: application/sdp",
    "Content-Length: ",
    "v=0\r\n",
    "o=- 0 0 IN IP4 127.0.0.1\r\n",
    "s=No Name\r\n",
    "t=0 0\r\n",
    "a=tool:libavformat 58.76.100\r\n",
    "m=video 0 RTP/AVP 96\r\n",
    "b=AS:6650\r\n",
    "a=rtpmap:96 H264/90000\r\n",
    "a=fmtp:96 packetization-mode=1; sprop-parameter-sets=Z2QAKqzZQHgCJ+WEAAADAAQAAAMB4Dxgxlg=,aOvhcsiw; "
    "profile-level-id=64002A\r\n",
    "a=control:streamid=0\r\n",
    "m=audio 0 RTP/AVP 97\r\n",
    "b=AS:128\r\n",
    "a=rtpmap:97 MPEG4-GENERIC/48000/2\r\n",
    "a=fmtp:97 profile-level-id=1;mode=AAC-hbr;sizelength=13;indexlength=3;indexdeltalength=3; config=119056E500\r\n",
    "a=control:streamid=1\r\n\r\n",
};

inline const char *setup_test_response_parts[] = {
    "RTSP/1.0 200 OK\r\n",
    "CSeq: 302\r\n",
    "Date: ",
    "Session: ",
    "Transport: RTP/AVP;unicast;client_port=4588-4589;server_port=5004-5005\r\n",
};

inline const char *play_test_response_parts[] = {
    "RTSP/1.0 200 OK\r\n",
    "CSeq: 302\r\n",
    "Date: ",
    "Range: npt=0-\r\n",
    "RTP-Info: url=rtsp://example.com/sample/streamid=0;seq=",
    ";rtptime:",
    "url=rtsp://example.com/sample/streamid=0;seq=",
};

inline const char *pause_test_response_parts[] = {
    "RTSP/1.0 200 OK\r\n",
    "CSeq: 302\r\n",
    "Date: ",
};
