#pragma once
#include "game.hpp"
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>

namespace forge::arena {
inline constexpr std::string_view version="0.11.8";
inline constexpr std::string_view referenceVersion="0.11.4";
inline constexpr int ticksPerSecond=20;
static_assert(ticksPerSecond*timeStep==1.f);
int run(int argc,wchar_t** argv);
std::filesystem::path replayRoot();
class Playback {
    friend struct ReplayReader;
    struct Impl;
    std::unique_ptr<Impl> impl;
public:
    explicit Playback(const std::filesystem::path& path);
    ~Playback();
    Game& game();
    std::wstring label(int side)const;
    bool tick();
    void enableSeeking();
    bool prepareSeek(int target);
    bool finished()const;
    bool waiting()const;
    bool interrupted()const;
    int commands(int side)const;
    int duration()const;
    std::string report()const;
};
}
