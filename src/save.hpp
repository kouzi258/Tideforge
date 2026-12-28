#pragma once
#include "game.hpp"
#include <filesystem>
#include <memory>

namespace forge {
struct BookMark {
    P centre{};
    float zoom=20,elevation=.966f;
    int speed=1,production=0;
    bool largeRadar=false,infantryTab=false,radioVisible=true;
    Group selected;
    bool fullProtocols=false;
    int rival=0;
    bool record=true;
    std::string botState;
};
enum class SlotState { Empty,Ready,Invalid };
struct SaveSummary {
    SlotState state=SlotState::Empty;
    bool large=false,blitz=false;
    int difficulty=1,frame=0,rival=0;
    Faction player=Faction::Seawall,enemy=Faction::Gale;
    std::int64_t savedAt=0;
};
struct Restored {std::unique_ptr<Game> game;BookMark book;};
using SaveBytes=std::vector<std::uint8_t>;
SaveBytes packSave(const Game& g,const BookMark& book,bool canonical=false);
// Deterministic fingerprint of the canonical simulation fields, excluding UI.
std::uint64_t replaySignature(const Game& g);
Restored unpackSave(std::span<const std::uint8_t> data) noexcept;
SaveSummary readSummary(const std::filesystem::path& path) noexcept;
Restored readSave(const std::filesystem::path& path) noexcept;
bool writeSave(const std::filesystem::path& path,const Game& g,const BookMark& book,bool overwrite) noexcept;
}
