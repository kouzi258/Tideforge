#include "app.hpp"

namespace forge {
namespace {
const Work* findTicket(const Game& g,Id yard,int receipt,K kind){
    auto* b=g.find(yard);
    if(!b||b->kind!=K::Base||!b->playerOwned()||!b->ready())return nullptr;
    for(auto& w:b->queue)if(w.receipt==receipt&&w.kind==kind)return &w;
    return nullptr;
}
}
const Work* App::siteOrder()const{return findTicket(sim(),constructor,siteReceipt,placement);}
bool App::pinned(int receipt)const{
    return std::any_of(sites.begin(),sites.end(),[&](const auto& s){return s.receipt==receipt;});
}
Id App::preferredFactory(K kind){
    auto* e=current();
    if(!e||!e->playerOwned()||e->kind!=rule(kind).factory||!e->ready()||e->queue.size()>=10)return 0;
    // An explicit factory keeps its rally point and squad binding. Spill to
    // the normal shortest-queue selector only when the preferred lane is full.
    if(e->kind==K::Base&&e->lane(kind)>=0)return 0;
    return e->id;
}
Entity* App::orderedKit(K kind){
    if(!building(kind))return nullptr;
    auto& g=sim();
    if(shift){
        auto* spare=g.producer(0,kind);
        if(spare&&spare->lane(kind)<0)return nullptr;
    }
    auto* selectedYard=current();
    Entity* best=nullptr;int rank=-1;
    for(auto& b:g.entities)if(b.playerOwned()&&b.kind==K::Base&&b.ready()){
        int slot=b.lane(kind);
        if(slot<0||b.queue[slot].kind!=kind)continue;
        const auto& job=b.queue[slot];
        if(kind==K::Wall&&job.fraction<1)continue;
        int score=(job.fraction>=1?4:0)+(pinned(job.receipt)?0:2)+int(selectedYard==&b);
        if(score>rank){best=&b;rank=score;}
    }
    return best;
}
void App::openSite(int lane){
    // Prefer a finished building, then an unplanned job. A selected yard
    // breaks ties. Two concurrent lanes always have independent receipts.
    Entity* best=nullptr;
    const Work* work=nullptr;
    int rank=-1;
    for(auto& b:sim().entities)if(b.playerOwned()&&b.ready()&&b.kind==K::Base)for(const auto& w:b.queue){
        if(lane&&defensiveKit(w.kind)!=(lane==2))continue;
        if(w.kind==K::Wall&&w.fraction<1)continue;
        int score=(w.fraction>=1?4:0)+(pinned(w.receipt)?0:2)+int(current()==&b);
        if(score>rank||(score==rank&&w.receipt<work->receipt)){best=&b;work=&w;rank=score;}
    }
    if(best)stageKit(*best,true,work->kind);
    else message(lane==2?L"防御栏暂无可选址的建筑  ·  Shift + B":L"按 B 选择要预制的建筑，围墙须等预制完成");
}
std::wstring App::placementIssue(K kind,P where)const{
    if(kind==K::None)return L"请选择建筑";
    auto at=snapped(where);
    for(const auto& pin:sites){
        if(pin.receipt==siteReceipt||!findTicket(sim(),pin.yard,pin.receipt,pin.kind))continue;
        auto margin=siteGap(kind,pin.kind);
        const auto& a=profile(kind);const auto& b=profile(pin.kind);
        if(std::abs(pin.point.x-at.x)<(a.width+b.width)*.5f+margin&&
           std::abs(pin.point.z-at.z)<(a.depth+b.depth)*.5f+margin)
            return std::wstring(L"这里已为")+b.shortName+L"预留空间";
    }
    return sim().site(0,kind,at,0,true);
}
P App::buildPoint(P cursor)const{
    const auto& g=sim();
    auto at=placement==K::Refinery?g.padCursor(cursor):snapped(cursor);
    if(!alt||placement==K::Wall||placement==K::None||placementIssue(placement,at).empty())return at;
    // Snap only on explicit request. The preview and the click use the same
    // point and visibility rules, including at the edge of a build radius.
    float radius=placement==K::Refinery?9.f:6.f;
    float best=radius*radius;
    auto tryPoint=[&](P p){
        auto d=norm2(p-cursor);
        if(d<=best&&g.arena.inside(p)&&placementIssue(placement,p).empty()){
            at=p;best=d;
        }
    };
    if(placement==K::Refinery){
        for(auto& district:g.arena.mines)tryPoint(district.pad);
    }else{
        auto center=at;
        for(int z=-6;z<=6;++z)for(int x=-6;x<=6;++x)tryPoint(center+P{float(x),float(z)});
    }
    return at;
}
void App::placeAt(P cursor){
    auto* job=siteOrder();
    if(!job){cancelMode();message(L"该订单已变更，请重新选择建筑",2);return;}
    P pos=buildPoint(cursor);
    if(auto why=placementIssue(placement,pos);!why.empty()){
        message(why,2);sound(Cue::Reject,.5f);return;
    }
    if(job->fraction<1){
        std::erase_if(sites,[&](const auto& pin){return pin.receipt==siteReceipt;});
        sites.push_back({constructor,job->receipt,placement,pos});
        message(std::wstring(profile(placement).shortName)+L" 已选址  ·  完工自动部署，再点订单可改址",1);
        markers.push_back({pos,cyan,wall});cancelMode();sound(Cue::Order);
        return;
    }
    if(Id result=inputs().place(constructor,pos,placement)){
        std::erase_if(sites,[&](const auto& pin){return pin.receipt==siteReceipt;});
        bool keep=shift,remote=siteReturn.has_value();K again=placement;cancelMode();
        if(!remote){
            choose({result});
            production=defensiveKit(again)?4:again==K::Shipyard?2:again==K::Airfield?3:0;
        }
        if(keep)inputs().train(0,again);
    }
}
void App::placeReserved(){
    // A pin is a local input intention. Recheck the ticket and the footprint
    // once, and record only a real placement via the ordinary human dispatcher.
    std::erase_if(sites,[&](const SitePin& s){
        auto* job=findTicket(sim(),s.yard,s.receipt,s.kind);
        if(!job)return true;
        if(job->fraction<1||(mode==Mode::Site&&s.receipt==siteReceipt))return false;
        if(inputs().place(s.yard,s.point,s.kind)){
            markers.push_back({s.point,good,wall});
            message(std::wstring(profile(s.kind).shortName)+L" 已按标记部署",1);
        }else message(std::wstring(profile(s.kind).shortName)+L" 原定位置不可用，已保留建筑  ·  Enter 改址",2);
        return true;
    });
}
}
