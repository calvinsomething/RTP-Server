#include "RTPTransport.h"

#include <algorithm>
#include <cctype>
#include <set>
#include <string>

#include "../util/misc.h"
#include "Exception.h"
#include "UDP.h"

// RFC:
// Transports are comma separated, listed in order of preference.
// Parameters may be added to each transport, separated by a semicolon.
// The syntax for the transport specifier is:
//		transport/profile/lower-transport

RTPTransport::RTPTransport(sockaddr_in6 client_addr, std::string_view request_header_value)
{
    size_t i = request_header_value.find(';');
    if (i == std::string::npos)
    {
        throw Exception("Invalid transport spec.");
    }

    std::string lower_case_header_value(request_header_value.size(), 0);
    std::transform(request_header_value.begin(), request_header_value.end(), lower_case_header_value.data(), tolower);

    std::string *parts_dst[] = {&protocol, &profile, &lower_transport};
    std::string_view specifier{lower_case_header_value.begin(), lower_case_header_value.begin() + i};

    auto parts_src = util::split(specifier, '/');
    for (size_t i = 0; i < parts_src.size(); ++i)
    {
        parts_dst[i]->assign(parts_src[i]);
    }

    if (protocol != "rtp")
    {
        throw Exception("Invalid transport protocol.");
    }

    if (profile != "avp")
    {
        throw Exception("Invalid transport profile.");
    }

    if (!lower_transport.empty() && lower_transport != "udp")
    {
        throw Exception("Invalid lower-transport.");
    }

    auto parameters = util::split({lower_case_header_value.begin() + i + 1, lower_case_header_value.end()}, ';');
    for (auto parameter : parameters)
    {
        set_parameter(parameter);
    }

    if (!unicast)
    {
        throw Exception("Missing transport delivery option: unicast");
    }

    if (!client_ports.first)
    {
        throw Exception("Missing transport delivery option: client_port");
    }

    bind();

    client_addr.sin6_port = htons(client_ports.first);

    rtp_socket.connect(client_addr);

    int rtcp_port = client_ports.second;
    if (!rtcp_port)
    {
        rtcp_port = client_ports.first + 1;
    }

    client_addr.sin6_port = htons(rtcp_port);

    rtcp_socket.connect(client_addr);
}

void RTPTransport::bind()
{
    std::set<uint16_t> attempted_ports;

    while (!rtp_socket.bind() || !rtcp_socket.bind(rtp_socket.get_port() + 1))
    {
        uint16_t rtp_port = rtp_socket.get_port();

        if (attempted_ports.contains(rtp_port)) // failed to bind on any available port
        {
            throw Exception("Failed to bind RTP/RTCP socket pair.");
        }

        attempted_ports.insert(rtp_port);
    }

    server_ports.first = rtp_socket.get_port();
    server_ports.second = rtcp_socket.get_port();
}

void RTPTransport::set_parameter(std::string_view parameter)
{
    size_t i = parameter.find('=');

    if (i != std::string::npos)
    {
        std::string_view key(parameter.begin(), parameter.begin() + i),
            value(parameter.begin() + i + 1, parameter.end());

        if (key == "client_port")
        {
            set_client_ports(value);
        }
        else if (key == "mode" && value != "play")
        {
            throw Exception(Exception::Prefix{"Unsupported transport mode: "}, value);
        }
    }
    else if (parameter == "unicast")
    {
        unicast = true;
    }
}

void RTPTransport::set_client_ports(std::string_view value)
{
    size_t i = value.find('-');

    if (i == std::string::npos)
    {
        i = value.size();
    }

    auto result = std::from_chars(value.begin(), value.begin() + i, client_ports.first);
    if (result.ec != std::errc{})
    {
        throw Exception("Invalid RTP client_ports: %s", value);
    }
    if (i != value.size())
    {
        auto begin = value.begin() + i + 1;
        auto result = std::from_chars(begin, value.end(), client_ports.second);
        if (result.ec != std::errc{} || client_ports.second != client_ports.first + 1)
        {
            throw Exception(Exception::Prefix{"Invalid RTCP client_port: "}, std::string_view(begin, value.end()));
        }
    }

    if (client_ports.first % 2)
    {
        --client_ports.first;
        if (client_ports.second)
        {
            --client_ports.second;
        }
    }
}

std::string RTPTransport::get_string()
{
    std::string s(128, 0);

    std::string::iterator cursor = s.begin() + std::sprintf(s.data(), "%s/%s", protocol.c_str(), profile.c_str());

    if (!lower_transport.empty())
    {
        cursor += std::sprintf(cursor.base(), "/%s", lower_transport.c_str());
    }

    std::transform(s.begin(), cursor, s.begin(), toupper);

    cursor += std::sprintf(cursor.base(), ";unicast;client_port=%d", client_ports.first);
    if (client_ports.second)
    {
        cursor += std::sprintf(cursor.base(), "-%d", client_ports.second);
    }

    cursor += std::sprintf(cursor.base(), ";server_port=%d", server_ports.first);

    if (server_ports.second)
    {
        cursor += std::sprintf(cursor.base(), "-%d", server_ports.second);
    }

    s.resize(cursor - s.begin());

    return s;
}

void RTPTransport::send(uint8_t *data, size_t size)
{
    rtp_socket.send(data, size);
}
