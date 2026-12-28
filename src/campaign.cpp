#include "campaign.hpp"

namespace forge {
namespace {
constexpr float launchX=78;
constexpr int loadSize=6;
constexpr K manifest[2][loadSize]={
    {K::Warden,K::Rocket,K::Rifle,K::Rocket,K::Rifle,K::Rocket},
    {K::Rifle,K::Rocket,K::Rifle,K::Sapper,K::Rifle,K::Rocket}
};
P landing(const Game& g,P p,std::span<const Campaign::Chute> occupied={}){
    auto spot=g.grid.nearest(p,8,[&](P q){
        for(auto& chute:occupied)if(close(q,chute.land,1.1f))return true;
        for(auto& unit:g.entities)if(unit.alive&&!flying(unit.kind)&&!building(unit.kind)&&close(q,unit.p,1.25f))return true;
        return false;
    });
    return spot!=World::invalid?spot:g.grid.nearest(p,16);
}
}
std::unique_ptr<Game> Campaign::make(){
    *this=Campaign(chapter,level);
    if(mainStory())return north.emplace(level).make(*this);
    auto result=std::make_unique<Game>(-1,false,false,false,false,false,false,Faction::Seawall,Faction::Gale);
    auto& g=*result;
    g.entities.clear();g.houses.clear();
    g.fundOpening(defend()?6500:9500);
    auto add=[&](Special feature,P p){
        int id=-int(g.relays.size()+g.houses.size()+1);
        auto& site=g.houses.emplace_back(K::House,id,p);
        site.feature=feature;site.hp=float(site.maxHealth());
    };
    home=g.spawn(0,K::Base,start[0]);target=g.spawn(1,K::Base,start[1]);
    g.spawn(0,K::Refinery,ore[0].pad);g.spawn(0,K::Plant,{-40,19});
    g.spawn(0,K::Barracks,{-47,4});g.spawn(0,K::Factory,{-46,12});
    auto truck=g.spawn(0,K::Hauler,{-40,-2});
    if(defend()){
        add(Special::Customs,{-28,2});add(Special::Warehouse,{-13,-4});add(Special::Terminal,{-27,18});
        for(P p:std::initializer_list<P>{{-9,3},{-5,3},{-17,-13},{-13,-13},{-12,18},{-8,19}})add(Special::Drum,p);
        for(float z:{6.f,8.f,10.f})guard.push_back(g.spawn(0,K::Skyguard,{-31,z}));
        g.spawn(0,K::Flak,{-28,12});g.spawn(0,K::Flak,{-31,15});
        g.spawn(0,K::Tank,{-25,9});
        for(int i=0;i<6;i++)g.spawn(0,i<4?K::Rifle:K::Rocket,{-28.f+1.65f*(i%3),6.4f+1.45f*(i/3)});
        g.spawn(1,K::Turret,{30,-6});g.spawn(1,K::Turret,{30,-16});g.spawn(1,K::Plant,{44,-11});
        g.spawn(1,K::Tank,{30,-11});g.spawn(1,K::Rocket,{29,-10});g.spawn(1,K::Rocket,{29,-12});
    }else{
        available=sorties;
        add(Special::Customs,{-19,-3});add(Special::Terminal,{5,-10});add(Special::Warehouse,{12,5});
        for(P p:std::initializer_list<P>{{14,-3},{16,-6},{21,-2},{23,-17},{27,-21},{30,-17},{29,-3},{34,0}})
            add(Special::Drum,p);
        antiAir=g.spawn(1,K::Sam,{18,-3});g.spawn(1,K::Sam,{26,-18});
        g.spawn(1,K::Plant,{44,-15});g.spawn(1,K::Turret,{32,-4});
        g.spawn(1,K::Tank,{28,-11});g.spawn(1,K::Scout,{23,1});
        for(int i=0;i<5;i++)g.spawn(1,i<3?K::Rifle:K::Rocket,{30.f-(i%2)*2.f,-14.f+(i/2)*2.3f});
        for(int i=0;i<3;i++)guard.push_back(g.spawn(0,K::Tank,{-12.f,14.f+i*3}));
        for(int i=0;i<6;i++)guard.push_back(g.spawn(0,i<3?K::Rifle:K::Rocket,{-17.f+(i%2)*2.f,15.f+(i/2)*2}));
    }
    g.refresh();g.visibility();g.begin();
    g.give(Group{truck},{Act::Mine,ore[0].p,0,0});
    return result;
}

int Campaign::burned(const Game& g)const{
    return int(std::count_if(g.houses.begin(),g.houses.end(),[](auto& h){return h.drum()&&!h.alive;}));
}
std::vector<const Entity*> Campaign::blastChain(const Game& g,const Entity& drum){
    if(!drum.alive||!drum.drum())return {};
    std::vector<const Entity*> linked{&drum};
    std::vector<int> damage(g.houses.size());
    for(std::size_t i=0;i<linked.size();i++){
        for(std::size_t j=0;j<g.houses.size();j++){
            auto& h=g.houses[j];
            if(!h.alive||!h.drum()||&h==&drum||damage[j]>=h.hp)continue;
            float strength=fuelFalloff(h.gap(linked[i]->p));
            if(strength>0)damage[j]+=h.incoming(Hit::HE,fuelDamage,strength);
            if(damage[j]>=h.hp)linked.push_back(&h);
        }
    }
    return linked;
}
int Campaign::remaining(const Game& g)const{
    int count=0;
    for(auto id:defenders)if(g.find(id))++count;
    if(defend()){
        count+=int(chutes.size());
        for(auto& flight:flights)if(auto* plane=g.find(flight.plane))count+=plane->occupied;
    }
    return count;
}
P Campaign::objective(const Game& g)const{
    if(north)return north->objective(g);
    if(!defend()){
        for(auto& f:flights)if(auto* plane=g.find(f.plane);plane&&plane->occupied)return f.zone;
        if(!chutes.empty())return lastDrop;
        if(auto* tower=g.find(antiAir);tower&&tower->side==1)return tower->p;
        return start[1];
    }
    for(auto& f:flights)if(auto* plane=g.find(f.plane);plane&&plane->occupied)return f.zone;
    if(!chutes.empty())return chutes.front().land;
    for(auto id:defenders)if(auto* soldier=g.find(id))return soldier->p;
    return wave<waves?dropSites[wave]:start[0];
}

std::wstring Campaign::dropIssue(const Game& g,P p)const{
    if(defend()||g.winner!=-1)return L"当前无法呼叫空投";
    if(north&&!north->portTakenAt)return L"先夺回北港以接通增援航线";
    if(!available)return north?L"北港的两次空投已用完":L"3 架次空投已用完";
    if(g.frame<readyAt)return L"下一架运输机还需 "+std::to_wstring((readyAt-g.frame+19)/20)+L" 秒";
    if(g.sides[0].pop+g.sides[0].reserved+loadSize+1>maxUnits)return L"空投需要 7 个空余人口";
    if(p!=World::invalid){
        if(north){
            if(!g.arena.inside(p)||!g.grid.onLand(p)||std::abs(p.x)>39||p.z< -78||p.z>3)
                return L"请指定中岛北部的陆地，远离敌方防空塔";
        }else if(!g.arena.inside(p)||!g.grid.onLand(p)||std::abs(p.x)>52||std::abs(p.z)>33)return L"请在港区陆地上指定空投点";
        if(g.grid.nearest(p,3)==World::invalid)return L"附近没有可供降落的空地";
    }
    return {};
}
bool Campaign::request(Game& g,P p){
    if(p==World::invalid||!dropIssue(g,p).empty())return false;
    --available;readyAt=g.frame+turnaround;lastDrop=p;
    reinforcements.clear();
    launch(g,0,p);
    g.notify(L"海燕已起飞 · 自西向东飞越空投点",1);
    return true;
}
Id Campaign::launch(Game& g,int side,P zone){
    P from{side?launchX:-launchX,zone.z};
    auto id=g.spawn(side,K::Lift,from);
    auto& plane=*g.find(id);
    plane.feature=Special::Courier;plane.hp=float(plane.maxHealth());
    plane.altitude=height;plane.moving=plane.reinforcement=true;
    for(K kind:manifest[side]){
        auto passenger=g.spawn(side,kind,from);
        auto& soldier=*g.find(passenger);
        soldier.carrier=id;soldier.alive=false;soldier.reinforcement=true;
        plane.passengers.push_back(passenger);
    }
    plane.occupied=loadSize;
    flights.push_back({id,zone});
    g.cue(side?Cue::Siren:Cue::Fly,zone,.8f);
    g.refresh();
    return id;
}
void Campaign::touchdown(Game& g,const Chute& chute){
    auto& u=g.entities[chute.soldier-1];
    u.feature=Special::None;
    auto p=landing(g,chute.land);
    if(p==World::invalid)p=g.grid.nearest(g.arena.bases[u.side],30);
    u.p=u.previous=p;u.alive=true;
    ++landed[u.side];
    if(north&&u.side){north->touchdown(g,u);return;}
    if(north)u.groups=squadBit(8);
    if(u.side){
        defenders.push_back(u.id);
        if(auto* h=g.find(home))g.give(Group{u.id},{Act::Advance,h->p});
    }else{
        reinforcements.push_back(u.id);
        g.lastLanding=reinforcements;
        if(reinforcements.size()==1)g.cue(Cue::Ready,p);
    }
}
void Campaign::updateFlights(Game& g){
    bool changed=false;
    std::erase_if(wrecks,[&](auto& w){
        if(g.frame-w.start<22)return false;
        P spot=w.point+P{w.side?-7.f:7.f,0};
        if(g.arena.inside(spot)){
            bool water=g.offshore(spot);
            g.effects.push_back({water?Fx::Splash:Fx::Boom,spot,spot,g.clock,1.12f,w.side,2.64f,water?-.1f:.4f});
            if(!water)g.effects.push_back({Fx::Scorch,spot,spot,g.clock,14,w.side,2.12f,0});
            g.cue(Cue::Blast,spot,.63f);
        }
        return true;
    });
    std::erase_if(flights,[&](Sortie& sortie){
        auto& plane=g.entities[sortie.plane-1];
        auto side=plane.side;
        if(!plane.alive){
            int casualties=loadSize-sortie.released;
            lost[side]+=casualties;
            if(side){
                ++intercepted;savedDrops+=casualties;
                g.notify(casualties?L"击落海燕 · 阻止 "+std::to_wstring(casualties)+L" 人空降":L"击落敌方运输机 · 乘员已全部跳伞",1);
            }else g.notify(casualties?L"海燕被击落 · "+std::to_wstring(casualties)+L" 名乘员未能跳伞":L"海燕被击落 · 乘员已全部跳伞",2,4);
            wrecks.push_back({plane.p,side,g.frame,plane.altitude});
            changed=true;return true;
        }
        float dir=side?-1.f:1.f;
        float advance=plane.spec().speed*timeStep;
        plane.p.x+=dir*advance;
        float offset=(plane.p.x-sortie.zone.x)*dir;
        if(plane.occupied&&offset>=(sortie.released-(loadSize-1)*.5f)*advance*interval){
            auto passenger=plane.passengers.front();
            auto& u=g.entities[passenger-1];
            P preferred=sortie.zone+P{(sortie.released/2-1)*2.4f*dir,sortie.released%2?1.6f:-1.6f};
            auto land=landing(g,preferred,chutes);
            if(land==World::invalid)land=landing(g,sortie.zone,chutes);
            if(land!=World::invalid){
                plane.passengers.erase(plane.passengers.begin());--plane.occupied;
                u.carrier=0;u.feature=Special::Descending;
                chutes.push_back({passenger,plane.p-P{2.8f*dir,0},land,g.frame});
                ++sortie.released;changed=true;
            }
        }
        if(dir*plane.p.x>launchX+1&&!plane.occupied){
            plane.alive=false;changed=true;return true;
        }
        return false;
    });
    bool descending=!chutes.empty();
    std::erase_if(chutes,[&](const Chute& chute){
        if(g.frame-chute.start<descent)return false;
        touchdown(g,chute);changed=true;return true;
    });
    if(!mainStory()&&!defend()&&descending&&chutes.empty())
        g.notify(std::to_wstring(reinforcements.size())+L" 人着陆 · 按 V 选中空降队",1,4);
    if(changed){g.refresh();g.visibility();}
}

void Campaign::dispatch(Game& g){
    launch(g,1,dropSites[wave]);
    if(wave==waves-1)launch(g,1,secondFlight);
    if(wave>0){
        Group escort;
        for(int i=0;i<=wave;i++){
            auto p=g.grid.nearest({11.f+i*3,wave==1?-14.f:17.f});
            escort.push_back(g.spawn(1,i?K::Tank:K::Scout,p));
            defenders.push_back(escort.back());
        }
        g.give(escort,{Act::Advance,g.find(home)->p});
    }
    ++wave;
    g.notify(wave==waves?L"末波突袭 · 两条航线同时来袭":L"发现敌机 · 注意标记的空投区",2,4);
}
void Campaign::attack(Game& g){
    if(g.frame%20!=0)return;
    auto* h=g.find(home);
    for(auto id:defenders)if(auto* u=g.find(id);u&&u->order.type==Act::Idle)
        g.give(Group{id},{Act::Attack,h->p,home});
}
void Campaign::step(Game& g){
    if(g.winner!=-1)return;
    updateFlights(g);
    if(north){north->step(*this,g);return;}
    for(auto& h:g.houses)if(portBuilding(h.feature)&&h.alive&&h.side==0)occupied=true;
    auto* base=g.find(home);
    auto* enemy=g.find(target);
    if(!base||base->side!=0)g.winner=1;
    else if(!enemy||enemy->side!=1)g.winner=0;
    else if(defend()){
        if(wave<waves&&g.frame>=dispatchAt[wave])dispatch(g);
        if(wave>0&&wave<waves&&g.frame==dispatchAt[wave]-6*20)savePoint=true;
        attack(g);
        if(g.frame>=holdTime||(wave==waves&&!remaining(g)))g.winner=0;
    }else if(!brokenLine&&(!g.find(antiAir)||g.find(antiAir)->side!=1)){
        brokenLine=true;savePoint=true;
        g.notify(L"前沿防空塔已清除 · 可沿南线向敌后空投",1,5);
    }
    if(g.winner!=-1)g.tension.tick(timeStep,false,g.winner);
}
}
