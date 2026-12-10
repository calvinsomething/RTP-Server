#include "RTSPResponse.h"
#include "Exception.h"
#include "util/misc.h"

// Response    =     Status-Line         ; Section 7.1
//                  *(    general-header      ; Section 5
//                  |     response-header     ; Section 7.1.2
//                  |     entity-header )     ; Section 8.1
//                        CRLF
//                        [ message-body ]    ; Section 4.3

// marshal should only be called once, when the response is ready to be sent.
// RTSPResponse::body will be modified in place, updating line endings.
void RTSPResponse::marshal()
{
    buffer.clear();

    buffer.reserve(80 + headers.size() * 80);

    buffer.append("RTSP/1.0 ");
    buffer.append(status);
    buffer.append("\r\n");

    for (auto &h : headers)
    {
        buffer.append(h.first + ": " + h.second);
        buffer.append("\r\n");
    }
    buffer.append("\r\n");

    if (!body.empty())
    {
        util::replace_all(body, "\n", "\r\n");
        buffer.append(body);
    }
}

const char *RTSPResponse::get_data() const
{
    return buffer.data();
}

size_t RTSPResponse::get_length() const
{
    return buffer.size();
}

size_t RTSPResponse::get_content_length()
{
    size_t new_line_count = 0;

    for (char c : body)
    {
        new_line_count += c == '\n';
    }

    return body.size() + new_line_count;
}

void RTSPResponse::set_header(const std::string &key, const std::string &value)
{
    headers.insert_or_assign(key, value);
}

std::string_view RTSPResponse::get_status_string(StatusCode sc)
{
    static std::unordered_map<StatusCode, std::string_view> status_strings{
        {StatusCode::OK, "200 OK"},
        {StatusCode::NotFound, "404 Not Found"},
        {StatusCode::NotAcceptable, "406 Not Acceptable"},
        {StatusCode::NotAcceptable, "406 Not Acceptable"},
        {StatusCode::InvalidRange, "457 Invalid Range"},
        {StatusCode::AggregateOperationNotAllowed, "459 Aggregate Operation Not Allowed"},
        {StatusCode::OnlyAggregateOperationAllowed, "460 Only Aggregate Operation Allowed"},
        {StatusCode::InternalServerError, "500 Internal Server Error"},
    };

    auto s = status_strings.find(sc);

    if (s == status_strings.end())
    {
        throw Exception("Invalid status code.");
    }

    return s->second;
}

void RTSPResponse::set_status(StatusCode sc)
{
    status = get_status_string(sc);
}

void RTSPResponse::append_header(const std::string &key, const std::string &value)
{
    auto h = headers.find(key);

    if (h == headers.end())
    {
        set_header(key, value);
    }
    else
    {
        std::string v = std::string(h->second + "," + value);
        set_header(key, v);
    }
}
