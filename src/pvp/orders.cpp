#include "orders.hpp"

namespace forge::pvp {
Applied apply(Game& g,int side,const Action& a){
    if(side<0||side>1||g.winner!=-1||a.units.size()>maxGroup||a.mine<-1||a.mine>=int(g.arena.mines.size()))return 0;
    auto own=[&](Id id){auto* e=g.find(id);return e&&e->side==side;};
    auto* actor=g.find(a.actor);
    if(a.actor&&(!actor||actor->side!=side))return 0;
    auto* target=g.find(a.target);
    if(a.target&&(!target||(!g.hasIntel(side,*target)&&!(civic(target->kind)&&!target->fieldFort))))return 0;
    // Resolve every id against the authority at execution time. A dead unit
    // can drop out of a selection between two ticks. Never transfer commands
    // to a captured unit, include duplicates or operate an enemy factory.
    Group team;team.reserve(a.units.size());
    for(Id id:a.units){
        if(!g.find(id))continue;
        if(!own(id)||std::find(team.begin(),team.end(),id)!=team.end())return 0;
        team.push_back(id);
    }
    switch(a.op){
    case Verb::Give:{
        Act op=Act(a.code);
        switch(op){
        case Act::Idle:case Act::Hold:break;
        case Act::Attack:case Act::Follow:case Act::Engineer:case Act::Garrison:
            if(!target)return 0;
            break;
        case Act::Mine:
            if(a.mine<0)return 0;
            break;
        case Act::Crush:case Act::Move:case Act::Advance:case Act::Patrol:case Act::Ground:
            if(!g.arena.inside(a.at))return 0;
            break;
        default:return 0;
        }
        if(a.memory&&op!=Act::Ground)return 0;
        if(a.target&&op!=Act::Crush&&op!=Act::Attack&&op!=Act::Follow&&op!=Act::Engineer&&op!=Act::Garrison)return 0;
        Order order{op,target?target->p:a.at,a.target,a.mine};
        order.memory=a.memory;
        return g.give(team,order,a.flag);
    }
    case Verb::Board:return own(a.target)?g.board(team,a.target):0;
    case Verb::Undo:return g.undoWaypoint(team);
    case Verb::Squad:{
        unsigned bit=squadBit(a.code);if(!bit)return 0;
        if(!a.flag)for(auto& e:g.entities)if(e.side==side){
            e.groups&=~bit;
            if(e.reinforce==a.code)e.reinforce=0;
        }
        for(auto id:team)g.find(id)->groups|=bit;
        return 1;
    }
    case Verb::Train:{
        if(a.code<0||a.code>=kinds||a.seq<1||a.seq>10000000)return 0;
        K k=K(a.code);
        if(k==K::Base||rule(k).factory==K::None)return 0;
        auto* b=g.producer(side,k,a.actor);
        if(!b||!g.train(side,k,a.actor))return 0;
        // Receipts belong to the issuing seat and survive prediction and
        // reconnection. The other player's simultaneous order has no effect.
        b->queue.back().receipt=a.seq;
        return 1;
    }
    case Verb::Learn:return g.learnProtocol(side,ProtocolId(a.code))?1:0;
    case Verb::Cast:
        return validProtocol(ProtocolId(a.code))&&g.arena.inside(a.at)&&g.castProtocol(side,ProtocolId(a.code),a.at)?1:0;
    default:break;
    }
    if(!actor)return 0;
    switch(a.op){
    case Verb::Use:return g.use(a.actor,a.at,a.target)?1:0;
    case Verb::Cancel:{
        for(int i=0;i<int(actor->queue.size());++i)
            if(actor->queue[i].receipt==a.receipt&&a.receipt>0)return g.cancel(a.actor,i)?1:0;
        return 0;
    }
    case Verb::Place:case Verb::Wall:{
        K k=K(a.code);
        if(a.code<0||a.code>=kinds||!building(k)||!g.arena.inside(a.at))return 0;
        int slot=actor->readyKit(k);
        if(slot<0||actor->queue[slot].receipt!=a.receipt)return 0;
        Applied r;
        if(a.op==Verb::Wall){
            if(k!=K::Wall||!g.arena.inside(a.end))return 0;
            r.created=g.placeWall(a.actor,a.at,a.end);
        }else if(auto id=g.place(a.actor,a.at,k))r.created.push_back(id);
        r.accepted=int(r.created.size());return r;
    }
    case Verb::Rally:return g.rally(a.actor,a.at,a.mine,a.flag)?1:0;
    case Verb::Clear:if(!productionSite(actor->kind))return 0;g.clearRally(*actor);return 1;
    case Verb::Repair:return g.repair(a.actor)?1:0;
    case Verb::Sell:return g.sell(a.actor)?1:0;
    case Verb::Link:
        if(!productionSite(actor->kind)||a.code<0||a.code>squadCount)return 0;
        actor->reinforce=a.code;return 1;
    default:return 0;
    }
}
}
