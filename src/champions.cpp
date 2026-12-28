#include "game.hpp"

namespace forge {
std::wstring Game::dashIssue(const Entity& u,P p)const{
    if(!wingHero(u.kind,u.faction))return L"只有流萤可以突袭";
    if(!arena.inside(p)||close(u.p,p,minSkillRange(K::Hero)-.0001f)||!close(u.p,p,maxSkillRange(K::Hero)))
        return L"请选择突进圈内的有效落点";
    if(mist&&(u.side?opponentFog:fog)[World::id(p)]!=2)return L"突袭落点需要当前视野";
    if(!littoral.pass(p))return L"流萤需要可通行的陆地或水面";
    for(auto& t:entities)if(t.alive&&t.id!=u.id&&!flying(t.kind)&&t.gap(p)<collider(K::Hero)+.12f)
        return L"落点被占用，试试敌人身后";
    return {};
}

bool Game::heroSkill(Entity& u,P target){
    if(u.wing()){
        auto issue=dashIssue(u,target);
        if(!issue.empty()){
            if(!u.side){notify(issue,2);cue(Cue::Reject);}
            return false;
        }
        P from=u.p,ray=target-from;
        stop(u);u.orders.clear();
        u.yaw=u.turret=angle(ray);
        u.p=u.previous=target;u.seaborne=offshore(target);u.moving=false;u.work=.48f;
        effects.push_back({Fx::Dash,from,target,clock,.68f,u.side,dashWidth});
        bool shattered=false;
        for(auto& t:entities)if(t.alive&&t.side!=u.side&&plane(t.kind)==Layer::Ground){
            P d=t.p-from;
            float along=bound((d.x*ray.x+d.z*ray.z)/norm2(ray),0.f,1.f);
            if(t.gap(from+ray*along)>dashWidth)continue;
            // Only units crossed by the dash lose a barrier. A second
            // unbroken generator can re-cover survivors on the next tick.
            if(t.shield>0||(t.kind==K::Siege&&!t.wing()&&t.skill>0)){
                if(t.kind==K::Siege&&!t.wing())t.skill=0;
                t.shield=0;shattered=true;
                effects.push_back({Fx::Emp,t.p,t.p,clock,.5f,u.side,2.8f,1.1f});
            }
            // Mark after impact. The initial slash does not amplify itself.
            hit(t.id,u.id,u.side,Hit::Ion,heroSlash);
            if(t.alive)t.marked=std::max(t.marked,5.f);
            effects.push_back({Fx::Hit,t.p,t.p,clock,.38f,u.side,1.3f,t.top()*.55f});
        }
        if(shattered&&(!u.side||shown(u)))notify(u.side?L"敌方突袭切断了护盾":L"折光突袭  ·  护盾已破",u.side?2:1);
        visibility();
        if(!u.side||shown(u)||visible(from))cue(Cue::Beam,from,.72f);
    }else{
        effects.push_back({Fx::Bulwark,u.p,u.p,clock,1.02f,u.side,heroRadius});
        for(auto& t:entities)if(t.alive&&plane(t.kind)==Layer::Ground){
            if(t.side==u.side){
                if(!building(t.kind)&&close(t.p,u.p,heroRadius))t.shield=std::max(t.shield,6.f);
            }else if(t.gap(u.p)<=heroRadius){
                hit(t.id,u.id,u.side,Hit::Rail,heroShock);
                if(t.alive&&!building(t.kind))t.slowed=std::max(t.slowed,3.f);
            }
        }
        if(!u.side||shown(u))cue(Cue::Shock,u.p,.76f);
    }
    u.skill=skillSeconds[ix(K::Hero)];u.cooldown=cooldownFor(K::Hero,u.faction);
    started=true;
    return true;
}

void Game::heroAI(Entity& u){
    if(u.cooldown>0||u.silenced())return;
    if(!u.wing()){
        int underFire=0;
        for(auto& t:entities)if(t.alive&&plane(t.kind)==Layer::Ground&&t.gap(u.p)<=heroRadius){
            if(t.side!=u.side&&hasIntel(u.side,t)){use(u.id);return;}
            if(t.side==u.side&&!building(t.kind)&&clock-t.lastHit<1.7f)++underFire;
        }
        if(underFire>=2||(clock-u.lastHit<1.5f&&u.ratio()<.75f))use(u.id);
        return;
    }
    // Seek a clear landing behind a visible opponent. Favour a pass through
    // several enemies, and a retreat towards friendly lines on low health.
    float best=-1.e5f;
    P choice=World::invalid;
    auto* home=first(u.side,K::Base);
    for(auto& v:entities)if(v.alive&&v.side!=u.side&&!building(v.kind)&&plane(v.kind)==Layer::Ground&&
                            close(v.p,u.p,10.4f)&&hasIntel(u.side,v)){
        P ray=unit(v.p-u.p);
        for(float delta:{0.f,1.75f,-1.75f}){
            P p=v.p+ray*(collider(v.kind)+1.26f)+P{-ray.z,ray.x}*delta;
            if(!dashIssue(u,p).empty())continue;
            float score=v.kind==K::Hero?5.f:0.f;
            if(home&&u.ratio()<.35f)score+=dist(u.p,home->p)-dist(p,home->p);
            P segment=p-u.p;
            for(auto& t:entities)if(t.alive&&t.side!=u.side&&plane(t.kind)==Layer::Ground&&
                                  close(t.p,u.p,16.f)&&hasIntel(u.side,t)){
                P d=t.p-u.p;
                float a=bound((d.x*segment.x+d.z*segment.z)/norm2(segment),0.f,1.f);
                if(t.gap(u.p+segment*a)<=dashWidth)score+=t.bracedHull()?7.f:t.shield>0?4.f:2.f;
                if(t.kind==K::Turret&&t.gap(p)<t.range())score-=2;
            }
            if(score>best){best=score;choice=p;}
        }
    }
    if(choice!=World::invalid)use(u.id,choice);
}
}
