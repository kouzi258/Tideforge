#include "app.hpp"
#include <fstream>

namespace forge {
// Only player input preferences live here. No match data, replay flags or
// arena settings go into this file.
void App::readControls(){
    if(saveRoot.empty())return;
    std::ifstream f(saveRoot.parent_path()/L"player-controls.ini");
    std::string format;bool build=false,keys=false;
    if(f>>format>>build>>keys&&format=="controls-v1"){directBuild=build;showKeys=keys;}
}
void App::saveControls()const{
    if(saveRoot.empty())return;
    auto folder=saveRoot.parent_path();
    std::error_code ec;std::filesystem::create_directories(folder,ec);
    if(!ec)std::ofstream(folder/L"player-controls.ini")<<"controls-v1 "<<directBuild<<' '<<showKeys<<'\n';
}
void App::cycleFactory(K kind){
    Group list;
    for(auto& e:sim().entities)if(e.playerOwned()&&e.alive&&
        (kind==K::Base?command(e.kind):e.kind==kind))list.push_back(e.id);
    if(list.empty()){
        if(kind==K::Base){home();message(L"当前没有指挥部或基地车");}
        else message(std::wstring(L"尚无")+profile(kind).name+L"    按 B 打开建筑栏",2);
        return;
    }
    auto* previous=current();
    auto it=std::find(list.begin(),list.end(),previous?previous->id:0);
    if(it==list.end()||++it==list.end())it=list.begin();
    auto* site=sim().find(*it);
    choose({*it});if(kind==K::Base)production=0;
    setView(site->p,22);
    std::wstring text=std::wstring(profile(site->kind).name)+L"   "+num(int(it-list.begin())+1)+L" / "+num(int(list.size()));
    if(kind!=K::Base)text+=L"    队列  "+num(int(site->queue.size()))+L" / 10";
    message(std::move(text),1);
}
std::span<const K> App::productionItems()const{
    if(production!=1)return catalogue(production);
    if(infantryTab)return barracksRoster;
    return motorPool;
}

bool App::quickBuy(SDL_Keycode key){
    if(alt||sim().drill)return false;
    auto cards=productionItems();
    // Retain the older shortcut outside blitz. Ctrl+R is resupply in blitz.
    if(ctrl&&key==SDLK_R&&!sim().blitz&&cards.size()>=10)key=SDLK_T;
    for(size_t i=0;i<std::size(productionKeys);++i){
        if(key!=productionKeys[i]||(!ctrl&&i>=3))continue;
        if(i>=cards.size())return true; // never leak Ctrl+F / Z etc. to unit skills
        K kind=cards[i];
        if(kind==K::Hero&&sim().count(0,K::Hero))apply({{},Op::FindHero},false);
        else purchase(kind);
        return true;
    }
    return false;
}

// Receipts survive queue advancement and identify the same paid order even
// when two factories complete jobs between the last frame and a mouse click.
void App::undoPurchase(K filter){
    auto& g=sim();
    int count=0,refund=0;
    int wanted=filter!=K::None&&shift&&!building(filter)?5:1;
    for(;count<wanted;++count){
        Id factory=0;int index=-1,last=-1,bill=0;
        for(auto& e:g.entities)if(e.alive&&e.playerOwned()){
            for(int i=0;i<int(e.queue.size());i++){
                auto& job=e.queue[i];
                if(job.receipt>last&&(filter==K::None||job.kind==filter)){
                    last=job.receipt;factory=e.id;index=i;bill=rule(job.kind).cost;
                }
            }
        }
        if(!factory||!inputs().cancel(factory,index))break;
        if(siteReceipt==last)cancelMode();
        std::erase_if(sites,[&](auto& pin){return pin.receipt==last;});
        refund+=bill;
    }
    if(!count)message(L"没有可撤回的订单");
    else message(L"已撤回 "+num(count)+L" 项"+(g.blitz?L"":L"    退还 $"+num(refund)),1);
}
void App::stageKit(Entity& hq,bool returnToBattle,K kind){
    const int slot=kind==K::None?hq.readyKit():hq.lane(kind);
    if(slot<0||hq.side||hq.kind!=K::Base||(kind!=K::None&&hq.queue[slot].kind!=kind))return;
    const auto& job=hq.queue[slot];
    if(job.kind==K::Wall&&job.fraction<1){message(L"待围墙预制完成后，拖动连建");return;}
    cancelMode();
    if(returnToBattle)siteReturn=view;
    mode=Mode::Site;placement=job.kind;constructor=hq.id;siteReceipt=job.receipt;
    sound(Cue::Select);
    if(returnToBattle)setView(hq.p,std::min({21.f,view.area.w/61.f,view.area.h/50.f}));
    if(pinned(siteReceipt))message(L"左键确认新位置，Esc 或右键保留原位置",1);
    else if(job.fraction<1)message(L"提前选址  ·  左键标记，预制完成后自动部署",1);
    if(placement==K::Wall)message(L"左键拖动连建  ·  按段计费，松开确认，右键取消",1);
    if(placement==K::Refinery){
        auto& g=sim();
        P near=World::invalid;float best=1e8f;
        for(auto& m:g.arena.mines)if(placementIssue(K::Refinery,m.pad).empty()){
            const float d=dist(m.pad,view.center);if(d<best){best=d;near=m.pad;}
        }
        if(near!=World::invalid){
            if(!view.area.inset(72).contains(view.project(near)))setView(near,std::min(21.f,view.area.w/48.f));
            message(L"点击金矿或配套地基部署精炼厂",1);
        }else message(L"没有可用矿坪，请用矿车或基地车扩张建造范围",2);
    }
    if(placement==K::Shipyard){
        suggestedDock=sim().shipyardSite(0);
        if(suggestedDock!=World::invalid){
            setView(suggestedDock,std::min(22.f,view.area.w/48.f));
            message(L"海面金框为推荐船坞位置，左键确认",1);
        }else message(L"附近没有完整海面，请迁移基地车或清理港区",2);
    }
}

SquadInfo App::squadInfo(int slot)const{
    const auto& g=sim();
    SquadInfo info;
    int most=0;
    std::array<int,kinds> tally{};
    for(auto& e:g.entities)if(e.playerOwned()&&(e.groups&squadBit(slot))&&(e.alive||e.carrier)){
        if(e.alive)info.members.push_back(e.id);
        else{
            if(!g.find(e.carrier))continue;
            ++info.passengers;
            if(std::find(info.carriers.begin(),info.carriers.end(),e.carrier)==info.carriers.end())info.carriers.push_back(e.carrier);
        }
        int amount=++tally[ix(e.kind)];
        if(amount>most||(amount==most&&e.spec().cost>profile(info.icon).cost)){
            most=amount;info.icon=e.kind;
        }
        info.hp+=int(std::ceil(e.hp));info.maximum+=e.maxHealth();
        info.underFire|=g.clock-e.lastHit<4;
    }
    for(auto& e:g.entities)if(e.alive&&e.playerOwned()&&e.reinforce==slot)++info.sources;
    return info;
}

void App::frameGroup(const Group& members){
    P lo{1000,1000},hi{-1000,-1000};
    for(Id id:members)if(auto* e=sim().find(id)){
        lo={std::min(lo.x,e->p.x),std::min(lo.z,e->p.z)};
        hi={std::max(hi.x,e->p.x),std::max(hi.z,e->p.z)};
    }
    if(lo.x>hi.x)return;
    float span=std::min(view.area.w/(hi.x-lo.x+17),view.area.h/((hi.z-lo.z+18)*std::sin(view.elevation)));
    setView((lo+hi)*.5f,std::min(std::max(22.f,view.zoom),span));
}

void App::commandSquad(int slot,bool right,bool twice,bool clicked){
    auto& g=sim();unsigned bit=squadBit(slot);if(!bit)return;
    const std::wstring name=num(slot%10)+L" 队";
    auto clear=[&](){inputs().squad(slot,{},false);};
    auto info=squadInfo(slot);
    bool emptySlot=clicked&&info.size()==0&&!info.sources&&!alt&&!shift;
    if(ctrl||right||emptySlot){
        lastTeam=0;
        if(ctrl&&alt){clear();message(L"已清空 "+name);return;}
        auto* lead=current();
        if(!lead||!lead->playerOwned()){message(L"先框选己方部队，再按 Ctrl + 数字编队");return;}
        if(civic(lead->kind)){message(L"驻军沿用原编队，选中驻军楼按 F 撤出");return;}
        bool append=right||shift;
        if(append&&productionSite(lead->kind)&&lead->kind!=K::Refinery){
            if(!info.members.empty()&&building(g.find(info.members.front())->kind)){
                message(L"这个编号已存建筑，请选择其他编号",2);return;
            }
            inputs().link(lead->id,lead->reinforce==slot?0:slot);
            message(std::wstring(lead->spec().shortName)+(lead->reinforce?L"   →   "+name+L"   新兵自动入队":L"   已解除自动入队"),1);
            sound(Cue::Order);return;
        }
        if(append&&info.size()&&(building(lead->kind)||(!info.members.empty()&&building(g.find(info.members.front())->kind)))){
            message(L"建筑需单独编号，Ctrl + 数字可替换",2);return;
        }
        if(append&&building(lead->kind)&&info.sources){
            message(L"该编队正在接收增援，Ctrl + 数字可替换",2);return;
        }
        inputs().squad(slot,selected,append);
        message(name+L"   ·   编队已保存",1);
        sound(Cue::Select,.69f);return;
    }
    auto& active=info.members.empty()?info.carriers:info.members;
    if(active.empty()){message(name+(info.sources?L" 等待增援":L" 为空    Ctrl + 数字编队"));lastTeam=0;return;}
    if(alt){frameGroup(active);lastTeam=0;return;}
    bool locate=!shift&&(twice||(lastTeam==slot&&wall-lastRecall<.38f));
    if(shift&&current()&&!current()->side&&(building(current()->kind)||building(g.find(active.front())->kind))){
        message(L"建筑和移动单位需分开选择");return;
    }
    choose(active,shift);
    if(locate)frameGroup(active);
    lastTeam=shift?0:slot;lastRecall=wall;
    if(info.passengers)message(name+(info.members.empty()?L"    已登乘，选中载具":L"    部分队员已登乘"));
}

XY App::miniPoint(P p)const{
    auto box=miniMap();
    return box.center()+XY{box.w*p.x/sim().arena.spanX(),box.h*p.z/sim().arena.spanZ()};
}
MapPick App::pickMini(XY at){
    auto& g=sim();auto* lead=current();
    MapPick result{g.arena.confine(miniWorld(at),.01f)};
    if(siteTool()||!lead||!lead->playerOwned()||alt||ctrl||mode==Mode::Ground||mode==Mode::Site||mode==Mode::Protocol||mode==Mode::Airdrop||mode==Mode::Patrol||mode==Mode::Salvo||mode==Mode::Landing)return result;
    if(mode==Mode::Normal&&(lead->kind==K::Hauler||lead->kind==K::Refinery)){
        float best=largeRadar?9.f:5.f;
        for(int i=0;i<int(g.arena.mines.size());++i){
            auto d=miniPoint(g.arena.mines[i].p)-at;
            float distance=std::sqrt(d.x*d.x+d.y*d.y);
            if(distance<best){result.ore=i;best=distance;result.point=g.arena.mines[i].p;}
        }
        if(result.ore!=-1)return result;
    }
    if(building(lead->kind))return result;
    float best=1e6f;
    for(auto& e:g.entities)if(e.alive&&g.shown(e)){
        if(mode==Mode::Engineering&&!building(e.kind))continue;
        if(!e.side){
            if(mode!=Mode::Normal&&mode!=Mode::Engineering)continue;
            if(!((lead->kind==K::Engineer&&building(e.kind))||assists(lead->kind,e.kind)||
                (lead->kind==K::Hauler&&e.kind==K::Refinery)||
                (transport(e.kind)&&plane(lead->kind)==Layer::Ground)))continue;
        }
        auto delta=miniPoint(e.p)-at;
        float range=(command(e.kind)||superweapon(e.kind)?5.3f:building(e.kind)?4.2f:3.4f)*(largeRadar?1.4f:1);
        float score=delta.x*delta.x+delta.y*delta.y;
        if(score>range*range||score>=best)continue;
        best=score;result.unit=e.id;result.point=e.p;
    }
    for(auto* group:{&g.houses,&g.relays})for(auto& point:*group)if(point.alive){
        if(mode==Mode::Engineering&&point.kind!=K::Station)continue;
        XY delta=miniPoint(point.p)-at;
        float score=delta.x*delta.x+delta.y*delta.y;
        if(score>=(largeRadar?69.f:31.f)||score>=best)continue;
        best=score;result.unit=point.id;result.point=point.p;
    }
    return result;
}
void App::mapInput(bool left){
    if(left&&(mode==Mode::Normal||mode==Mode::Site||siteTool())){
        drag=Drag::Mini;minimapMove();return;
    }
    MapPick pick=pickMini(mouse);
    issueTarget(pick.point,pick.unit,pick.ore);
}
void App::issueTarget(P p,Id target,int mine){
    if(mode==Mode::Airdrop&&campaign){
        auto why=campaign->dropIssue(sim(),p);
        if(!why.empty()||p==World::invalid){message(why.empty()?L"请选择港区陆地":why,2);sound(Cue::Reject,.65f);return;}
        saveCampaign();
        if(campaign->request(sim(),p)){
            markers.push_back({p,cyan,wall});toastUntil=0;cancelMode();
        }
        return;
    }
    if(mode==Mode::Protocol){
        if(inputs().castProtocol(0,supportId,p)){
            markers.push_back({p,gold,wall});cancelMode();
        }else{
            message(sim().protocolIssue(0,supportId,p),2);sound(Cue::Reject,.65f);
        }
        return;
    }
    Act act=mode==Mode::Ground||(ctrl&&mode==Mode::Normal)?Act::Ground:mode==Mode::Advance?Act::Advance:mode==Mode::Patrol?Act::Patrol:mode==Mode::Crush?Act::Crush:
        mode==Mode::Landing?Act::Unload:mode==Mode::Engineering?Act::Engineer:
        mode==Mode::Salvo?Act::Salvo:Act::Move;
    if(!pointerCommand(p,act==Act::Patrol?0:target,act,mine))return;
    if(shift&&(engagesOnRoute(act)||act==Act::Crush)&&current()&&!building(current()->kind))chaining=true;
    else cancelMode();
}

std::wstring App::siteIssue(const Entity* e)const{
    if(!e||!e->alive||!building(e->kind)||!e->playerOwned())return L"请选择己方建筑";
    if(civic(e->kind))return L"无法对中立设施或临时堡垒使用";
    if(!e->ready())return L"请等待建筑完工";
    if(mode==Mode::Sell&&sim().legacy&&e->kind==K::Base)return L"旧版对局不能出售指挥部";
    if(mode==Mode::Repair&&!e->repair&&e->hp>=e->maxHealth())return L"建筑结构完好";
    return {};
}
void App::workOnSite(Id id){
    if(!siteTool()||spectator||popup())return;
    auto* site=sim().find(id);
    auto problem=siteIssue(site);
    if(!problem.empty()){message(problem,2);sound(Cue::Reject,.48f);return;}
    const bool sell=mode==Mode::Sell;
    const P at=site->p;
    // Go through the journal just like any other human action. No stored
    // target, no implicit operation on the previously selected building.
    if(!(sell?inputs().sell(id):inputs().repair(id))){
        message(L"建筑状态已改变",2);return;
    }
    if(sell)std::erase(selected,id);
    markers.push_back({at,sell?gold:good,wall});
    if(!shift)cancelMode();
}
std::vector<RadarAlert> App::radarAlerts()const{
    std::vector<RadarAlert> alerts;
    const auto& g=sim();
    if(spectator||g.drill)return alerts;
    // Work > 0 means the siren already fired. Never use a route or a
    // target order to predict a capture through fog. Mark only our site.
    for(const auto& e:g.entities){
        if(!e.alive||e.side!=1||e.kind!=K::Engineer||e.order.type!=Act::Engineer||
           e.work<=0||e.silenced())continue;
        const auto* b=g.find(e.order.target);
        if(!b||b->side||!b->ready()||b->gap(e.p)>2.25f)continue;
        auto it=std::find_if(alerts.begin(),alerts.end(),[&](const auto& a){return a.point==b->p;});
        float progress=bound(e.work/4.f,0.f,1.f);
        if(it==alerts.end())alerts.push_back({b->p,b->kind,0,progress});
        else it->progress=std::max(it->progress,progress);
    }
    std::stable_sort(alerts.begin(),alerts.end(),[](const auto& a,const auto& b){return a.progress>b.progress;});
    for(const auto& c:g.contacts)if(c.recent(g.clock)){
        if(std::none_of(alerts.begin(),alerts.end(),[&](const auto& a){return close(a.point,c.p,3.f);}))
            alerts.push_back({c.p,c.victim,g.clock-c.when});
    }
    return alerts;
}
void App::showContact(){
    auto alerts=radarAlerts();
    if(alerts.empty()){message(L"近期没有战斗警报");return;}
    if(!siteTool())cancelMode();
    contactIndex=wall-lastContact<1.45f?(contactIndex+1)%int(alerts.size()):0;
    lastContact=wall;
    const auto& a=alerts[contactIndex];
    setView(a.point,std::max(view.zoom,21.f));markers.push_back({a.point,danger,wall});
    if(!a.takeover())message(std::wstring(profile(a.victim).shortName)+(a.elapsed<5?L" 正在遇袭":L" 此前遇袭"),2);
}
}
