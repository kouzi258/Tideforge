// Matched-budget engagements. Mirror each formation and rotate the first
// side to avoid tuning the roster to entity iteration order or spawn side.
#include "game.hpp"
#include <iostream>
#include <iomanip>
#include <stdexcept>
#include <numeric>
#include <cstdlib>
#include <string_view>
using namespace forge;
namespace {
using enum K;
struct Case {int phase; const char* name; std::vector<K> units;};
const Case trials[]={
    {1,"line",{Rifle,Rifle,Rifle,Rifle,Rifle,Rifle}},
    {1,"screen",{Rifle,Rifle,Rifle,Rifle,Rocket,Rocket,Medic}},
    {1,"skirmish",{Scout,Scout,Scout,Rocket,Rocket}},
    {1,"armor",{Tank,Tank,Tank}},
    {1,"vanguard",{Rifle,Rifle,Scout,Tank,Rocket,Rocket}},
    {1,"road",{Tank,Flak,Scout,Tank,Rocket,Medic}},
    {2,"mortar",{Rifle,Rifle,Rifle,Rocket,Rocket,Mortar,Medic,Sapper}},
    {2,"combined",{Tank,Tank,Rocket,Scout,Mechanic,Gun}},
    {2,"ambush",{Scout,Sapper,Sapper,Rocket,Rifle,Marksman,Marksman}},
    {2,"howitzer",{Tank,Tank,Tank,Mechanic,Gun,Gun}},
    {2,"picket",{Rifle,Rifle,Flak,Tank,Rocket,Marksman,Mortar}},
    {2,"flank",{Tank,Scout,Sapper,Rocket,Mechanic,Mortar}},
    {3,"heavies",{Siege,Siege,Siege}},
    {3,"assault",{Siege,Siege,Tank,Rocket,Mechanic,Hero}},
    {3,"support",{Siege,Tank,Warden,Warden,Mechanic,Barrage}},
    {3,"battery",{Tank,Tank,Siege,Hero,Bombard,Mechanic}},
    {3,"guard",{Siege,Rifle,Rocket,Warden,Hero,Marksman,Medic}},
    {3,"salvo",{Siege,Tank,Tank,Mechanic,Barrage,Bombard}}
};
const Case mixed[]={
    {1,"patrol",{Cutter,Frigate,Cutter,Frigate}},
    {1,"bay",{Cutter,Frigate,Gunship,Seeker}},
    {1,"channel",{Frigate,Frigate,Frigate,Seeker,Gunship}},
    {1,"escort",{Interceptor,Interceptor,Gunship,Tank,Scout,Flak}},
    {1,"rotors",{Gunship,Gunship,Flak,Tank,Tank}},
    {1,"landing",{Skyguard,Scout,Tank,Rocket,Seeker,Gunship}},
    {2,"broadside",{Cruiser,Cruiser,Cutter,Frigate,Tender}},
    {2,"torpedoes",{Sub,Sub,Frigate,Cutter,Seeker}},
    {2,"littoral",{Mariner,Frigate,Cruiser,Seeker,Cutter}},
    {2,"overwatch",{Interceptor,Scout,Marksman,Skyguard,Mortar,Gunship}},
    {2,"battery-air",{Tank,Gun,Mechanic,Seeker,Gunship,Flak}},
    {2,"air-cover",{Tank,Marksman,Interceptor,Seeker,Medic,Flak,Scout}},
    {3,"task-force",{Carrier,Frigate,Cruiser,Cutter,Tender}},
    {3,"blue-water",{Sub,Carrier,Cutter,Frigate,Mariner,Seeker}},
    {3,"flight-deck",{Carrier,Frigate,Interceptor,Mariner,Bomber,Cutter}},
    {3,"breakthrough",{Siege,Hero,Mechanic,Flak,Gunship,Interceptor}},
    {3,"bomb-run",{Barrage,Tank,Flak,Bomber,Interceptor,Siege}},
    {3,"final-push",{Tank,Siege,Bombard,Seeker,Gunship,Flak,Hero}}
};
struct Result {int west=0,east=0,draw=0;float margin=0;void add(float v){
    if(v>.025f)++west;else if(v<-.025f)++east;else ++draw;
    margin+=v;
}};
void orders(Game& g,const Group& squad,int side,P target){
    for(auto id:squad){
        auto* e=g.find(id);
        if(!e||e->side!=side)continue;
        if(e->order.type==Act::Idle)g.give(Group{id},{Act::Advance,target});
    }
}
// Automatic activations exercise the real F commands without granting one
// side an economic advantage. Paid forts and global assets have their own
// integration scenarios. Infantry may use its free Shift+F firing stance.
void contact(Game& g,const Group& squad,int side){
    for(Id id:squad){
        auto* u=g.find(id);
        if(!u||!u->ready()||u->silenced()||u->cooldown>0||u->committing()||
           u->order.type==Act::Salvo)continue;
        auto k=u->kind;
        const Entity* nearest=nullptr;
        float d=999;
        for(auto& t:g.entities)if(t.side!=side&&t.ready()&&!building(t.kind)&&g.hasIntel(side,t)&&
            (support(k)||u->canHit(t))){
            float r=dist(u->p,t.p);
            if(r<d){nearest=&t;d=r;}
        }
        if(!nearest)continue;
        auto& t=*nearest;
        if(support(k)){
            for(auto& v:g.entities)if(v.ready()&&v.side==side&&u->id!=v.id&&assists(k,v.kind)&&
                close(u->p,v.p,serviceRange(k))&&(v.ratio()<.87f||(!u->wing()&&k!=Medic&&(v.disarmed>0||v.slowed>0||v.marked>0))||(k==Medic&&u->wing()&&d<9))){
                g.use(id);break;
            }
        }else if(k==Interceptor&&u->wing()){
            if(u->ratio()<.5f&&u->rounds)for(auto& v:g.entities)if(v.side!=side&&v.alive&&
                 !building(v.kind)&&v.spec().cost>=900&&g.hasIntel(side,v)&&!flying(v.kind)&&
                 close(v.p,u->p,13)&&!g.risksAllies(side,v.p,k,Hit::Bomb)&&g.use(id,v.p,v.id))break;
        }else if(k==Sub){
            if(u->wing()||u->ratio()<.36f)g.use(id);
        }else if(k==Seeker){if(d<(u->wing()?16.f:14.f))g.use(id);}
        else if(k==Scout&&d<16)g.use(id);
        else if(k==Sapper&&d<=8&&vehicle(t.kind)){
            if(u->wing())g.use(id,t.p,t.id);
            else g.use(id);
        }else if(k==Tank){
            bool desired=u->wing()?vehicle(t.kind)&&!g.interceptionRisk(*u,t,Hit::ATGM):infantry(t.kind)&&d>3.8f&&!g.risksAllies(side,t.p,k,Hit::HE);
            if(desired!=u->alternate)g.use(id);
        }else if(k==Hero){
            if(!u->wing()&&d<=heroRadius)g.use(id);
            if(u->wing()&&d<=9.f){
                P dest=g.destination(k,t.p+unit(t.p-u->p)*2.6f,3);
                if(dest!=World::invalid)g.use(id,dest);
            }
        }else if(k==Mortar&&!u->wing()){
            if(d<15)g.use(id,u->p+unit(t.p-u->p)*5);
        }else if(rangedSkill(k)){
            auto hit=k==Mortar?Hit::HE:u->spec().hit;
            if(d>minSkillRange(k)&&d<=maxSkillRange(k)&&!g.risksAllies(side,t.p,k,hit,k!=Mortar,u))
                g.use(id,t.p);
        }else if(k==Warden){
            if(d<overloadRadius)g.use(id);
        }else if(t.gap(u->p)<=u->range()+((k==Marksman||k==Rocket)?2.f:.12f))g.use(id);
    }
}
// Every scenario uses identical production budgets. Mist, base weapons,
// enemy economy and the strategic AI are excluded from this control run.
float duel(const Case& c,int layout,bool flip,bool active,bool flanks,bool detail){
    auto f=flip?Faction::Gale:Faction::Seawall;
    Game g(-1,false,false,false,true,false,false,f,rival(f));
    g.entities.clear();g.begin();
    Group squads[2];int price[2]{};
    const bool sea=std::any_of(c.units.begin(),c.units.end(),ship);
    const bool air=std::any_of(c.units.begin(),c.units.end(),fixedWing);
    P centre=sea?P{254.f,-17.f}:P{140.f,26.f};
    float rot=flanks?(layout+.5f)*pi*.125f:(layout%4)*pi*.25f;
    P line=aim(rot),flank=aim(rot+pi/2);
    float distance=flanks?15.5f+(layout%4)*2.f:(layout/4)%2?24.f:13.f;
    for(int s=0;s<2;++s){
        g.spawn(s,Base,g.arena.bases[s]);
        if(air)g.spawn(s,Airfield,sea?P{152.f,s?31.f:-65.f}:P{76.f,s?72.f:-20.f});
        int sign=s?-1:1;
        int cols=c.units.size()<=3?3:4;
        for(int i=0;i<int(c.units.size());++i){
            int j=(layout%2)?i:(i+int(c.units.size())/2)%int(c.units.size());
            // This independent layout set changes the order of march on
            // each side, row width, approach angle and separation. For
            // each reversal the same terrain and same columns stay put.
            if(flanks)j=(int(c.units.size())-1+(s?-i:i)+layout*(s?3:1))%int(c.units.size());
            K k=c.units[j];
            if(tier(k)>c.phase)throw std::runtime_error("tech-gated unit in early cohort");
            if(flanks&&c.units.size()>3)cols=3+(layout+s)%3;
            float gap=flanks?3.3f+float(layout%3)*.46f:3.8f;
            if(sea)gap=6.8f;
            P spawn=centre+(line*(-distance-(i/cols)*gap)+flank*((i%cols-(cols-1)/2.f)*gap))*float(sign);
            if(!flying(k)&&!g.map(k).pass(spawn))throw std::runtime_error(std::string("obstructed match: ")+c.name+" "+std::to_string(spawn.x)+","+std::to_string(spawn.z));
            auto id=g.spawn(s,k,spawn);auto& u=*g.find(id);
            u.turret=u.yaw=angle(line*float(sign));squads[s].push_back(id);price[s]+=u.spec().cost;
        }
    }
    if(price[0]!=price[1])throw std::runtime_error("unequal starting budgets");
    g.refresh();g.visibility();
    for(int i=0;i<1000;i++){
        if(i%20==0)for(int s=0;s<2;s++){
            P target=centre+line*((s?-1.f:1.f)*(distance+1));
            orders(g,squads[s],s,target);
        }
        if(active&&i%10==0)for(int s:{0,1})contact(g,squads[s],s);
        g.tick();g.sounds.clear();
        bool alive[2]={};
        for(int s:{0,1})for(auto id:squads[s])if(auto* u=g.find(id);u&&u->spec().hit!=Hit::None)alive[s]=true;
        if((!alive[0]||!alive[1])&&g.shots.empty())break;
    }
    float value[2]{};
    for(int s:{0,1})for(auto id:squads[s])if(auto* u=g.find(id))
        value[s]+=u->ratio()*u->spec().cost;
    float margin=(flip?-1.f:1.f)*(value[0]-value[1])/float(price[0]);
    if(detail){
        std::cout<<c.phase<<','<<c.name<<','<<(layout+1)<<','<<int(flip)<<','<<price[0]<<','<<g.frame
            <<','<<std::fixed<<std::setprecision(4)<<value[flip]<<','<<value[!flip]<<','<<margin*100.f<<','
            <<(margin>.025f?"seawall":margin<-.025f?"gale":"draw")<<',';
        for(size_t i=0;i<c.units.size();++i)std::cout<<(i?"|":"")<<int(c.units[i]);
        std::cout<<'\n';
    }
    return margin;
}
}
int main(int argc,char** argv)try{
    int count=argc>1?std::clamp(std::atoi(argv[1]),1,8):8;
    bool active=false,flanks=false,verify=false,combined=false,detail=false;
    for(int n=2;n<argc;++n){
        std::string_view arg=argv[n];
        if(arg=="--skills")active=true;
        else if(arg=="--flanks")flanks=true;
        else if(arg=="--combined")combined=true;
        else if(arg=="--detail")detail=true;
        else if(arg=="--verify")verify=true;
        else throw std::runtime_error("expected 1..8 [--skills] [--flanks] [--combined] [--detail] [--verify]");
    }
    Result totals[4];
    if(detail)std::cout<<"phase,group,layout,seawall_side,budget,ticks,seawall_remaining,gale_remaining,delta_pct,advantage,units\n";
    else std::cout<<"phase,group,seawall,gale,draw,mean_survivor_value_delta_pct\n";
    auto write=[](int phase,const char* name,const Result& r){
        std::cout<<phase<<","<<name<<","<<r.west<<","<<r.east<<","<<r.draw<<","<<std::fixed<<std::setprecision(2)
            <<100*r.margin/(r.west+r.east+r.draw)<<std::endl;
    };
    std::span<const Case> scenarios=combined?std::span<const Case>(mixed):std::span<const Case>(trials);
    for(auto& t:scenarios){
        Result r;
        for(int v=0;v<count;++v)for(bool flip:{false,true}){
            float margin=duel(t,v,flip,active,flanks,detail);r.add(margin);totals[t.phase].add(margin);
        }
        if(!detail)write(t.phase,t.name,r);
    }
    if(!detail)for(int phase:{1,2,3})write(phase,"total",totals[phase]);
    if(verify){
        if(count<8)throw std::runtime_error("verification needs all eight layouts");
        if(totals[1].margin>=0||totals[1].east<=totals[1].west||
           totals[3].margin<=0||totals[3].west<=totals[3].east)
            throw std::runtime_error("early / late combat advantage reversed");
        for(int p:{1,2,3})if(totals[p].west<12||totals[p].east<12)
            throw std::runtime_error("a faction lacks viable counters in this cohort");
    }
}catch(const std::exception& e){std::cerr<<e.what()<<std::endl;return 1;}
