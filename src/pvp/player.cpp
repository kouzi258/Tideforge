#include "app.hpp"

namespace forge::pvp {
PlayerOrders::PlayerOrders(App& owner):HumanOrders{owner.sim(),owner.duel.get()},app(owner){}

bool Online::temporary(Id id)const{
    if(!id)return false;
    for(auto& p:pending)if(std::find(p.predicted.begin(),p.predicted.end(),id)!=p.predicted.end())return true;
    return false;
}
Applied PlayerOrders::issue(Action&& a){
    auto& net=*app.online;
    if(net.phase!=Phase::Battle||net.blocked()||!net.socket||net.pending.size()>=80){
        app.message(L"正在等待服务器，指令未发送",2);return 0;
    }
    // Predicted buildings (including each wall segment) may have different
    // ids on the authority. Don't accidentally order an unrelated entity.
    if(net.temporary(a.actor)||net.temporary(a.target)||net.temporary(a.memory)||
       std::any_of(a.units.begin(),a.units.end(),[&](Id id){return net.temporary(id);})){
        app.message(L"正在确认新建筑，请稍后再下达指令",2);return 0;
    }
    a.seq=net.sequence+1;
    auto result=pvp::apply(game,0,a);
    if(result.accepted){
        Writer w(Msg::Input);a.wire(w);
        if(!net.socket->send(w.finish())){
            app.message(L"连接中断，指令未送达",2);return 0;
        }
        net.sequence=a.seq;
        net.pending.push_back({std::move(a),result.created});
    }
    return result;
}
int PlayerOrders::give(std::span<const Id> ids,Order o,bool queue){
    if(!app.online)return HumanOrders::give(ids,o,queue);
    Action a(Verb::Give);a.units.assign(ids.begin(),ids.end());a.flag=queue;
    a.at=o.dest;a.code=int(o.type);a.target=o.target;a.mine=o.mine;a.memory=o.memory;
    return issue(std::move(a)).accepted;
}
int PlayerOrders::board(std::span<const Id> ids,Id target){
    if(!app.online)return HumanOrders::board(ids,target);
    Action a(Verb::Board);a.units.assign(ids.begin(),ids.end());a.target=target;
    return issue(std::move(a)).accepted;
}
bool PlayerOrders::use(Id id,P p,Id target){
    if(!app.online)return HumanOrders::use(id,p,target);
    Action a(Verb::Use,id);a.at=p;a.target=target;
    return issue(std::move(a)).accepted!=0;
}
bool PlayerOrders::train(int side,K kind,Id id){
    if(!app.online)return HumanOrders::train(side,kind,id);
    Action a(Verb::Train,id);a.code=ix(kind);
    return issue(std::move(a)).accepted!=0;
}
bool PlayerOrders::cancel(Id id,int slot){
    if(!app.online)return HumanOrders::cancel(id,slot);
    auto* b=game.find(id);if(!b||slot<0||slot>=int(b->queue.size()))return false;
    Action a(Verb::Cancel,id);a.receipt=b->queue[slot].receipt;
    return issue(std::move(a)).accepted!=0;
}
Id PlayerOrders::place(Id id,P point,K kind){
    if(!app.online)return HumanOrders::place(id,point,kind);
    auto* b=game.find(id);int slot=b?b->readyKit(kind):-1;
    if(slot<0)return 0;
    Action a(Verb::Place,id);a.at=point;a.code=ix(kind);a.receipt=b->queue[slot].receipt;
    auto r=issue(std::move(a));return r.created.empty()?0:r.created.front();
}
Group PlayerOrders::placeWall(Id id,P first,P last){
    if(!app.online)return HumanOrders::placeWall(id,first,last);
    auto* b=game.find(id);int slot=b?b->readyKit(K::Wall):-1;
    if(slot<0)return {};
    Action a(Verb::Wall,id);a.at=first;a.end=last;a.code=ix(K::Wall);a.receipt=b->queue[slot].receipt;
    return issue(std::move(a)).created;
}
bool PlayerOrders::rally(Id id,P point,int mine,bool advance){
    if(!app.online)return HumanOrders::rally(id,point,mine,advance);
    Action a(Verb::Rally,id);a.at=point;a.mine=mine;a.flag=advance;
    return issue(std::move(a)).accepted!=0;
}
void PlayerOrders::clearRally(Entity& b){
    if(!app.online)return HumanOrders::clearRally(b);
    issue(Action(Verb::Clear,b.id));
}
int PlayerOrders::undoWaypoint(std::span<const Id> ids){
    if(!app.online)return HumanOrders::undoWaypoint(ids);
    Action a(Verb::Undo);a.units.assign(ids.begin(),ids.end());
    return issue(std::move(a)).accepted;
}
bool PlayerOrders::repair(Id id){
    return app.online?issue(Action(Verb::Repair,id)).accepted!=0:HumanOrders::repair(id);
}
bool PlayerOrders::sell(Id id){
    return app.online?issue(Action(Verb::Sell,id)).accepted!=0:HumanOrders::sell(id);
}
bool PlayerOrders::learnProtocol(int side,ProtocolId key){
    if(!app.online)return HumanOrders::learnProtocol(side,key);
    Action a(Verb::Learn);a.code=int(key);return issue(std::move(a)).accepted!=0;
}
bool PlayerOrders::castProtocol(int side,ProtocolId key,P point){
    if(!app.online)return HumanOrders::castProtocol(side,key,point);
    Action a(Verb::Cast);a.code=int(key);a.at=point;return issue(std::move(a)).accepted!=0;
}
void PlayerOrders::squad(int slot,std::span<const Id> ids,bool append){
    if(!app.online)return HumanOrders::squad(slot,ids,append);
    Action a(Verb::Squad);a.units.assign(ids.begin(),ids.end());a.flag=append;a.code=slot;
    issue(std::move(a));
}
void PlayerOrders::link(Id id,int slot){
    if(!app.online)return HumanOrders::link(id,slot);
    Action a(Verb::Link,id);a.code=slot;issue(std::move(a));
}
}
