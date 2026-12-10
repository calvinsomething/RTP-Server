#include "Media.h"

#include <sstream>

#define MEDIA(basename, ext)                                                                                           \
    Media                                                                                                              \
    {                                                                                                                  \
        #basename, MEDIA_DIRECTORY "/" #basename "." #ext                                                              \
    }

std::unordered_map<std::string_view, Media *> Media::by_basename;

Media all_media[] = {
    MEDIA(sample, mp4),
};

class SDP_Loader
{
  public:
    SDP_Loader()
    {
        for (auto &m : all_media)
        {
            Stream s;
            s.load(m.file_name.data(), Stream::MediaType::AVMEDIA_TYPE_VIDEO);

            m.sdp = s.get_sdp();

            Media::by_basename[m.basename] = &m;

            fix_sdp_and_map_streams_to_control_ids(m);
        }
    }

  private:
    const std::unordered_map<std::string_view, Stream::MediaType> media_types = {
        {"video", Stream::MediaType::AVMEDIA_TYPE_VIDEO},
        {"audio", Stream::MediaType::AVMEDIA_TYPE_AUDIO},
    };

    void fix_sdp_and_map_streams_to_control_ids(Media &m)
    {
        std::string sdp(m.sdp);

        m.sdp.clear();
        m.sdp.reserve(sdp.size() + 128);

        std::istringstream ss(sdp);

        std::string buffer(128, 0), media_type;

        bool aggregate_control_id_seen = 0;

        while (ss.getline(buffer.data(), buffer.size()) && buffer[0])
        {
            size_t n = strlen(buffer.data());

            if (!buffer.compare(0, 2, "m="))
            {
                if (!aggregate_control_id_seen)
                {
                    m.sdp.append("a=control:*\n");

                    aggregate_control_id_seen = 1;
                }

                media_type = buffer.substr(2, 5);
            }
            else if (!buffer.compare(0, 2, "t="))
            {
                m.sdp.append("c=IN IP4 127.0.0.1\n");
            }
            else if (!buffer.compare(0, 10, "a=control:"))
            {
                std::string control_id = buffer.substr(10, n - 10);

                if (control_id.empty() && control_id[0] == '*')
                {
                    aggregate_control_id_seen = 1;
                }
                else
                {
                    auto mt = media_types.find(media_type);
                    if (mt != media_types.end())
                    {
                        m.stream_type_by_control_id[control_id] = mt->second;
                    }
                }
            }

            m.sdp.append(buffer.data(), n);
            m.sdp.push_back('\n');

            buffer.replace(0, buffer.size(), buffer.size(), 0);
        }

        m.sdp.push_back('\n');

        m.sdp.shrink_to_fit();
    }
};

SDP_Loader _sdp_loader;
