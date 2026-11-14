#pragma once

#include <atomic>
#include <chrono>
#include <cstdint>
#include <memory>
#include <optional>
#include <queue>
#include <string>
#include <unordered_map>
#include <vector>

#include "Track.h"
#include "util/Locker.h"
#include "util/NPT.h"
#include "util/RNG.h"

// RFC: The time parameter may be used to aid in synchronization
// of streams obtained from different sources.

class Session
{
  private:
    struct PrivateKey
    {
    };

    class Group
    {
      public:
        Group() = default;
        Group(const Group &other);
        Group(Group &&other);

        void add_session(std::shared_ptr<Session> session);
        void watch_streams();

        std::vector<std::shared_ptr<Session>> sessions;

      private:
        Locker<std::queue<std::shared_ptr<Session>>> newly_added;
    };

  public:
    struct PlayResult
    {
        struct RTPInfo
        {
            std::string_view control_id;
            uint32_t timestamp;
            uint16_t sequence_number;
        };

        std::pair<NPT, NPT> play_range;
        std::vector<RTPInfo> rtp_info;
    };

    static void init();
    static std::shared_ptr<Session> get();
    static std::shared_ptr<Session> get(const std::string &id);
    static void watch_streams(unsigned worker_count);
    static void shutdown();

    Session(PrivateKey key, const std::string &id);
    Session(Session &&other) noexcept;
    Session(const Session &other) = delete;
    void teardown();

    float get_npt();

    std::optional<PlayResult> play();
    PlayResult play(std::pair<NPT, NPT> play_range);
    PlayResult play_impl(std::pair<NPT, NPT> play_range);

    void pause();
    void pause(float npt);

    std::string get_id();

    Track &emplace_track(sockaddr_in6 client_addr, const std::string &basename, const std::string &control_id,
                         std::string_view transport_value);

  private:
    static std::atomic<bool> is_live;
    static Locker<std::unordered_map<std::string, std::shared_ptr<Session>>> sessions;
    static std::string generate_id();
    static RNG<uint64_t> rng;

    static Locker<std::vector<Session::Group>> groups;
    Group *group;

    std::string id;
    // generation acts as a version number for the session, so that outdated queued packets may be discarded
    std::atomic<size_t> generation;

    std::vector<Track> tracks;

    // TODO Session: header's timeout= parameter (default 60s per RFC 2326 if the client doesn't negotiate otherwise)
    // should match Connection::expires
    std::chrono::time_point<std::chrono::steady_clock> expires_at;

    // play_range.second == 0 -> undefined end value
    std::pair<NPT, NPT> play_range = {};
    std::atomic<float> play_time = 0;

    std::atomic<bool> is_active = 1, is_playing = 0;

    // methods
    void tick();
};
