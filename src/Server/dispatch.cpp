#include "dispatch.h"

#include <iostream>
#include <optional>
#include <syncstream>

#include "Exception.h"
#include "RTSPRequest.h"
#include "RTSPResponse.h"
#include "Server/Media.h"
#include "Session.h"
#include "util/NPT.h"
#include "util/misc.h"

// Type "g" designates general request headers to be found in both requests
// and responses, type "R" designates request headers, type "r" designates
// response headers, and type "e" designates entity header fields.
//
//  Header               type   support   methods
//
//  Accept               R      opt.      entity
//  Accept-Encoding      R      opt.      entity
//  Accept-Language      R      opt.      all
//  Allow                r      opt.      all
//  Authorization        R      opt.      all
//  Bandwidth            R      opt.      all
//  Blocksize            R      opt.      all but OPTIONS, TEARDOWN
//  Cache-Control        g      opt.      SETUP
//  Conference           R      opt.      SETUP
//  Connection           g      req.      all
//  Content-Base         e      opt.      entity
//  Content-Encoding     e      req.      SET_PARAMETER
//  Content-Encoding     e      req.      DESCRIBE, ANNOUNCE
//  Content-Language     e      req.      DESCRIBE, ANNOUNCE
//  Content-Length       e      req.      SET_PARAMETER, ANNOUNCE
//  Content-Length       e      req.      entity
//  Content-Location     e      opt.      entity
//  Content-Type         e      req.      SET_PARAMETER, ANNOUNCE
//  Content-Type         r      req.      entity
//  CSeq                 g      req.      all
//  Date                 g      opt.      all
//  Expires              e      opt.      DESCRIBE, ANNOUNCE
//  From                 R      opt.      all
//  If-Modified-Since    R      opt.      DESCRIBE, SETUP
//  Last-Modified        e      opt.      entity
//  Proxy-Authenticate
//  Proxy-Require        R      req.      all
//  Public               r      opt.      all
//  Range                R      opt.      PLAY, PAUSE, RECORD
//  Range                r      opt.      PLAY, PAUSE, RECORD
//  Referer              R      opt.      all
//  Require              R      req.      all
//  Retry-After          r      opt.      all
//  RTP-Info             r      req.      PLAY
//  Scale                Rr     opt.      PLAY, RECORD
//  Session              Rr     req.      all but SETUP, OPTIONS
//  Server               r      opt.      all
//  Speed                Rr     opt.      PLAY
//  Transport            Rr     req.      SETUP
//  Unsupported          r      req.      all
//  User-Agent           R      opt.      all
//  Via                  g      opt.      all
//  WWW-Authenticate     r      opt.      all

std::string_view get_endpoint_from_url(std::string_view url)
{
    size_t endpoint_index = util::find_nth_of(url, '/', 3);

    if (endpoint_index != std::string::npos)
    {
        return url.substr(endpoint_index + 1);
    }

    return "";
}

