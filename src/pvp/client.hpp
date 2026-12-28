#pragma once
#include "connection.hpp"
#include "orders.hpp"
#include "state.hpp"
#include "arena/live.hpp"

namespace forge {
struct App;
namespace pvp {
enum class Phase { Setup,Hosting,Connecting,Lobby,Battle,Done };
enum class Field { None,Name,Endpoint,Code,Chat };
struct Line { int seat=0;std::wstring name,text;float at=0; };
struct Pending { Action action;Group predicted; };
struct Online {
    Phase phase=Phase::Setup;
    Field field=Field::None;
    std::wstring name=L"指挥官",endpoint,code,draft,composition,notice;
    bool error=false,chatOpen=false,mute=false,editing=false;
    int countdown=0,waiting=0,ping=-1,unread=0,scroll=0;
    Finish reason=Finish::Decided;
    Faction choice=Faction::Seawall;
    Settings options;
    RoomInfo room;
    std::deque<Line> lines;
    std::unique_ptr<LanHost> host;
    std::vector<std::wstring> ips;
    int ip=0;
    Address server;
    std::unique_ptr<Socket> socket;
    std::uint64_t since=0,retry=0,lastReceive=0,lastPing=0,nextChat=0;
    bool recovering=false,first=false,resume=false;
    int sequence=0,ack=0;
    Replica replica;
    std::deque<Pending> pending;
    bool inGame()const{return phase==Phase::Battle||phase==Phase::Done;}
    bool blocked()const{return recovering||waiting>0||first;}
    bool temporary(Id)const;
    std::wstring& input();
    std::wstring invitation()const;
    void status(std::wstring line,bool problem=false);
    void reset();
    void join(bool create);
};

// Keep single-player command recording on its existing dispatcher. Online
// orders are typed actions sent exclusively to the room authority.
struct PlayerOrders:arena::HumanOrders {
    App& app;
    explicit PlayerOrders(App&);
    Applied issue(Action&&);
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
    void squad(int,std::span<const Id>,bool);
    void link(Id,int);
};
}
}
