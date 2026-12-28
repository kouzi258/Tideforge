#include "game.hpp"

namespace forge {
int Game::padAt(P p)const{
    p=snapped(p);
    for(int i=0;i<int(arena.mines.size());++i)if(arena.mines[i].pad==p)return i;
    return -1;
}
P Game::padCursor(P p)const{
    for(auto& o:arena.mines)if(close(p,o.pad,4.5f)||close(p,o.p,3.8f))return o.pad;
    return snapped(p);
}
bool Game::blocksHaulRoute(P p,float w,float d)const{
    for(auto& o:arena.mines){
        const auto& ref=rule(K::Refinery);
        if(std::abs(o.pad.x-p.x)<(ref.width+w)*.5f+1.f&&std::abs(o.pad.z-p.z)<(ref.depth+d)*.5f+1.f)return true;
        // Pads lie on a cardinal axis. Keep the loading lane wide enough for a hauler.
        P length=o.unloadPoint()-o.loadPoint();
        if(rectDistance(p-(o.p+o.pad)*.5f,w+std::abs(length.x),d+std::abs(length.z))<2.f)return true;
    }
    return false;
}
const Entity* Game::refineryAt(int mine)const{
    if(mine<0||mine>=int(arena.mines.size()))return nullptr;
    for(auto& b:entities)if(b.alive&&b.kind==K::Refinery&&b.rallyMine==mine)return &b;
    return nullptr;
}
const Entity* Game::minerAt(int mine,Id except)const{
    auto* ref=refineryAt(mine);if(!ref)return nullptr;
    auto onDuty=[&](const Order& o){return o.type==Act::Mine&&o.mine==mine&&o.refinery==ref->id;};
    for(auto& u:entities)if(u.alive&&u.id!=except&&u.kind==K::Hauler&&u.side==ref->side&&
        (onDuty(u.order)||std::any_of(u.orders.begin(),u.orders.end(),onDuty)))return &u;
    return nullptr;
}
bool Game::mineFree(int mine,int side,Id except)const{
    auto* ref=refineryAt(mine);
    return ref&&ref->ready()&&ref->under(side)&&!minerAt(mine,except);
}
void Game::updateHaulers(const Entity& ref){
    if(!mineFree(ref.rallyMine,ref.side))return;
    Entity* best=nullptr;
    for(auto& u:entities)if(u.ready()&&u.kind==K::Hauler&&u.sameCommand(ref)&&!u.anchored&&
       u.order.type==Act::Idle&&u.orders.empty()&&(!best||dist(u.p,ref.p)<dist(best->p,ref.p)))best=&u;
    if(!best)return;
    Order run{Act::Mine,arena.mines[ref.rallyMine].p,0,ref.rallyMine};run.refinery=ref.id;
    assign(*best,run);
}
void Game::gather(Entity& e){
    auto* b=find(e.home);
    if(!b||!b->ready()||!b->sameCommand(e)||b->kind!=K::Refinery||b->rallyMine<0||
       b->rallyMine!=e.order.mine||e.order.refinery!=b->id){
        e.home=0;dispatch(e);return;
    }
    const auto& deposit=arena.mines[e.order.mine];
    const bool full=e.cargo>0;
    bool oldPad=b->p!=deposit.pad;
    if(oldPad){
        // Legacy saves may have a factory several tiles off the new pad.
        // The old trucks still drive all the way home, with the same pay cap.
        auto& approach=e.order.approach;
        if(approach==World::invalid||!littoral.pass(approach)||e.revision!=littoral.revision){
            P goal=full?b->p:deposit.p;
            approach=littoral.nearest(goal+unit(e.p-goal)*(full?4.5f:3.9f),8);
        }
        if(approach==World::invalid)return;
        if(!close(approach,e.p,.4f)){e.harvest=0;travel(e,approach,true);return;}
    }
    const P dock=oldPad?e.p:full?deposit.unloadPoint():deposit.loadPoint();
    const P other=full?deposit.loadPoint():deposit.unloadPoint();
    e.order.approach=dock;
    float gap=dist(e.p,dock);
    if(gap>.002f){
        e.harvest=0;
        // Only the marked, straight loading lane has a regulated speed. Detours
        // (including a return from a crush order) still use normal pathfinding.
        float length=dist(dock,other);
        if(gap>length+.1f||!littoral.line(e.p,dock)){travel(e,dock,true);return;}
        e.path.clear();
        constexpr int leg=(cycleTicks-loadTicks-unloadTicks)/2;
        static_assert(leg>0&&2*leg+loadTicks+unloadTicks==cycleTicks);
        float pace=length/leg;
        if(e.slowed>0)pace*=.58f;
        if(e.ratio()<.25f)pace*=.78f;
        if(e.skill>0)pace*=.75f;
        const float step=std::min(pace,gap);
        e.yaw=turn(e.yaw,angle(dock-e.p),.21f);
        e.p+=(dock-e.p)*(step/gap);e.step+=step;e.moving=true;
        return;
    }
    e.path.clear();e.yaw=turn(e.yaw,angle(other-dock),.14f);
    e.harvest+=timeStep;
    if(e.harvest+.0001f<(full?unloadTicks:loadTicks)*timeStep)return;
    if(full&&frame<b->nextIncome)return;
    e.harvest=0;e.reroute=0;e.order.approach=World::invalid;
    if(!full){e.cargo=Ore::value;return;}
    // Rate-limit the refinery as well, even if a loaded replacement arrives.
    b->nextIncome=frame+cycleTicks;
    auto& s=account(e);s.cash+=Ore::value;s.earned+=Ore::value;
    effects.push_back({Fx::Income,b->p,b->p,clock,1.51f,e.side,1,b->spec().height,0,Hit::None,Ore::value});
    if(e.playerOwned())cue(Cue::Credit,b->p,.5f);
    e.cargo=0;
}
}
