#include "game.hpp"

namespace forge {
P Game::destination(K k,P p,int radius)const{
    if(p==World::invalid)return p;
    if(flying(k))return arena.confine(p,2.5f);
    return map(k).nearest(p,radius);
}
bool Game::hasIntel(int side,const Entity& t)const{
    if(!t.alive)return false;
    if(t.side==side)return true;
    // The AI broadcasts only its own performers, never the surrounding army.
    if(!side&&expert.showing()&&((t.parading&&close(t.p,expert.square,13))||t.id==expert.copyId))return true;
    if(superweapon(t.kind)&&t.ready())return true;
    if(inProtocol(side,ProtocolId::Survey,t.p)||(!t.hiddenSub()&&scanned(side,t.p)))return true;
    if(mist&&t.marked<=0&&(!arena.inside(t.p)||(side?opponentFog:fog)[World::id(t.p)]!=2))return false;
    // Turning off map fog does not neutralize a submarine's ability to hide.
    if(!t.hiddenSub())return true;
    for(const auto& u:entities)if(u.ready()&&u.side==side){
        float r=u.kind==K::Frigate?(u.skill>0?27.f:15.f):u.kind==K::Seeker?20.f:
            u.kind==K::Shipyard?10.f:ship(u.kind)?3.65f:0.f;
        if(r>0&&close(u.p,t.p,r))return true;
    }
    return false;
}
bool Game::torpedoLine(P a,P b)const{
    int steps=std::max(1,int(std::ceil(dist(a,b)*2)));
    for(int i=1;i<steps;i++)
        if(!water.onLand(a+(b-a)*(float(i)/steps)))return false;
    return true;
}
bool Game::eligible(const Entity& u,const Entity& t)const{
    if(t.portHQ()&&t.hp<=1.f)return false;
    if(u.side==1&&expert.restrain()&&(building(t.kind)||t.kind==K::MCV||t.kind==K::Hauler||u.parading))return false;
    return (u.alive||u.carrier<0)&&t.alive&&u.side!=t.side&&u.canHit(t)&&hasIntel(u.side,t);
}
int Game::controlled(int side)const{
    return int(std::count_if(relays.begin(),relays.end(),[&](const Relay& s){return s.alive&&s.side==side;}));
}
P Game::shipyardSite(int side)const{
    auto valid=[&](P p){return site(side,K::Shipyard,p).empty();};
    if(valid(arena.ports[side]))return arena.ports[side];
    // A relocated construction yard still gets a suggestion on its own coast.
    P best=World::invalid;float bestDist=1e8f;
    for(auto& b:entities)if(b.ready()&&b.under(side)&&b.kind==K::Base){
        constexpr int radius=int(dockRadius);
        for(int x=-radius;x<=radius;++x)for(int z=-radius;z<=radius;++z){
            P p=snapped(b.p+P{float(x),float(z)});
            float d=norm2(p-b.p);
            if(d<bestDist&&water.pass(p)&&valid(p)){best=p;bestDist=d;}
        }
    }
    return best;
}
void Game::prepareFront(){
    // Both commanders begin with the same force and income. All subsequent
    // production, repairs, damage and power costs use the normal match rules.
    started=true;
    brain.wave=impossible()?27.f:difficulty==0?118.f:difficulty==1?76.f:48.f;
    brain.sortie=impossible()?19.f:difficulty==0?86.f:difficulty==1?52.f:31.f;
    brain.seaWave=8;
    for(int s=0;s<2;s++){
        float sign=s?-1.f:1.f;
        auto add=[&](K k,float x,float z){return spawn(s,k,arena.home(s,P{x,z}*sign));};
        if(blitz){
            sides[s].cash=0;
            add(K::Base,-36,11);
            add(K::Factory,arena.large?-47.f:-45.f,arena.large?23.f:20.f);
            add(K::Airfield,arena.large?-36.f:-33.f,arena.large?23.f:21.f);
            add(K::Barracks,-27,0);
            spawn(s,K::Shipyard,arena.ports[s]);
            continue;
        }
        sides[s].cash=3400;
        add(K::Base,-36,11);add(K::Plant,-48,11);add(K::Plant,-49,-3);
        Id ref=spawn(s,K::Refinery,arena.mines[s].pad);add(K::Factory,arena.large?-47.f:-45.f,arena.large?23.f:20.f);
        add(K::Airfield,arena.large?-36.f:-33.f,arena.large?23.f:21.f);
        add(K::Barracks,-27,0);add(K::Sam,-25,20);
        spawn(s,K::Shipyard,arena.ports[s]);
        if(field){
            add(K::Lift,heroes?-44.f:-34.f,heroes?28.f:25.f);
        }else{
            add(K::Tank,-26,9);add(K::Flak,-26,13);
            add(K::Rifle,-29,10);add(K::Rifle,-29,12);add(K::Rocket,-27,11);
            add(K::Cutter,-67,3);add(K::Frigate,-62,1);
            add(K::Cruiser,-71,10);add(K::Sub,-69,16);add(K::Lander,arena.large?-63.f:-59.f,arena.large?-6.f:-5.f);
            add(K::Interceptor,-34,29);add(K::Gunship,-40,32);
            add(K::Bomber,-46,30);add(K::Seeker,-52,27);add(K::Lift,-28,26);
        }
        refresh();exitFactory(*find(ref),K::Hauler);
    }
    refresh();visibility();
    messages.clear();
    if(!arsenal&&!field)notify(L"海空前线   ·   工程师可游至补给站，占领后持续获得收入",1,6);
}
void Game::relayStep(){
    if(drill)return;
    bool hospital[2]{},workshop[2]{};
    for(auto& s:relays){
        if(!s.alive)continue;
        s.progress=0;s.occupant=-1;
        bool teams[2]{};
        for(auto& e:entities)if(e.ready()&&!e.silenced()&&e.order.type==Act::Engineer&&e.order.target==s.id&&s.gap(e.p)<=2.25f)
            teams[e.side]=true;
        s.contested=teams[0]&&teams[1];
        for(const auto& e:entities)if(e.ready()&&e.kind==K::Engineer&&e.order.type==Act::Engineer&&
                e.order.target==s.id&&e.work>s.progress){
            s.occupant=e.side;s.progress=e.work;
        }
        if(s.side<0||s.contested)continue;
        if(s.service==Service::Hospital){hospital[s.side]=true;continue;}
        if(s.service==Service::Workshop){workshop[s.side]=true;continue;}
        if(!blitz&&frame>=s.nextIncome){
            s.nextIncome=frame+supplyTicks;
            auto& eco=sides[s.side];eco.cash+=supplyPayment;eco.earned+=supplyPayment;eco.seaIncome+=supplyPayment;
            effects.push_back({Fx::Income,s.p,s.p,clock,1.4f,s.side,1,s.spec().height,0,Hit::None,supplyPayment});
        }
        if(s.seaborne&&frame%10==0)for(auto& u:entities)if(u.alive&&u.side==s.side&&ship(u.kind)&&close(u.p,s.p,8)&&u.ratio()<1){
            u.hp=std::min(float(u.maxHealth()),u.hp+5);
            effects.push_back({Fx::Heal,u.p,u.p,clock,.52f,u.side,1,u.top()});
        }
    }
    // Territory grants a single global benefit, including embarked or garrisoned troops.
    if(frame%20==0)for(auto& u:entities)if((u.alive||u.carrier)&&u.hp>0&&u.ratio()<1){
        const float rate=infantry(u.kind)&&hospital[u.side]?.0065f:vehicle(u.kind)&&workshop[u.side]?.0045f:0;
        if(rate>0)u.hp=std::min(float(u.maxHealth()),u.hp+u.maxHealth()*rate);
    }
}
}
