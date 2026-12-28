#pragma once
#include "pvp/orders.hpp"
#include "pvp/state.hpp"
#include <map>
#include <random>
#include <unordered_map>

namespace forge::pvp {
using Peer=std::uint64_t;
using Send=std::function<void(Peer,Bytes)>;
struct Host {
    Host(int capacity,bool localOnly,Send send);
    void connected(Peer id,bool loopback);
    void disconnected(Peer id);
    bool receive(Peer id,std::span<const Byte> packet);
    void step();
    std::size_t rooms()const{return matches.size();}
private:
    struct Guest {
        bool local=false;
        std::string code;
        int seat=0;
        int lastChat=-100,credit=100,nextJoin=0;
    };
    struct Seat {
        Peer peer=0;
        Player player;
        std::string token;
        Projection view;
        std::deque<Action> pending;
        int ack=0,remaining=0;
        int result=-1;
        Finish reason=Finish::Decided;
    };
    struct Match {
        std::string code;
        Settings rules;
        Seat seats[2];
        std::unique_ptr<Game> game;
        int countdown=0;
        bool live()const{return game&&game->winner==-1;}
    };
    int maxRooms;
    bool lan;
    Send transmit;
    std::random_device random;
    int now=0;
    std::map<std::string,Match> matches;
    std::unordered_map<Peer,Guest> guests;
    std::string generate(int n);
    void report(Match&);
    void wait(Match&);
    void detach(Guest&,bool);
    void open(Guest&,Peer,Msg,Reader&);
    void process(Peer,Guest&,Msg,Reader&);
    void finish(Match&,int,Finish);
    void start(Match&);
    void firstFrame(Match&,int,bool);
    void play(Match&);
};
}
