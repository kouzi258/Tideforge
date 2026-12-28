#pragma once
#include "game.hpp"
#include <memory>

namespace forge {
struct Campaign;
enum class NorthStage { Raid, Channel, Beach, TakePort, Power, Pincer, Victory, Defeat };
struct NorthMission {
    using Stage=NorthStage;
    // The camera and cues follow the actual simulation clock, even on skip.
    static constexpr int cut=13*20, induction=16*20+5, fuelCut=22*20, lineCut=25*20,
                         fleetCut=29*20, handover=33*20;
    static constexpr P port{4,-137},power{-5,-61},fuel{-5,-67},front{-5,33},
                       quay{28,-112},cover{12,-101},assembly{-10,-130},strike{6,-103},beach{-5,-74},fleet{43,154},gate{44,-91};
    static constexpr std::array<P,6> channel{P{75,111},P{70,70},P{78,33},P{66,-9},P{72,-44},gate};
    static constexpr int initialCash=10000;
    struct Outpost {
        P lookout{};
        Group troops;
        int engagedAt=0;
    };
    std::array<Outpost,3> outposts{};
    struct Commander {
        int level=2;
        Brain brain;
        Expert expert;
        int calls=0,decisions=0,orders=0,production=0,skills=0;
    };
    Commander occupation,centre,south;
    Stage stage=Stage::Raid;
    Id portHQ=0,southHQ=0,centralHQ=0,oil=0,firstBarracks=0;
    Group portMines,flotilla,transports,engineers,plants,shoreGuard,channelGuard,airPatrol;
    int bearing=0,changedAt=0,portTakenAt=0,landingAt=0;
    bool blackOut=false,fell=false,escaped=false,landed=false;
    std::wstring result;
    explicit NorthMission(int level){occupation.level=bound(level,0,3);}
    std::unique_ptr<Game> make(Campaign& script);
    void step(Campaign&,Game&);
    void touchdown(Game&,Entity&);
    P objective(const Game&)const;
    Group team(const Game&,int slot)const;
    bool intro()const{return stage==Stage::Raid;}
    int alivePlants(const Game&)const;
private:
    void raid(Campaign&,Game&);
    void deploy(Game&);
    void occupationFalls(Game&);
    void frontOrders(Game&);
    void coastalOrders(Game&);
    void supply(Game&,int side);
    void think(Game&,Commander&,int side,Detachment);
    void change(Campaign&,Game&,Stage);
};
}