namespace Dispatch
{
RTSPResponse handle_describe(const RTSPRequest &request)
{
    RTSPResponse response;

    std::string_view endpoint = get_endpoint_from_url(request.get_url());

    if (!endpoint.empty())
    {
        auto media = Media::by_basename.find(endpoint);
        if (media != Media::by_basename.end())
        {
            if (request.get_header("accept").find("application/sdp") == std::string::npos)
            {
                response.set_status(RTSPResponse::StatusCode::NotAcceptable);
            }

            response.body = media->second->sdp;

            response.set_header("CSeq", request.get_header("cseq"));

            response.set_header("Date", util::get_date_string(std::chrono::system_clock::now()));

            response.set_header("Content-Type", "application/sdp");

            response.set_header("Content-Length", util::int_to_string(response.body.size()));

            response.set_status(RTSPResponse::StatusCode::OK);
        }
        else
        {
            response.set_status(RTSPResponse::StatusCode::NotFound);
        }
    }
    else
    {
        response.set_status(RTSPResponse::StatusCode::NotFound);
    }

    return response;
}

RTSPResponse handle_setup(const RTSPRequest &request)
{
    std::osyncstream(std::cout) << "HANDLE_SETUP\n";
    RTSPResponse response;

    auto url_parts = util::split(get_endpoint_from_url(request.get_url()), '/');
    if (url_parts.size() == 2)
    {
        std::string session_id = request.get_header("session");

        std::shared_ptr<Session> session = session_id.empty() ? Session::get() : Session::get(session_id);

        Track *track = 0;
        std::optional<Exception> first_exception;

        std::string transport_string = request.get_header("transport");

        // Try all transport header values before throwing exception
        for (std::string_view transport_value : util::split(transport_string, ','))
        {
            try
            {
                track = &session->emplace_track(request.client_addr, std::string(url_parts[0]),
                                                std::string(url_parts[1]), transport_value);
                break;
            }
            catch (Exception &e)
            {
                if (!first_exception.has_value())
                {
                    first_exception.emplace(e);
                }
            }
        }

        if (!track)
        {
            throw first_exception.value();
        }

        response.set_header("CSeq", request.get_header("cseq"));

        response.set_header("Date", util::get_date_string(std::chrono::system_clock::now()));

        response.set_header("Session", session->get_id());

        response.set_header("Transport", track->transport.get_string());

        response.set_status(RTSPResponse::StatusCode::OK);
    }
    else if (url_parts.size() == 1)
    {
        response.set_status(RTSPResponse::StatusCode::AggregateOperationNotAllowed);
    }
    else
    {
        response.set_status(RTSPResponse::StatusCode::NotFound);
    }

    return response;
}

RTSPResponse handle_options(const RTSPRequest &request)
{
    RTSPResponse response;

    response.set_header("CSeq", request.get_header("cseq"));
    response.set_header("Public", "DESCRIBE, SETUP, TEARDOWN, PLAY, PAUSE");

    response.set_status(RTSPResponse::StatusCode::OK);

    return response;
}

// Only supporting NPT format as permitted by the RFC:
// A media server only supporting playback MUST support the npt format
// and MAY support the clock and smpte formats.
RTSPResponse handle_play(const RTSPRequest &request)
{
    RTSPResponse response;

    std::osyncstream(std::cout) << "HANDLE_PLAY: " << request.get_url() << "\n";
    std::string session_id = request.get_header("session");

    std::shared_ptr<Session> session = Session::get(session_id);

    std::string range = request.get_header("range");

    std::string_view endpoint = get_endpoint_from_url(request.get_url());
    if (endpoint.empty())
    {
        response.set_status(RTSPResponse::StatusCode::NotFound);
        return response;
    }

    std::string_view basename;
    bool non_aggregate = 0;
    {
        size_t slash_pos = endpoint.find('/');
        if (slash_pos != std::string::npos)
        {
            basename = endpoint.substr(0, slash_pos);
            non_aggregate = 1;
        }
        else
        {
            basename = endpoint;
        }
    }

    auto media = Media::by_basename.find(basename);
    if (media == Media::by_basename.end())
    {
        response.set_status(RTSPResponse::StatusCode::NotFound);
        return response;
    }
    else if (non_aggregate)
    {
        response.set_status(RTSPResponse::StatusCode::OnlyAggregateOperationAllowed);
        return response;
    }

    response.set_header("CSeq", request.get_header("cseq"));
    response.set_header("Date", util::get_date_string(std::chrono::system_clock::now()));

    Session::PlayResult play_result;

    if (range.empty())
    {
        auto result = session->play();
        if (!result)
        {
            response.set_status(RTSPResponse::StatusCode::OK);
            return response;
        }

        play_result = result.value();
    }
    else
    {
        play_result = session->play(NPT::parse_range_header(range));
    }

    {
        std::string range;
        range.reserve(64);

        range += std::string("npt=") + play_result.play_range.first.sec();

        if (play_result.play_range.second)
        {
            range += '-';
            range += play_result.play_range.second.sec();
        }

        response.set_header("Range", range);
    }

    std::string url = std::string("url=").append(request.get_url()) + '/';

    std::string rtp_info;
    rtp_info.reserve(512);

    for (auto &info : play_result.rtp_info)
    {
        rtp_info += util::join(
                        {
                            std::string(url).append(info.control_id),
                            "seq=" + util::int_to_string(info.sequence_number),
                            "rtptime:" + util::int_to_string(info.timestamp),
                        },
                        ";") +
                    ",\n";
    }
    rtp_info.resize(rtp_info.size() - 2);

    response.set_header("RTP-Info", rtp_info);

    response.set_status(RTSPResponse::StatusCode::OK);

    return response;
}

RTSPResponse handle_pause(const RTSPRequest &request)
{
    // RFC: If the Range header specifies a time outside
    // any currently pending PLAY requests, the error "457 Invalid Range" is
    // returned.

    std::string session_id = request.get_header("session");

    std::shared_ptr<Session> session = Session::get(session_id);

    session->pause();

    RTSPResponse response;

    response.set_header("CSeq", request.get_header("cseq"));

    response.set_header("Date", util::get_date_string(std::chrono::system_clock::now()));

    response.set_status(RTSPResponse::StatusCode::OK);

    return response;
}

RTSPResponse handle_teardown(const RTSPRequest &request)
{
    std::shared_ptr<Session> session = Session::get(request.get_header("session"));

    session->teardown();

    return RTSPResponse();
}
}; // namespace Dispatch
