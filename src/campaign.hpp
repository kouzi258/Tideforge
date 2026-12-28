#pragma once
#include "north.hpp"
#include <memory>

namespace forge {
enum class Chapter { North, Hold, Strike };
struct Campaign {
    explicit Campaign(Chapter mission,int level=1):chapter(mission),level(level){}
    struct Sortie {
        Id plane;
        P zone;
        int released=0;
    };
    struct Chute {
        Id soldier;
        P exit,land;
        int start;
    };
    struct Wreck {
        P point;
        int side,start;
        float altitude;
    };
    static constexpr int descent=38, interval=3, preparation=12*20, holdTime=90*20;
    static constexpr int waves=3, sorties=3;
    static constexpr int dispatchAt[waves]={preparation,34*20,56*20};
    static constexpr P dropSites[waves]={{-7,3},{-16,-13},{-11,19}};
    static constexpr P secondFlight{-15,-3};
    static constexpr float height=7.4f;
    static constexpr int turnaround=14*20;
    Chapter chapter;
    int level=1;
    std::optional<NorthMission> north;
    bool mainStory()const{return chapter==Chapter::North;}
    bool cinematic()const{return north&&north->intro();}
    void skipIntro(Game&);
    bool defend()const{return chapter==Chapter::Hold;}
    const wchar_t* name()const{return mainStory()?L"逆潮夺港":defend()?L"港区阻击":L"空桥反击";}
    int wave=0,available=0,readyAt=0,intercepted=0,savedDrops=0,landed[2]{},lost[2]{};
    Id home=0,target=0,antiAir=0;
    Group guard,defenders,reinforcements;
    std::vector<Sortie> flights;
    std::vector<Chute> chutes;
    std::vector<Wreck> wrecks;
    bool occupied=false,folded=false,savePoint=false,brokenLine=false;
    int checkpointFrame=0;
    P lastDrop=World::invalid;
    std::unique_ptr<Game> make();
    void step(Game& game);
    std::wstring dropIssue(const Game& game,P point=World::invalid)const;
    bool request(Game& game,P point);
    P objective(const Game&)const;
    int burned(const Game&)const;
    static std::vector<const Entity*> blastChain(const Game&,const Entity& drum);
    int remaining(const Game&)const;
    Id launch(Game&,int side,P point);
    void updateFlights(Game&);
private:
    void attack(Game&);
    void dispatch(Game&);
    void touchdown(Game&,const Chute&);
};
}
