// Offline experiment only. Compile as its own target so it can use the same
// internal desktop dispatcher. No replay can specify a script or an executable.
#include "arena/arena.cpp"
using namespace forge;
using namespace forge::arena;
namespace {
J summary(Game& g,int side) {
    auto& eco=g.sides[side];int houses=0, foot=0, mines=0;
    for(const auto& h:g.houses)if(h.alive&&h.side==side){houses++;foot+=int(h.passengers.size());}
    for(const auto& u:g.entities)if(u.side==side&&u.ready()&&u.kind==K::Hauler&&u.order.type==Act::Mine)++mines;
    return {{"cash",eco.cash},{"earned",eco.earned},{"holdings",g.holdingCount(side)},{"houses",houses},
        {"occupants",foot},{"miners",mines},{"losses",eco.losses},{"kills",eco.kills},
        {"scouts",g.count(side,K::Scout)},{"refineries",g.count(side,K::Refinery)},{"crew",eco.pop}};
}
struct Bindings {
    std::map<Id,Id> mapped;
    std::set<Id> used;
    int partial=0;
    Id translate(Id id,Game& ref,Game& g){
        if(id<=0)return id;
        auto* src=ref.find(id);if(!src)return 0;
        auto usable=[&](const Entity& v){return v.alive&&v.side==src->side&&v.kind==src->kind&&
            (!v.side||(g.hasIntel(0,v)&&close(src->p,v.p,6.f)));};
        if(auto i=mapped.find(id);i!=mapped.end()){
            auto* target=g.find(i->second);return target&&usable(*target)?target->id:0;
        }
        Entity* best=nullptr;
        for(auto& u:g.entities)if(!used.contains(u.id)&&usable(u)){
            if(u.id==id&&close(src->p,u.p,.005f)){best=&u;break;}
            if(!best||dist(u.p,src->p)<dist(best->p,src->p))best=&u;
        }
        if(!best||!close(best->p,src->p,building(src->kind)?2.f:14.f))return 0;
        mapped[id]=best->id;used.insert(best->id);
        return best->id;
    }
    bool apply(J& action,Game& ref,Game& g){
        for(auto key:{"target","actor","refinery","memory"})if(action.contains(key)&&action.at(key).get<int>()>0){
            auto id=translate(action.at(key).get<int>(),ref,g);if(!id)return false;action[key]=id;
        }
        if(action.contains("units")){
            Group selected;int missing=0;
            for(auto& u:action.at("units")){
                auto id=translate(u.get<int>(),ref,g);
                if(id)selected.push_back(id);else ++missing;
            }
            if(selected.empty()&&!action.at("units").empty())return false;
            if(missing)partial++;
            action["units"]=selected;
        }
        return true;
    }
};
}
int wmain(int argc,wchar_t** argv)try{
    if(argc!=7)throw std::runtime_error("opening_probe HUMAN.tfr ARENA PYTHON OUTPUT SECONDS [Phoenix|Breaker]");
    fs::path film=argv[1],folder=argv[4];int seconds=std::stoi(argv[5]);
    if(seconds<5||seconds>240)throw std::runtime_error("opening duration");
    std::wstring who=argv[6];
    if(who!=L"Phoenix"&&who!=L"Breaker")throw std::runtime_error("choose a shipped policy");
    {Playback verify(film);while(verify.tick()){}if(!verify.finished())throw std::runtime_error("input replay incomplete");}
    std::ifstream in(film);
    std::string line;std::getline(in,line);
    auto h=parseMessage(line);Config c(h.at("config"));
    if(!c.human||c.opening!="standard"||!c.mist||c.blitz)throw std::runtime_error("expected a standard fog game");
    std::map<int,J> clicks;
    while(std::getline(in,line)){
        auto row=parseMessage(line);if(row.contains("end"))break;
        if(!row.at("actions").empty())clicks[row.at("tick").get<int>()]=row.at("actions");
    }
    auto mode=who==L"Phoenix"?Rival::Phoenix:Rival::Breaker;
    bool control=mode==Rival::Breaker&&c.policy=="Breaker";
    auto pg=std::make_unique<Game>(-1,true,false,false,c.large,false,false,c.player,c.opponent,false,false,false);
    Game& g=*pg;
    g.prepareSquads();
    Playback recorded(film);auto& ref=recorded.game();
    LiveMatch bot(g,mode,false,true,folder,argv[2],argv[3]);
    Bindings links;
    int firstLock=-1, firstShot=-1, firstDamage=-1, miningTicks=0, firstMiner=-1, firstStop=-1;
    float lowestScout=1.f;
    std::map<Id,float> lastShot;
    int input=0,accepted=0,miss=0,spot=-1,tracked=0,response=-1,firstMineThreat=-1,guard=-1,previous=-1;
    J snapshots=J::array();
    while(g.frame<seconds*ticksPerSecond&&g.winner<0&&ref.winner<0&&!recorded.finished()){
        int now=g.frame;
        if(auto iter=clicks.find(now);iter!=clicks.end())for(auto action:iter->second){
            ++input;
            if(!control&&!links.apply(action,ref,g)){++miss;continue;}
            if(bot.impl->manual(action).accepted)++accepted;
        }
        g.begin();bot.step();g.sounds.clear();
        if(bot.botFailed()||g.frame==now)throw std::runtime_error("script stalled");
        if(!recorded.tick()&&ref.frame!=g.frame)break;
        if(control&&replaySignature(ref)!=replaySignature(g))throw std::runtime_error("control divergence at "+std::to_string(g.frame));
        // Referee diagnostics are sampled after the step and never fed to either player.
        bool active=false;
        for(const auto& u:g.entities)if(u.alive){
            if(u.side==1&&u.kind==K::Hauler&&u.ready()&&u.order.type==Act::Mine)active=true;
            if(!u.side&&u.kind==K::Scout){
                lowestScout=std::min(lowestScout,u.hp/float(u.maxHealth()));
                if(firstDamage<0&&u.hp<float(u.maxHealth()))firstDamage=g.frame;
            }
        }
        if(active){
            ++miningTicks;
            if(firstMiner<0)firstMiner=g.frame;
        }else if(firstMiner>=0&&firstStop<0)firstStop=g.frame;
        for(auto& e:g.entities)if(!e.side&&e.alive&&e.kind==K::Scout&&g.hasIntel(1,e)){
            if(spot<0)spot=g.frame;
            if(previous!=g.frame){previous=g.frame;++tracked;}
            for(const auto& u:g.entities)if(u.side==1&&u.alive){
                if(u.target==e.id){
                    if(firstLock<0)firstLock=g.frame;
                    if(firstShot<0&&u.lastFire>=0&&u.lastFire>lastShot[u.id])firstShot=g.frame;
                }
                if(firstMineThreat<0&&(u.kind==K::Hauler||u.kind==K::Refinery)&&close(e.p,u.p,18.f))firstMineThreat=g.frame;
                if(u.order.type==Act::Attack&&u.order.target==e.id){if(response<0)response=g.frame;
                    if(firstMineThreat>=0&&guard<0)guard=g.frame;}
            }
        }
        for(auto& u:g.entities)if(u.side==1&&u.alive)lastShot[u.id]=u.lastFire;
        if(g.frame%400==0)snapshots.push_back({{"tick",g.frame},{"blue",summary(g,0)},{"red",summary(g,1)}});
    }
    bot.finish();
    if(bot.failed())throw std::runtime_error("recording failed");
    auto out=bot.path();
    {Playback check(out);while(check.tick()){}if(!check.finished()||replaySignature(check.game())!=replaySignature(g))throw std::runtime_error("simulated replay diverged");}
    std::cout<<J{{"policy",utf8(who)},{"control",control},{"tick",g.frame},{"seen",spot},{"observed_ticks",tracked},{"targeted",response},
        {"first_lock",firstLock},{"first_shot",firstShot},{"first_damage",firstDamage},{"min_scout_health",lowestScout},
        {"first_miner",firstMiner},{"first_stop",firstStop},{"mining_ticks",miningTicks},
        {"first_scout_within_18",firstMineThreat},{"guard",guard},{"input",input},{"accepted",accepted},{"unmapped",miss},{"partial",links.partial},
        {"blue",summary(g,0)},{"red",summary(g,1)},{"snapshots",snapshots},{"trial",utf8(out.filename().wstring())}}.dump()<<'\n';return 0;
}catch(std::exception& x){std::cerr<<x.what()<<'\n';return 1;}
