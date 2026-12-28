#include "game.hpp"
#include "player_seats.hpp"

namespace forge {
std::wstring Game::relayIssue(const Entity& u)const{
    if(u.anchored)return {};
    if(u.kind!=K::Hauler||u.silenced())return L"矿车通信受阻";
    P p=snapped(u.p);
    if(blocksHaulRoute(p,4.5f,4.5f)&&u.order.type!=Act::Mine)return L"请在矿车通道外展开信标";
    auto& layerMap=offshore(p)?water:grid;
    for(int x=-2;x<=2;++x)for(int z=-2;z<=2;++z)
        if(!layerMap.pass(p+P{float(x),float(z)}))return L"请开到平坦的陆地或开阔水面";
    for(auto& e:entities)if(e.id!=u.id&&e.alive&&!building(e.kind)&&!flying(e.kind))
        if(rectDistance(e.p-p,4.5f,4.5f)<collider(e.kind)+.08f)return L"展开支架的空间被占用";
    return {};
}
void Game::packRelay(Entity& u){
    if(!u.anchored)return;
    u.anchored=false;u.path.clear();u.reroute=0;u.revision=-1;dirty=true;
    refresh();visibility();
}
bool Game::relaySkill(Entity& u){
    if(u.anchored){
        packRelay(u);
        if(u.playerOwned())notify(u.order.type==Act::Mine?L"信标收回，恢复原采矿路线":L"信标收回，矿车就绪",1);
    }else{
        if(auto why=relayIssue(u);!why.empty()){
            if(u.playerOwned()){notify(why,2);cue(Cue::Reject);}return false;
        }
        // Pause the mining leg in place. Keep both the load and the refinery
        // reservation, but never use a truck as a producer or victory core.
        if(u.order.type!=Act::Mine){u.orders.clear();stop(u);}
        u.anchored=true;u.moving=false;u.p=u.previous=snapped(u.p);u.seaborne=offshore(u.p);
        u.yaw=u.turret=0;u.path.clear();u.harvest=0;
        if(u.cooldown<=0){u.skill=skillSeconds[ix(K::Hauler)];u.cooldown=cooldowns[ix(K::Hauler)];}
        dirty=true;refresh();visibility();
        if(u.playerOwned())notify(L"施工信标已展开，使用指挥部的预制建筑",1);
    }
    effects.push_back({Fx::Deploy,u.p,u.p,clock,1.2f,u.side,3.5f});
    if(u.playerOwned())cue(Cue::Motor,u.p);
    started=true;return true;
}

const Entity* Game::contactAt(const Entity& u,P point,Id clicked)const{
    auto legal=[&](const Entity& t){
        return t.alive&&t.side==1-u.side&&!flying(t.kind)&&t.kind!=K::Sub&&
            (u.kind==K::Interceptor||!atSea(t))&&hasIntel(u.side,t);
    };
    if(clicked){const Entity* t=find(clicked);return t&&legal(*t)?t:nullptr;}
    const Entity* closest=nullptr;float best=.6f;
    auto consider=[&](const Entity& t){
        if(!legal(t))return;
        float d=t.gap(point);
        if(d<best){best=d;closest=&t;}
    };
    for(auto& e:entities)consider(e);
    for(auto* sites:{&relays,&houses})for(auto& e:*sites)consider(e);
    return closest;
}
std::wstring Game::skillIssue(const Entity& u,P target,Id aimed)const{
    auto key=u.aimKind();
    if(key==AimKind::None||!arena.inside(target))return L"请选择战场内目标";
    if(u.silenced())return L"通信受阻";
    if(key==AimKind::Fort){
        P p=snapped(target);
        if(blocksHaulRoute(p,fortRule.width,fortRule.depth))return L"工事不能占用矿车通道";
        if(!blitz&&sides[u.side].cash<fortPrice)return L"建堡资金不足";
        if(!close(u.p,p,fortReach))return L"请靠近工事位置";
        if(humanControls(u.side)&&!(u.side?canSee(u.side,p):visible(p)))return L"需要己方视野";
        for(int x=-2;x<=2;++x)for(int z=-2;z<=2;++z)
            if(!grid.pass(p+P{float(x),float(z)}))return L"工事需要平整的陆地";
        for(auto& v:entities)if(v.alive&&v.id!=u.id&&!flying(v.kind)){
            if(v.order.type==Act::BuildFort&&v.id<u.id&&close(v.order.dest,p,5))return L"此处正在施工";
            if(!building(v.kind)&&rectDistance(v.p-p,fortRule.width,fortRule.depth)<collider(v.kind)+.1f)
                return L"请避开其他部队";
        }
        return {};
    }
    if(key==AimKind::Flare)return close(u.p,target,flareReach)?L"":L"超出照明弹射程";
    auto* t=contactAt(u,target,aimed);
    if(!t)return key==AimKind::Rush?L"请选择可见的敌方陆地目标":L"请选择敌方地面或水面目标";
    if(key==AimKind::Rush&&grid.separateIslands(u.p,t->p))return L"冲锋不能渡海";
    if(t->gap(u.p)>skillReach(key))return L"超出突击距离";
    if(key==AimKind::Dive&&(!u.rounds||u.flight!=Flight::Ready))return L"先返航补给";
    return {};
}

bool Game::targetedSkill(Entity& u,P point,Id clicked){
    if(auto why=skillIssue(u,point,clicked);!why.empty()){
        if(u.playerOwned()){notify(why,2);cue(Cue::Reject);}return false;
    }
    auto key=u.aimKind();
    if(key==AimKind::Flare){
        scans.push_back({u.id,u.side,u.kind,point,clock,10});
        effects.push_back({Fx::Signal,u.p,point,clock,10,u.side,blastRadius(K::Scout)});
        u.turret=angle(point-u.p);
        u.cooldown=cooldownFor(u.kind,u.faction);visibility();
        if(u.playerOwned())notify(L"照明弹升空，区域视野已共享",1);
    }else if(key==AimKind::Fort){
        u.orders.clear();assign(u,{Act::BuildFort,snapped(point)});
        if(u.playerOwned())notify(L"正在布设野战堡，完工时扣费",1);
    }else{
        auto* t=contactAt(u,point,clicked);
        if(!t)return false;
        u.orders.clear();assign(u,{key==AimKind::Dive?Act::Dive:Act::Rush,t->p,t->id});
        u.chargeUntil=clock+(key==AimKind::Dive?8.f:12.f);
        if(u.playerOwned())notify(key==AimKind::Dive?L"已锁定俯冲目标，撞击将损失战机":L"突击兵正在冲锋，注意友军",2);
    }
    started=true;
    if(!u.side||shown(u))cue(key==AimKind::Dive?Cue::Fly:Cue::Skill,u.p);
    return true;
}

void Game::impactCharge(Entity& u,P point,bool crushed){
    bool plane=u.kind==K::Interceptor;
    float radius=impactSize(plane?AimKind::Dive:AimKind::Rush);
    int power=plane?510+u.rounds*58:420;
    if(!crushed){
        if(!u.alive)return;
        ++sides[u.side].losses;deactivate(u,false,true);
    }
    effects.push_back({Fx::Impact,point,point,clock,.92f,u.side,radius});
    damageArea(u.id,u.side,point,plane?Hit::Bomb:Hit::Salvo,power,radius);
}
void Game::specialStep(Entity& u){
    if(u.order.type==Act::BuildFort){
        P p=u.order.dest;
        if(auto error=skillIssue(u,p);!error.empty()){
            if(u.playerOwned())notify(L"野战堡取消，未扣款  ·  "+error,2);dispatch(u);return;
        }
        if(!close(u.p,p,3.5f)){
            if(travel(u,p)&&!close(u.p,p,3.5f))dispatch(u);
            return;
        }
        u.yaw=u.turret=angle(p-u.p);
        u.channel+=timeStep;
        if(u.channel+.0001f<fortWork)return;
        auto& eco=sides[u.side];if(!blitz){eco.cash-=fortPrice;eco.spent+=fortPrice;}
        Id id=-int(relays.size()+houses.size()+1);
        auto& h=houses.emplace_back(K::House,id,p);
        h.fieldFort=true;h.hp=float(fortRule.hp);h.expires=clock+fortSeconds;
        u.cooldown=cooldownFor(u.kind,u.faction);
        u.order={Act::Garrison,p,id};enterHouse(u);
        dirty=true;
        effects.push_back({Fx::Deploy,p,p,clock,1.3f,u.side,3.2f});
        if(u.playerOwned()){cue(Cue::Place,p);notify(L"野战堡就绪，施工步兵已进驻",1);}
        return;
    }
    auto* t=find(u.order.target);
    bool dive=u.order.type==Act::Dive;
    if(!t||t->side!=1-u.side||clock>=u.chargeUntil||!hasIntel(u.side,*t)||u.silenced()||
       (!dive&&atSea(*t))||(dive&&!u.rounds)){
        if(u.playerOwned())notify(L"突击中止，目标丢失或武器受阻");
        dispatch(u);return;
    }
    float d=t->gap(u.p);
    u.order.dest=t->p;
    if(dive){
        u.altitude=std::min(cruiseHeight(u.kind),.30f+d*.57f);
        u.pitch=-.54f*bound(1-d/12.f,0.f,1.f);
    }
    if(d<=(dive?.55f:1.28f)){
        P impact=u.p;
        if(!building(t->kind))impact=t->p;
        impactCharge(u,impact,false);
    }else if(travel(u,t->p,true)&&t->gap(u.p)>(dive?.55f:1.28f)){
        if(u.playerOwned())notify(L"突击路线被截断");dispatch(u);
    }
}
bool Game::specialActivation(Entity& u){
    if(u.kind==K::Sub&&u.wing()){
        Entity* best=nullptr;
        for(auto& t:entities)if(t.ready()&&t.side!=u.side&&atSea(t)&&t.kind!=K::Sub&&
              t.gap(u.p)<=u.range()+3&&eligible(u,t)&&torpedoLine(u.p,t.p)&&
              (!best||t.spec().cost>best->spec().cost))best=&t;
        if(!best)return false;
        u.turret=u.yaw=angle(best->p-u.p);
        fire(u,best,best->p,true);fire(u,best,best->p,true);
        u.exposed=9;u.shot=4.7f;u.cooldown=cooldownFor(u.kind,u.faction);
        effects.push_back({Fx::Sonar,u.p,u.p,clock,1.1f,u.side,5});
        return true;
    }
    if(u.kind==K::Gunship&&!u.wing()){
        for(auto& p:shots)if(p.flight>0&&p.side!=u.side&&p.ammo==Hit::Missile){
            const Entity* t=find(p.victim);if(!t||!close(t->p,u.p,8))continue;
            effects.push_back({Fx::Intercept,u.p,t->p,clock,.5f,u.side,1,u.altitude,t->top()});
            neutralize(p,u.side);
        }
    }
    if(u.kind==K::Seeker&&u.wing()){
        for(auto& e:entities)if(e.alive&&e.side!=u.side&&close(e.p,u.p,16)&&
            (ship(e.kind)||tower(e.kind)||vehicle(e.kind)||flying(e.kind))){
            e.marked=8;e.disarmed=std::max(e.disarmed,2.5f);
            if(e.kind==K::Sub)e.exposed=8;
        }
        u.marked=6;u.cooldown=cooldownFor(u.kind,u.faction);
        effects.push_back({Fx::Emp,u.p,u.p,clock,1.2f,u.side,16,u.altitude});
        cue(Cue::Emp,u.p);visibility();return true;
    }
    return false;
}
void Game::doctrineStep(){
    for(auto& h:houses)if(h.alive&&h.fieldFort&&clock>=h.expires){
        evacuate(h,true);h.alive=false;h.side=-1;dirty=true;
        effects.push_back({Fx::Deploy,h.p,h.p,clock,.7f,0,2.5f});
        if(visible(h.p))notify(L"野战堡已收拆，驻军撤离");
    }
    for(auto& u:entities)if(u.alive&&u.bracedHull()){
        for(auto& ally:entities)if(ally.alive&&ally.side==u.side&&
                (vehicle(ally.kind)||infantry(ally.kind))&&close(ally.p,u.p,shieldReach))
            ally.shield=std::max(ally.shield,.18f);
    }
}
}
