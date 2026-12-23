#include "Session.h"

#include <iostream>
#include <syncstream>
#include <thread>

#include "Exception.h"

// Static
//
std::atomic<bool> Session::is_live(true);

RNG<uint64_t> Session::rng;

Locker<std::vector<Session::Group>> Session::groups;
RWLocker<std::unordered_map<std::string, std::shared_ptr<Session>>> Session::sessions;

void Session::shutdown()
{
    is_live.store(false);
}

std::shared_ptr<Session> Session::get(const std::string &id)
{
    decltype(sessions)::type::iterator s;

    sessions.read([&](decltype(sessions)::type &sessions) {
        s = sessions.find(id);
        if (s == sessions.end() || !s->second->is_active)
        {
            throw Exception("Invalid session error."); // TODO create exception types that can be handled accordingly
        }
    });

    return s->second;
}

std::shared_ptr<Session> Session::get()
{
    Group *dest = 0;

    groups.use([&](decltype(groups)::type &groups) {
        for (auto &g : groups)
        {
            if (!dest)
            {
                dest = &g;
                continue;
            }

            dest->sessions.read([&](decltype(dest->sessions)::type &dest_sessions) {
                g.sessions.read([&](decltype(g.sessions)::type &group_sessions) {
                    if (group_sessions.size() < dest_sessions.size())
                    {
                        dest = &g;
                    }
                });
            });
        }
    });

    decltype(sessions)::type::iterator s;

    std::string id;
    std::shared_ptr<Session> session;

    sessions.write([&](decltype(sessions)::type &sessions) {
        do
        {
            id = generate_id();
            s = sessions.find(id);
        } while (s != sessions.end());

        auto result = sessions.insert({id, std::make_shared<Session>(Session(PrivateKey{}, id))});
        session = result.first->second;
    });

    dest->add_session(session);

    return session;
}

void Session::Group::watch_streams()
{
    std::queue<std::vector<std::shared_ptr<Session>>::iterator> to_remove;

    while (is_live.load())
    {
        // TODO update to a steady rate
        std::this_thread::sleep_for(std::chrono::milliseconds(200));

        try
        {
            sessions.read([&](decltype(sessions)::type &sessions) {
                for (auto s = sessions.begin(); s != sessions.end(); ++s)
                {
                    if ((*s)->is_active.load())
                    {
                        (*s)->tick();
                    }
                    else if (s->use_count() == 1) // use_count is not thread safe, however if we do not make shared_ptr
                                                  // copies after Session::is_active becomes false, this should be okay
                    {
                        to_remove.push(s);
                    }
                }
            });

            while (!to_remove.empty())
            {
                sessions.write([&](decltype(sessions)::type &sessions) {
                    sessions.erase(to_remove.front());
                    to_remove.pop();
                });
            }

            newly_added.use([&](decltype(newly_added)::type &v) {
                while (!v.empty())
                {
                    sessions.write([&](decltype(sessions)::type &sessions) { // dangerous sequential exclusive lock use
                        sessions.push_back(v.front());
                        v.pop();
                    });
                }
            });
        }
        catch (std::exception &e)
        {
            std::osyncstream(std::cout) << e.what() << std::endl;
        }
        catch (...)
        {
            std::osyncstream(std::cout) << "Unknown exception.\n";
        }
    }
}

Session::Group::Group(const Group &other)
{
    newly_added.use([&](decltype(newly_added)::type &v) {
        const_cast<Group &>(other).newly_added.use([&](decltype(other.newly_added)::type &other) { v = other; });
    });
}

Session::Group::Group(Group &&other) : newly_added(std::move(other.newly_added))
{
}

void Session::watch_streams(unsigned worker_count)
{
    static std::vector<std::jthread> thread_pool;
    thread_pool.reserve(worker_count);

    groups = decltype(groups)(worker_count, Group{});

    groups.use([&](decltype(groups)::type &v) {
        for (auto &g : v)
        {
            thread_pool.emplace_back([&]() { g.watch_streams(); });
        }
    });
}

std::string Session::generate_id()
{
    uint64_t bits = rng.get();

    unsigned char *start = reinterpret_cast<unsigned char *>(&bits);
    unsigned char *end = reinterpret_cast<unsigned char *>(&bits + 1);

    for (unsigned char *c = start; c != end; ++c)
    {
        *c = *c % 26 + 'A'; // restricted to A-Z
    }

    return std::string(reinterpret_cast<char *>(start), 8);
}

// Group
//
void Session::Group::add_session(std::shared_ptr<Session> session)
{
    newly_added.use([&](decltype(newly_added)::type &v) { v.push(session); });
}

// Non-Static
//
Session::Session(PrivateKey key, const std::string &id) : id(id), generation(0), is_active(1)
{
}

Session::Session(Session &&other) noexcept
    : id(std::move(other.id)), generation(other.generation.load()), is_active(other.is_active.load())
{
}

void Session::teardown()
{
    is_active.store(0);
}

std::string Session::get_id()
{
    return id;
}

Track &Session::emplace_track(sockaddr_in6 client_addr, const std::string &basename, const std::string &control_id,
                              std::string_view transport_value)
{
    return tracks.emplace_back(client_addr, basename, control_id, transport_value);
}

Session::PlayResult Session::play_impl(std::pair<NPT, NPT> play_range)
{
    PlayResult result;

    result.rtp_info.reserve(tracks.size());

    // TODO if a play_range is outside the presentations play range, return 457 Invalid Range

    if (play_range.first)
    {
        ++generation;
        play_time.store(play_range.first.get_time());
    }

    // after presentation is interrupted and play-range is updated
    for (auto &t : tracks)
    {
        if (play_range.first)
        {
            t.set_play_time(play_range.first.get_time());
        }

        if (play_range.second)
        {
            t.set_play_range_end(play_range.second.get_time());
        }

        PlayResult::RTPInfo info{};
        info.control_id = t.get_control_id();
        info.timestamp = t.get_timestamp();
        info.sequence_number = t.get_sequence_number() + 1;

        result.rtp_info.push_back(info);
    }

    is_playing.store(true);

    result.play_range = play_range;

    return result;
}

std::optional<Session::PlayResult> Session::play()
{
    std::optional<PlayResult> output;

    if (!is_playing.load())
    {
        output.emplace(play_impl({}));
    }

    return output;
}

Session::PlayResult Session::play(std::pair<NPT, NPT> play_range)
{
    is_playing.store(false);

    auto result = play_impl(play_range);

    this->play_range = play_range;

    return result;
}

// The PAUSE request may contain a Range header specifying when the stream or
// presentation is to be halted. We refer to this point as the "pause point".
//
// The PAUSE request causes the stream delivery to be interrupted
// (halted) temporarily. If the request URL names a stream, only
// playback and recording of that stream is halted. For example, for
// audio, this is equivalent to muting.
//
// A PAUSE request discards all queued PLAY requests. However, the pause
// point in the media stream MUST be maintained. A subsequent PLAY
// request without Range header resumes from the pause point.
//
// If the pause NPT comes before the current NPT, play stops immediately.
void Session::pause(float npt)
{
    is_playing.store(false);

    for (auto &t : tracks)
    {
        t.set_play_time(npt);
    }
}

void Session::pause()
{
    is_playing.store(false);
}

void Session::tick()
{
    if (is_playing.load())
    {
        if (!Track::read_frames(tracks, play_time, generation.load()))
        {
            is_playing.store(0);
            std::cout << "Playing done.\n";
        }

        for (auto &t : tracks)
        {
            t.send_frames(generation.load());
        }
    }
}
