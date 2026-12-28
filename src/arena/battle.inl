// The two seats never learn the engine's sequential spawn serials. Only
// decision boundaries allocate handles, so read-only queries cannot change a replay.
struct Contacts {
    std::map<Id,int> forward;
    Group back{0};
    void add(Id i){
        if(forward.emplace(i,int(back.size())).second)back.push_back(i);
    }
    int handle(Id id)const{
        auto found=forward.find(id);
        return found==forward.end()?0:found->second;
    }
    Id resolve(int h)const{return h>0&&size_t(h)<back.size()?back[h]:0;}
};
struct Match {
    Config cfg;
    std::unique_ptr<Game> owned;
    Game& game;
    Contacts book[2];
    int decisions=0;
    explicit Match(const Config& c):cfg(c),owned(std::make_unique<Game>(c.level,c.mist,false,c.opening!="standard",c.large,
            c.opening=="arsenal",c.opening=="field"||c.opening=="heroes",c.player,c.opponent,c.opening=="heroes",c.opening=="coast",c.blitz)),game(*owned){
        game.fundOpening(c.openingCash);
        game.legacy=c.legacy;
        if(c.legacy){game.memory[0].clear();game.memory[1].clear();}
        game.openingCash=c.openingCash;
        game.classicPace=c.classicPace;
        game.preciseGround=c.preciseGround;
        game.garrisonRace=c.garrisonRace;
        game.nativePlan=c.nativePlan;
        game.fieldScreen=c.fieldScreen;
        game.noExhibition=c.rivalId=="impossible_full"||c.rivalId=="impossible_attack";
        if(c.rivalId=="impossible_attack")game.expert.mode=Intent::Finish;
        if(c.human){
            if(c.blitz)game.prepareSquads();
            if(c.opening=="protocols"){
                for(auto& tree:game.protocols)tree.merit=protocolThresholds.back();
                game.messages.clear();
            }
        }else game.begin();
        identify();
    }
    Match(const Config& c,Game& active):cfg(c),game(active){identify();}
    Match(const Config& c,Game&& restored):cfg(c),owned(std::make_unique<Game>(std::move(restored))),game(*owned){
        game.openingCash=c.openingCash;
        game.classicPace=c.classicPace;
        game.preciseGround=c.preciseGround;
        game.garrisonRace=c.garrisonRace;
        game.nativePlan=c.nativePlan;
        game.fieldScreen=c.fieldScreen;
        game.noExhibition=c.rivalId=="impossible_full"||c.rivalId=="impossible_attack";
    }
    bool done()const{return game.winner>=0||game.frame>=cfg.limit*ticksPerSecond;}
    bool visible(int s,P p)const{
        return game.arena.inside(p)&&(s?game.opponentFog:game.fog)[World::id(p)]==2;
    }
    void identify(){
        for(int s=0;s<(cfg.level<0?2:1);++s){
            auto note=[&](const Entity& u){
                if(game.hasIntel(s,u)||(u.carrier&&u.side==s))book[s].add(u.id);
            };
            for(auto& u:game.entities)note(u);
            for(auto& u:game.relays)note(u);
            for(auto& u:game.houses)note(u);
        }
    }
    Entity* lookup(int s,int id,bool own) {
        auto* e=game.find(book[s].resolve(id));
        must(e&&game.hasIntel(s,*e)&&(!own||e->side==s),"target_unavailable","对象不可用，请查看当前视野与归属");
        return e;
    }
    bool siteVisible(int s,K k,P p)const{
        // Shipyards are allowed in the publicly charted zone outside normal sight.
        return k==K::Shipyard||visible(s,snapped(p));
    }
    J sites(int s,K k,P near,int limit,int radius,Id ignored=0)const{
        must(building(k)&&(k!=K::Base||ignored)&&!civic(k),"not_buildable","请选择可预制建筑");
        J list=J::array();
        std::vector<P> candidates;
        P center=snapped(near);
        if(k==K::Refinery){
            for(auto& m:game.arena.mines)if(siteVisible(s,k,m.pad)&&close(m.pad,near,float(radius)))candidates.push_back(m.pad);
        }else for(int z=-radius;z<=radius;++z)for(int x=-radius;x<=radius;++x){
            P p=center+P{float(x),float(z)};
            if(game.arena.inside(p)&&siteVisible(s,k,p)&&close(p,near,float(radius)))candidates.push_back(p);
        }
        std::stable_sort(candidates.begin(),candidates.end(),[=](P a,P b){return norm2(a-near)<norm2(b-near);});
        for(auto p:candidates){
            if(game.site(s,k,p,ignored,true).empty())list.push_back(point(p));
            if(int(list.size())==limit)break;
        }
        return list;
    }

#include "actions.inl"
#include "observe.inl"
#include "inspect.inl"

    J apply(int s,const J& all){
        J results=J::array();
        for(const auto& a:all){
            try{results.push_back(action(s,a));}
            catch(const Issue& e){results.push_back(e.json());}
        }
        return results;
    }
    void submit(const J& left,const J& right,J& r0,J& r1,J* redObservation=nullptr){
        // Concurrent decisions are sealed first. Alternate only tie priority
        // (a contested footprint, a sold target, etc.) between external scripts.
        if(cfg.human){
            r0=J::array();
            for(auto& order:left)r0.push_back(applyManual(game,order).receipt());
            if(cfg.level<0){
                if(game.frame%cfg.decisionTicks()==0){
                    identify();
                    if(redObservation)*redObservation=observe(1,"full");
                }
                r1=apply(1,right);
            }
            game.begin();
        }else if(cfg.level<0&&decisions%2==1){
            r1=apply(1,right);r0=apply(0,left);
        }else{
            r0=apply(0,left);
            if(cfg.level<0)r1=apply(1,right);
        }
        ++decisions;
    }
    void advance(int n,string* states=nullptr){
        if(states)states->reserve(size_t(n)*16);
        for(int i=0;i<n&&!done();++i){
            game.tick();
            game.sounds.clear();
            if(states)*states+=std::format("{:016x}",replaySignature(game));
        }
        identify();
    }
};
