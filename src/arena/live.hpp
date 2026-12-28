#pragma once
#include "arena.hpp"

namespace forge::arena {
// Only the shipped policies can be launched by the skirmish screen.
// Replay parsing never instantiates a LiveMatch or launches a program.
enum class Rival { Native, Full, Breaker, Rush, Harbor, Phoenix, Helm };
inline constexpr bool script(Rival p){return p>=Rival::Breaker;}
const wchar_t* rivalTitle(Rival,int difficulty);
std::filesystem::path playerRoot();
std::filesystem::path latestPlayer(const std::filesystem::path& folder);
struct LiveMatch {
    struct Impl;
    std::unique_ptr<Impl> impl;
    LiveMatch(Game&,Rival,bool fullProtocols,bool record,const std::filesystem::path& folder,
              const std::filesystem::path& assets,const std::filesystem::path& python,
              const std::filesystem::path& fromSave={},std::string_view botState={});
    ~LiveMatch();
    void step();
    void finish() noexcept;
    std::string botState();
    bool checkpoint(const std::filesystem::path&) noexcept;
    bool recording()const;
    bool failed()const;
    bool botFailed()const;
    bool hasBot()const;
    Rival rival()const;
    std::filesystem::path path()const;
    int botDecisions()const;
};
struct HumanOrders {
    Game& game;
    LiveMatch* match=nullptr;
    int give(std::span<const Id>,Order,bool queue=false);
    int board(std::span<const Id>,Id);
    bool use(Id,P=World::invalid,Id=0);
    bool train(int,K,Id=0);
    bool cancel(Id,int);
    Id place(Id,P,K);
    Group placeWall(Id,P,P);
    bool rally(Id,P,int=-1,bool=false);
    void clearRally(Entity&);
    int undoWaypoint(std::span<const Id>);
    bool repair(Id);
    bool sell(Id);
    bool learnProtocol(int,ProtocolId);
    bool castProtocol(int,ProtocolId,P);
    void reinforce(bool);
    void squad(int,std::span<const Id>,bool);
    void link(Id,int);
};
}
