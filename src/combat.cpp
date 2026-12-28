#include "game.hpp"
#include "player_seats.hpp"
namespace forge {
void Tension::impact(float harm,int attacker,bool core,bool destroyed){
    // Recent actual damage, HQ emergency and side-weighted casualties drive musical intensity.
    heat=std::min(9.f,heat+harm*.009f+.36f);
    balance=bound(balance+(attacker?-1.f:1.f)*(harm*.003f+(destroyed?.7f:0.f)),-12.f,12.f);
    if(attacker&&core)baseAlarm=8;
}
void Tension::tick(float dt,bool contact,int winner){
    heat=std::max(0.f,heat-dt*.96f);
    balance*=std::exp(-dt*.109f);
    alert=contact?4.f:std::max(0.f,alert-dt);
    baseAlarm=std::max(0.f,baseAlarm-dt);hold-=dt;
    Mood goal=winner==0?Mood::Win:winner==1?Mood::Loss:
        baseAlarm>0?Mood::Pressure:heat>.28f?
        (balance< -2.4f?Mood::Pressure:balance>2.4f?Mood::Push:Mood::Battle):
        alert>0?Mood::Contact:Mood::Build;
    if(mood!=goal&&(winner!=-1||hold<=0||goal==Mood::Pressure||
        (int(goal)>=2&&int(mood)<2))){
        mood=goal;hold=goal==Mood::Build?0.f:3.7f;
    }
}
bool Game::travel(Entity& u,P dest,bool track){
    if(u.anchored||u.rooted>0)return false;
    if(dest==World::invalid)return true;
    if(flying(u.kind)){
        dest=arena.confine(dest,2.5f);
        P d=dest-u.p;float length=norm(d);
        if(length<.45f)return true;
        float heading=angle(d),diff=std::remainder(heading-u.yaw,2*pi);
        float rate=(u.kind==K::Bomber?2.75f:4.6f)*(u.wing()?1.2f:1.f);
        u.yaw=turn(u.yaw,heading,timeStep*rate);
        u.bank+=bound(diff,-1.f,1.f)*.096f;
        u.pitch+=u.kind==K::Gunship?-.019f:.007f;
        float speed=speedOf(u)*(u.kind==K::Interceptor&&u.skill>0?1.55f:u.kind==K::Mariner&&u.skill>0?1.4f:1.f);
        if(u.order.type==Act::Dive)speed*=1.60f;
        if(u.slowed>0)speed*=.58f;
        float step=std::min(length,timeStep*speed*bound(std::cos(diff)*1.07f,.09f,1.f));
        u.p=arena.confine(u.p+d*(step/length),2.5f);u.moving=true;u.step+=step;u.turret=u.yaw;
        if(!track&&length<2.f){u.stalled+=timeStep;if(u.stalled>1.05f)return true;}else u.stalled=0;
        return length-step<.32f;
    }
    auto& terrain=u.order.convoy&&u.kind==K::Scout?water:map(u.kind);
    bool replan=u.revision!=terrain.revision||u.path.empty()||u.routePower!=u.crushLevel();
    if(replan||u.reroute<=0){
        std::vector<Blocker> obstacles;
        if(u.id==expert.engineer&&expert.showing()){
            raidHazards(obstacles);
            // A newly spotted sentry may already cover the infiltrator. Give
            // the pathfinder a way out instead of isolating the starting cell.
            std::erase_if(obstacles,[&](auto& zone){return close(u.p,zone.p,zone.radius+1.5f);});
            if(!replan&&!u.path.empty())for(auto& zone:obstacles){
                P leg=u.path.front()-u.p,d=zone.p-u.p;
                float t=bound((leg.x*d.x+leg.z*d.z)/std::max(.001f,norm2(leg)),0.f,1.f);
                if(close(u.p+leg*t,zone.p,zone.radius-.1f)){replan=true;break;}
            }
        }
        if(track&&!close(u.pathGoal,dest,1.28f))replan=true;
        for(auto& v:entities){
            if(!v.alive||v.side==u.side||building(v.kind))continue;
            if(u.order.type==Act::Rush&&u.order.target==v.id)continue;
            if(u.canCrush(v)&&!(u.side&&difficulty>0&&v.volatileTroop()))continue;
            if((!amphibious(u.kind)&&layer(u)!=layer(v))||flying(v.kind)||(u.kind==K::Sub)!=(v.kind==K::Sub)||!hasIntel(u.side,v))continue;
            if(!humanControls(u.side)&&!close(u.p,v.p,u.spec().sight+1.5f))continue;
            float r=collider(u.kind)+collider(v.kind)+(!humanControls(u.side)&&v.volatileTroop()?1.35f:.31f);
            obstacles.push_back({v.p,r});
            if(!replan&&close(u.p,v.p,r+5.f)){
                P d=u.path.front()-u.p,q=v.p-u.p;
                float along=bound((q.x*d.x+q.z*d.z)/std::max(.001f,norm2(d)),0.f,1.f);
                if(along>0&&norm2(q-d*along)<r*r)replan=true;
            }
        }
        // Separation can push a unit clear of a corner. Release that shared turn
        // point as soon as the next segment is clear of both terrain and enemies.
        if(!replan&&u.path.size()>1&&close(u.p,u.path.front(),3.2f)){
            P aimPoint=u.path[1],ray=aimPoint-u.p;
            bool blocked=std::any_of(obstacles.begin(),obstacles.end(),[&](const Blocker& o){
                P delta=o.p-u.p;
                float t=bound((delta.x*ray.x+delta.z*ray.z)/std::max(.001f,norm2(ray)),0.f,1.f);
                return t>0&&norm2(delta-ray*t)<o.radius*o.radius;
            });
            if(!blocked&&terrain.line(u.p,aimPoint)){
                u.path.erase(u.path.begin());u.bestHop=1e6f;u.stalled=0;
            }
        }
        if(replan){
            u.path=terrain.routeAround(u.p,dest,obstacles);u.revision=terrain.revision;
            u.routePower=u.crushLevel();u.pathGoal=dest;u.bestHop=1e6f;u.stalled=0;
        }
        u.reroute=.35f+(u.id%6)*.03f;
    }
    if(u.path.empty())return true;
    auto reached=[&](){
        u.path.erase(u.path.begin());u.bestHop=1e6f;u.stalled=0;return u.path.empty();
    };
    P next=u.path.front();
    P d=next-u.p;float length=norm(d);
    // A final fire-position waypoint can be within a few hundredths of
    // maximum range. The usual 0.38 movement tolerance used to stop guns
    // outside firing range and dispatch the order without taking a shot.
    float near=u.path.size()>1?.081f:preciseGround&&u.order.type==Act::Ground?.055f:track?.34f:.38f;
    if(length<near)return reached();
    // Measure net progress over multiple frames, including pushes from friendly units.
    if(length<u.bestHop-.075f){u.stalled=0;u.bestHop=length;}
    else if((u.stalled+=timeStep)>1.15f){
        if(!track&&u.path.size()==1&&length<collider(u.kind)+1.48f)return reached();
        u.path.clear();u.reroute=0;return false;
    }
    float speed=speedOf(u);
    if(u.order.convoy&&u.id!=u.order.convoy)if(auto* leader=find(u.order.convoy);
        leader&&leader->order.convoy==u.order.convoy&&close(leader->order.dest,u.order.dest,20)){
        float offset=u.kind==K::Sub?6.f:u.kind==K::Lander?-5.f:u.kind==K::Scout?3.f:2.f;
        float drift=dist(u.p,dest)-dist(leader->p,dest)+offset;
        speed=std::min(speed,speedOf(*leader)*bound(1.f+drift*.12f,.08f,1.65f));
    }
    if(u.momentum>0)speed*=1.25f;
    if(u.order.type==Act::Rush)speed*=2.12f;
    if(u.stimulant>0||(u.redline()&&infantry(u.kind)))speed*=1.28f;
    if(u.kind==K::Scout&&u.wing()&&u.skill>0)speed*=1.35f;
    if(u.skill>0)speed*=u.kind==K::Tank?(u.wing()?1.45f:1.65f):u.kind==K::Hauler?.75f:u.kind==K::Siege?(u.wing()?1.25f:.65f):1.f;
    if(u.skill>0&&((u.kind==K::Cutter&&u.wing())||u.kind==K::Sub))speed*=1.6f;
    if(u.slowed>0)speed*=.58f;
    if(u.ratio()<.25f&&vehicle(u.kind))speed*=.78f;
    float turnSpeed=ship(u.kind)?(u.kind==K::Cruiser?1.9f:3.15f):infantry(u.kind)?12.f:u.kind==K::MCV?3.2f:5.6f;
    float to=angle(d);u.yaw=turn(u.yaw,to,timeStep*turnSpeed*(arena.large?1.32f:1.06f)*(u.wing()?1.2f:1.f));
    if(vehicle(u.kind)||ship(u.kind))speed*=bound(1.08f*std::cos(to-u.yaw),.13f,1.f);
    float step=std::min(length,timeStep*speed);
    P p=u.p+d*(step/length);
    if(terrain.pass(p)){u.p=p;u.moving=true;u.step+=step;}
    else{
        P anchor=terrain.nearest(u.p,3);
        if(anchor!=World::invalid)u.p+=unit(anchor-u.p)*std::min(step,dist(anchor,u.p));
        u.path.clear();u.reroute=0;
    }
    if(length<step+near&&terrain.pass(p))return reached();
    return false;
}
Id Game::acquire(Entity& u,float range){
    Id pick=0;float best=1e6f;
    for(auto& e:entities){
        if(!e.alive||e.side==u.side||!close(e.p,u.p,range+6))continue;
        // In the port operation non-armed facilities are prizes. Cover
        // the engineers on attack-move, keep explicit fire orders legal.
        if(e.commandGroup==Detachment::Occupation&&building(e.kind)&&!tower(e.kind))continue;
        if(!eligible(u,e))continue;
        if(u.kind==K::Sub&&!torpedoLine(u.p,e.p))continue;
        float d=e.gap(u.p);
        if(d>range||d<lowRange(u.kind))continue;
        if(!flying(u.kind)&&layer(u)!=layer(e)&&d>u.range()+(u.carrier<0?3.f:0.f))continue;
        float score=d+(building(e.kind)?(tower(e.kind)?.85f:e.kind==K::Wall?14.f:5.2f):e.kind==K::Hauler?2.35f:0);
        if((u.kind==K::Gun||u.kind==K::Bombard||u.kind==K::Barrage||u.kind==K::Carrier)&&building(e.kind))score-=5.f;
        if(u.kind==K::Marksman&&infantry(e.kind))score-=10.f;
        if(u.kind==K::Mariner&&e.spec().armor==Armor::Hull)score-=5.f;
        if((u.kind==K::Rocket||u.kind==K::Warden)&&vehicle(e.kind))score-=3.2f;
        if(u.kind==K::Mortar&&(infantry(e.kind)||building(e.kind)))score-=3;
        if(u.kind==K::Skyguard&&e.spec().armor==Armor::ArmoredAir)score-=4;
        if(u.kind==K::Scout&&infantry(e.kind))score-=2.6f;
        if((u.kind==K::Seeker||u.kind==K::Frigate)&&e.kind==K::Sub)score-=12;
        if((u.kind==K::Flak||u.kind==K::Cutter)&&flying(e.kind))score-=11;
        if(u.kind==K::Sam&&e.spec().armor==Armor::ArmoredAir)score-=5;
        if((u.kind==K::Cruiser||u.kind==K::Bomber)&&building(e.kind))score-=9;
        if(u.kind==K::Gunship&&vehicle(e.kind))score-=4;
        if(u.kind==K::Sub&&e.kind==K::Cruiser)score-=6;
        if(score<best){best=score;pick=e.id;}
    }
    // A neutral structure is only attacked on explicit orders. An enemy
    // garrison is a threat, while an occupied supply station can be retaken.
    for(const auto& h:houses)if(h.alive&&h.side>=0&&h.side!=u.side&&close(u.p,h.p,range+5)&&eligible(u,h)){
        float d=h.gap(u.p);
        if(d>=lowRange(u.kind)&&d<=range&&d+1<best){best=d+1;pick=h.id;}
    }
    return pick;
}
void Game::groundStep(Entity& u){
    if(u.silenced())return;
    P at=u.order.dest;
    float d=dist(u.p,at),minimum=lowRange(u.kind);
    // This order stores only a world coordinate. No target acquisition, fog
    // tracking, or steering towards units that leave the impact area.
    if(d>u.range()+.07f||d<minimum){
        if(building(u.kind)){dispatch(u);return;}
        P direction=d>.01f?unit(u.p-at):aim(u.yaw);
        float distance=d<minimum?minimum+1.5f:u.range()-.6f;
        P point=at+direction*distance;
        if(!flying(u.kind)){
            auto& world=map(u.kind);
            point=world.nearest(point,16,[&](P p){return dist(p,at)<minimum||!close(p,at,u.range());});
            if(point==World::invalid||!world.pass(point)){
                if(u.playerOwned())notify(L"附近没有可用的射击位置",2);
                dispatch(u);return;
            }
        }
        if(travel(u,point)&&!close(u.p,at,u.range()+.07f)){dispatch(u);return;}
        return;
    }
    u.path.clear();
    float to=angle(at-u.p);
    u.turret=turn(u.turret,to,timeStep*(infantry(u.kind)?14.f:6.1f));
    if(infantry(u.kind)||flying(u.kind))u.yaw=u.turret;
    if(std::cos(to-u.turret)>.95f&&u.shot<=0)fire(u,nullptr,at);
}
void Game::pointImpact(Id from,int side,P at,Hit ammo,int raw){
    auto strike=[&](Entity& v){
        if(!v.alive||v.side==side||flying(v.kind)||v.gap(at)>.20f||v.incoming(ammo,raw)<=0)return false;
        hit(v.id,from,side,ammo,raw);return true;
    };
    for(auto& v:entities)if(strike(v))return;
    if(auto* s=objectiveAt(at);s&&strike(*s))return;
    bool sea=offshore(at);
    effects.push_back({sea?Fx::Splash:Fx::Hit,at,at,clock,.31f,side,.58f,sea?-.23f:.10f,0,ammo});
}
void Game::mobileStep(Entity& u){
    auto& o=u.order;
    if(u.parading&&o.type==Act::Move){
        // Approach through the standard pathfinder, then walk the last
        // fraction of a tile precisely. They remain ordinary vulnerable troops.
        P delta=o.dest-u.p;float d=norm(delta);
        if(d>1.6f||!grid.line(u.p,o.dest)){travel(u,o.dest);return;}
        float step=std::min(d,timeStep*speedOf(u)*(u.slowed>0?.58f:1.f));
        u.yaw=turn(u.yaw,d>.08f?angle(delta):pi*.5f,timeStep*12);u.turret=u.yaw;
        if(d>.025f&&grid.pass(u.p+unit(delta)*step)){u.p+=unit(delta)*step;u.step+=step;u.moving=true;}
        return;
    }
    if(u.committing()||o.type==Act::BuildFort){specialStep(u);return;}
    if(!legacy&&o.type==Act::Ground&&o.memory>0){
        auto* seen=sighting(u.side,o.memory);
        if(!seen||seen->p!=o.dest){dispatch(u);return;}
        if(!seen->hidden){
            auto* target=find(seen->id);
            if(!target||!eligible(u,*target)){dispatch(u);return;}
            o=Order{Act::Attack,seen->p,seen->id};
        }
    }
    if(o.type==Act::Ground){groundStep(u);return;}
    if(o.type==Act::Garrison){enterHouse(u);return;}
    if(o.type==Act::Engineer){engineerStep(u);return;}
    if(o.type==Act::Board){embarkStep(u);return;}
    if(o.type==Act::Unload){unloadStep(u);return;}
    if(o.type==Act::Mine){gather(u);return;}
    if(support(u.kind)){service(u);if(maintainSupport(u))return;}
    if((o.type==Act::Idle||(o.type==Act::Hold&&u.skill<=0))&&!u.orders.empty())dispatch(u);
    if(o.type==Act::Salvo){
        if(u.silenced())return;
        float to=angle(o.dest-u.p);u.turret=turn(u.turret,to,.29f);
        if(std::cos(to-u.turret)>.97f&&u.shot<=0){
            P shift=salvoOffset(u.kind,u.burst,u.faction,o.dest-u.p,u.extraAtLaunch);
            fire(u,nullptr,o.dest+shift,true);
            if(--u.burst==0){u.shot=4.58f;dispatch(u);}else u.shot=u.kind==K::Barrage?.26f:u.kind==K::Carrier?.4f:.51f;
        }
        return;
    }
    if(o.type==Act::Attack&&o.target){
        // A hidden sale or destruction must not change a gunner's orders.
        // Consult the observer's last sighting before looking up a live target.
        if(!legacy&&indirectFire(u.kind)&&u.floorWeapon()!=Hit::None){
            auto* old=sighting(u.side,o.target);
            if(old&&old->hidden&&!canSee(u.side,old->p)){
                o=Order{Act::Ground,old->p};
                o.memory=old->id;u.target=0;
                groundStep(u);return;
            }
        }
        if(!find(o.target)){dispatch(u);return;}
    }
    if(o.type==Act::Crush){
        auto* t=find(o.target);
        if(o.target&&(!t||!u.canCrush(*t))){dispatch(u);return;}
        bool tracked=t&&hasIntel(u.side,*t);
        if(tracked)o.dest=t->p;
        bool done=travel(u,o.dest,tracked);
        if(tracked&&close(u.p,t->p,collider(u.kind)+collider(t->kind)+.1f))u.moving=true;
        else if(done||(!tracked&&t&&close(o.dest,u.p,1.8f)))dispatch(u);
        return;
    }
    bool moving=o.type==Act::Move;
    if(moving){
        bool done=travel(u,o.dest);
        if(done)dispatch(u);
        if((!vehicle(u.kind)&&!ship(u.kind)&&!u.redline())||u.kind==K::Gun||u.kind==K::Bombard||u.kind==K::Barrage||u.kind==K::Sub||u.spec().hit==Hit::None){u.turret=u.yaw;return;}
    }
    auto advance=[&]{
        if(!engagesOnRoute(o.type)||!travel(u,o.dest))return;
        // Rotate the completed leg to the back until the player adds a
        // different order. Then finish this lap and leave the circuit.
        if(o.type==Act::Patrol&&!u.orders.empty()&&std::all_of(u.orders.begin(),u.orders.end(),
            [](const Order& next){return next.type==Act::Patrol;}))u.orders.push_back(o);
        dispatch(u);
    };
    if(drill||u.spec().hit==Hit::None||u.silenced()){
        advance();
        return;
    }
    bool focus=o.type==Act::Attack;
    if(focus){
        Entity* t=find(o.target);
        if(!t){dispatch(u);return;}
        if(t->side==u.side||!u.canHit(*t)){dispatch(u);return;}
        if(!hasIntel(u.side,*t)){
            u.target=0;
            if(travel(u,destination(u.kind,o.dest)))dispatch(u);
            return;
        }
        u.target=o.target;o.dest=t->p;
    }else if(u.rethink<=0){
        float extra=engagesOnRoute(o.type)?3.4f:o.type==Act::Idle?1.3f:0;
        auto t=acquire(u,u.range()+extra);
        if(u.target!=t&&!moving){u.path.clear();u.reroute=0;}
        u.target=t;u.rethink=.18f+(u.id%6)*.024f;
    }
    auto* victim=find(u.target);
    if(victim&&eligible(u,*victim)){
        float d=victim->gap(u.p);
        if(d<lowRange(u.kind)){
            if(focus)travel(u,u.p+unit(u.p-victim->p)*4.6f,true);
            else u.target=0;
            return;
        }
        if(u.kind==K::Sub&&d<=u.range()+.07f&&!torpedoLine(u.p,victim->p)){
            if(focus)travel(u,victim->p,true);else u.target=0;
            return;
        }
        if(d<=u.range()+.07f){
            if(!moving)u.path.clear();
            float to=angle(victim->p-u.p);
            u.turret=turn(u.turret,to,timeStep*(infantry(u.kind)?14.f:6.1f));
            if(infantry(u.kind)||flying(u.kind)||u.kind==K::Sub)u.yaw=u.turret;
            if(std::cos(to-u.turret)>.93f&&u.shot<=0)fire(u,victim,victim->p);
            return;
        }
        if(!moving&&o.type!=Act::Hold&&!u.bracedHull()&&!(braced(u.kind)&&u.skill>0&&!u.redline())){
            // Approach the firing line, so a ranged unit need not plot a route through
            // the whole enemy formation just to move the last few metres.
            P firing=u.p+unit(victim->p-u.p)*(d-u.range()+1.25f);
            if(flying(u.kind)){travel(u,firing,true);return;}
            auto& terrain=map(u.kind);
            if(terrain.line(u.p,firing)){
                bool clear=true;
                for(auto& e:entities)if(e.alive&&e.side!=u.side&&!building(e.kind)&&!u.canCrush(e)
                        &&layer(e)==layer(u)&&hasIntel(u.side,e)&&close(firing,e.p,collider(u.kind)+collider(e.kind)+1.05f)){
                    clear=false;break;
                }
                if(clear){travel(u,firing,true);return;}
            }
            P goal=amphibious(u.kind)||layer(u)==layer(*victim)?victim->p:destination(u.kind,victim->p,33);
            if(goal==World::invalid||victim->gap(goal)>u.range()+.25f){
                if(focus)dispatch(u);
                else u.target=0;
            }else travel(u,goal,true);
            return;
        }
    }
    if(blindFire(u))return;
    advance();
    u.turret=turn(u.turret,u.yaw,timeStep*4.2f);
}
void Game::separation(){
    auto push=[&](Entity& e,P d){
        if(e.transform>0||e.servicing()||e.anchored||e.bracedHull())return;
        if(flying(e.kind)){e.p=arena.confine(e.p+d,2.5f);return;}
        auto& terrain=map(e.kind);
        if(terrain.pass(e.p+d))e.p+=d;
        else if(terrain.pass(e.p+P{d.x,0}))e.p.x+=d.x;
        else if(terrain.pass(e.p+P{0,d.z}))e.p.z+=d.z;
        if(amphibious(e.kind))e.seaborne=offshore(e.p);
    };
    for(std::size_t i=0;i<entities.size();i++){
        Entity& a=entities[i];if(!a.alive||building(a.kind))continue;
        for(auto j=i+1;j<entities.size();j++){
            Entity& b=entities[j];if(!a.alive||!b.alive||building(b.kind))continue;
            if(layer(a)!=layer(b)||(a.kind==K::Sub)!=(b.kind==K::Sub))continue;
            P delta=b.p-a.p;
            float r=collider(a.kind)+collider(b.kind)+.083f;
            if(norm2(delta)>r*r)continue;
            float d=norm(delta);
            auto squash=[&](Entity& mover,Entity& target){
                if(!mover.moving||!mover.canCrush(target))return false;
                bool ordered=mover.order.type==Act::Crush;
                P velocity=mover.p-mover.previous,offset=target.p-mover.p;
                if(!ordered&&velocity.x*offset.x+velocity.z*offset.z<-.001f&&d>r*.9f)return false;
                if(d<=r*.90f){
                    hit(target.id,mover.id,mover.side,Hit::Crush,20000);
                    mover.bump=.50f;
                    cue(Cue::Crush,mover.p);
                    sides[mover.side].crushed++;
                    if(mover.playerOwned())notify(std::wstring(L"碾压  ·  ")+target.spec().name,1,1.5f);
                }
                return true;
            };
            if(squash(a,b)||squash(b,a))continue;
            if(d<.001f){delta={.046f,.071f};d=norm(delta);}
            float weight=a.moving==b.moving?.5f:a.moving?.29f:.71f;
            // Friendly units yield to a reserved conveyor lane. Hostile blockers can
            // still interrupt the trip, as can large immovable deployed units.
            if(a.order.type==Act::Mine)weight=a.side==b.side?0:.15f;
            if(b.order.type==Act::Mine)weight=a.side==b.side?1:.85f;
            if(a.transform>0||a.servicing()||a.anchored||a.bracedHull())weight=0;
            if(b.transform>0||b.servicing()||b.anchored||b.bracedHull())weight=1;
            P fix=delta*((r-d)*.76f/d);
            push(a,fix*(-weight));push(b,fix*(1-weight));
        }
    }
}
void Game::fire(Entity& u,Entity* victim,P at,bool special){
    struct Barrel{float x,y,z;};
    static constexpr Barrel offsets[]={{.94f,1.15f,.14f},{.92f,1.4f,.307f},
        {1.22f,1.19f,.16f},{2.5f,1.44f,0},{2.33f,2.06f,0}};
    Barrel muzzle{};
    if(u.kind<=K::Gun)muzzle=offsets[ix(u.kind)];
    else switch(u.kind){
        case K::Marksman:muzzle={1.483f,1.17f,.145f};break;
        case K::Skyguard:muzzle=u.kneeling()?Barrel{.8974f,1.6666f,.369f}:Barrel{.8294f,1.9666f,.369f};break;
        case K::Mortar:u.work=.88f;muzzle={.884f,1.24f,.323f};break;
        case K::Sapper:muzzle=u.kneeling()?Barrel{.894f,.565f,.364f}:Barrel{.792f,1.114f,.156f};break;
        case K::Warden:muzzle=u.kneeling()?Barrel{1.194f,.938f,.183f}:Barrel{1.12f,1.182f,.183f};break;
        case K::Hero:
            muzzle=u.wing()?Barrel{1.368f,1.426f,.162f}:Barrel{1.657f,1.487f,.243f};
            if(u.kneeling()){muzzle.x+=.08f;muzzle.y-=.373f;}
            break;
        case K::Siege:muzzle={3.56f,2.23f,.419f};break;
        case K::Barrage:{
            int cell=special?6-u.burst:frame%6;
            muzzle={1.031f,2.425f,(.193f+.309f*(cell/2))*(cell%2?1.f:-1.f)};break;
        }
        case K::Carrier:muzzle={1.75f,1.55f,-.70f};break;
        case K::Mariner:muzzle={1.4f,.22f,1.25f};break;
        case K::Bastion:muzzle={3.18f,3.62f,.62f};break;
        case K::Citadel:muzzle={4.36f,5.27f,0};break;
        case K::Bombard:muzzle={4.02f,2.9f,0};break;
        case K::Turret:muzzle={1.762f,2.581f,.351f};break;
        case K::Flak:muzzle={1.798f,1.896f,.544f};break;
        case K::Sam:muzzle={1.273f,4.006f,.629f};break;
        case K::Cutter:muzzle={1,1.4f,.16f};break;
        case K::Frigate:muzzle={.72f,1.4f,.35f};break;
        case K::Cruiser:muzzle={2.18f,1.81f,.27f};break;
        case K::Sub:muzzle={2.32f,.43f,.21f};break;
        case K::Interceptor:muzzle={.22f,.25f,1.13f};break;
        case K::Gunship:muzzle={1.82f,.255f,0};break;
        case K::Bomber:muzzle={.13f,.035f,.28f};break;
        case K::Seeker:muzzle={.73f,.14f,1.41f};break;
        default:return;
    }
    if(u.kind==K::Tank&&u.alternate)muzzle=u.wing()?Barrel{1.22f,1.74f,.55f}:Barrel{1.82f,1.62f,0};
    if(infantry(u.kind)&&u.kind<=K::Marksman&&u.skill>0){muzzle.x+=.07f;muzzle.y-=.3f;}
    if(!infantry(u.kind)&&u.kind!=K::Carrier&&u.kind!=K::Barrage&&(frame%2))muzzle.z*=-1;
    float barrelYaw=u.kind==K::Carrier?u.yaw:u.turret;
    P startAt=u.p+aim(barrelYaw)*muzzle.x+aim(barrelYaw-pi/2)*muzzle.z;
    const auto& def=u.spec();auto h=victim?u.weapon(victim->spec().armor):special?def.hit:u.floorWeapon();
    int damage=u.payload(h,special);
    float distance=dist(startAt,at);
    float flight=.07f;
    const float radius=munitionRadius(u.kind,h);
    Cue sound=Cue::Burst;
    switch(h){
        case Hit::Rail:flight=.137f;sound=Cue::Shell;break;
        case Hit::Ion:flight=.093f;sound=Cue::Skill;break;
        case Hit::Arc:sound=Cue::Emp;break;
        case Hit::Precision:flight=.115f;sound=Cue::Shell;break;
        case Hit::Salvo:flight=.68f+distance*.021f;sound=Cue::Launch;break;
        case Hit::Drone:flight=1.05f+distance*.066f;sound=Cue::Fly;break;
        case Hit::Rifle:sound=Cue::Gun;break;
        case Hit::Auto:break;
        case Hit::Rocket:flight=.36f;sound=Cue::Rocket;break;
        case Hit::Cannon:flight=.16f;sound=Cue::Shell;break;
        case Hit::HE:flight=.84f+distance*.023f;sound=Cue::Shell;break;
        case Hit::Flak:flight=.1f+distance*.006f;break;
        case Hit::Missile:case Hit::ATGM:case Hit::AntiShip:
            flight=.18f+distance*.022f;sound=Cue::Launch;break;
        case Hit::Naval:flight=.68f+distance*.024f;sound=Cue::Shell;break;
        case Hit::Torpedo:
            flight=.19f+distance*.059f;sound=Cue::Torpedo;
            if(u.kind==K::Sub)u.exposed=5;
            else{
                P entry=at;
                // An aircraft may release over land. Find the start of the
                // last uninterrupted stretch of water along its attack run.
                for(int j=1;j<=16;j++){
                    P point=at+(startAt-at)*(j/16.f);
                    if(!water.onLand(point))break;
                    entry=point;
                }
                effects.push_back({Fx::Splash,entry,entry,clock,.52f,u.side,1.24f,0});
                startAt=entry;
            }
            break;
        case Hit::Depth:flight=.51f+distance*.025f;sound=Cue::Torpedo;break;
        case Hit::Bomb:
            if(u.flight!=Flight::Ready&&!(special&&u.flight==Flight::Dropping))return;
            // The first release spends the whole bay, even when a salvo is cancelled.
            if(u.flight==Flight::Ready){if(!u.rounds)return;--u.rounds;}
            if(special)u.flight=Flight::Dropping;
            else returnToBase(u);
            flight=.76f+distance*.019f;sound=Cue::Launch;break;
        default:return;
    }
    if(u.kind==K::Interceptor){
        if(!u.rounds||u.flight!=Flight::Ready)return;
        if(!--u.rounds)returnToBase(u);
    }
    float interval=u.interval()*(u.stars()>=2?.92f:1.f);
    if(u.skill>0&&(u.kind==K::Cutter||u.kind==K::Flak||u.kind==K::Interceptor))interval/=u.wing()?1.72f:1.15f;
    if(u.wing()&&u.skill>0&&u.kind==K::Gunship)interval/=1.7f;
    if(u.skill>0&&u.kind==K::Mariner)interval/=1.7f;
    if(u.redline()&&u.kind==K::Rifle)interval/=1.83f;
    if(u.stimulant>0)interval/=1.32f;
    if(u.momentum>0)interval*=.8f;
    if(u.skill>0&&u.wing()&&u.kind==K::Siege)interval/=1.5f;
    u.shot=std::max(u.shot,-.049f)+interval;
    u.lastFire=clock;
    float endY=victim?victim->altitude+victim->spec().height*.52f:.15f;
    if(h==Hit::Torpedo||h==Hit::Depth)endY=-.21f;
    if(h==Hit::Arc){
        if(victim)discharge(u,*victim,startAt,muzzle.y,damage);
        if(!u.side||shown(u))cue(sound,u.p,.5f);
        return;
    }
    // A false echo is a real, harmless track. It consumes the first
    // available point-defence burst. A second escort can still stop the
    // live round. The fighter carries just one decoy per rearmed sortie.
    if(victim&&u.wing()&&((u.kind==K::Frigate&&u.skill>0&&h==Hit::AntiShip)||
            (u.kind==K::Interceptor&&h==Hit::Missile&&u.rounds==u.roundLimit()-1))){
        P fake=startAt+aim(barrelYaw+pi/2)*.66f;
        effects.push_back({Fx::Fire,fake,at,clock,flight*.78f,u.side,.58f,u.altitude+muzzle.y+.33f,endY,h,victim->id});
        shots.push_back({u.id,victim->id,u.side,fake,at,clock,flight*.78f,h,0,0});
    }
    effects.push_back({Fx::Fire,startAt,at,clock,flight,u.side,1,u.altitude+muzzle.y,endY,h,victim?victim->id:0});
    if(h==Hit::Bomb&&!special&&u.extraBombs()){
        P across=aim(barrelYaw+pi/2);
        for(int i=0;i<u.extraBombs();i++){
            float sign=i?-1.f:1.f;
            P release=startAt+across*(.73f*sign);
            P dest=at+across*(u.extraBombs()==1?.92f:2.45f*sign);
            float lag=flight+.15f*(i+1);
            int raw=damage*(u.extraBombs()==1?57:42)/100;
            effects.push_back({Fx::Fire,release,dest,clock,lag,u.side,.78f,u.altitude+muzzle.y,endY,h});
            shots.push_back({u.id,0,u.side,release,dest,clock,lag,h,raw,radius});
        }
    }
    if(u.doubleShot()){
        P twin=twinGun(u.kind,u.faction)?startAt-aim(barrelYaw-pi/2)*(muzzle.z*2.f):startAt-aim(barrelYaw)*.33f;
        effects.push_back({Fx::Fire,twin,at,clock,flight+.055f,u.side,1,muzzle.y,endY,h,victim?victim->id:0});
        shots.push_back({u.id,victim?victim->id:0,u.side,twin,at,clock,flight+.055f,h,damage,0});
    }
    if(!u.side||shown(u))cue(sound,u.p,h==Hit::HE||h==Hit::Naval?1.12f:.87f);
    if(h==Hit::Rifle||h==Hit::Auto){
        if(victim){
            if(!u.wing()&&u.skill>0&&u.kind==K::Rifle&&!building(victim->kind))victim->slowed=1.7f;
            effects.push_back({Fx::Hit,at,startAt,clock,h==Hit::Auto?.25f:.19f,u.side,h==Hit::Auto?.49f:.36f,endY,u.altitude+muzzle.y,h});
            hit(victim->id,u.id,u.side,h,damage);
        }else pointImpact(u.id,u.side,at,h,damage);
    }else shots.push_back({u.id,victim?victim->id:0,u.side,startAt,at,clock,flight,h,damage,radius,special||u.skill>0});
}
void Game::neutralize(Shot& p,int defender){
    if(p.flight<=0)return;
    ++intercepted[defender];
    p.flight=0;
    auto trail=std::find_if(effects.begin(),effects.end(),[&](const Effect& f){
        return f.kind==Fx::Fire&&f.ammo==p.ammo&&f.a==p.start&&f.begin==p.time&&f.b==p.end;
    });
    if(trail!=effects.end())effects.erase(trail);
}
void Game::resolveShots(){
    for(auto& p:shots)if(p.flight>0&&(p.ammo==Hit::Drone||p.ammo==Hit::ATGM||p.ammo==Hit::Salvo||
          p.ammo==Hit::AntiShip||p.ammo==Hit::Missile||p.ammo==Hit::Torpedo)){
        const float t=bound((clock-p.time)/p.flight,0.f,1.f);
        if(t<.12f)continue;
        P where=p.start+(p.end-p.start)*t;
        // An armed magnetic mine can spend its charge on an inbound
        // guided anti-tank missile. It then no longer guards the road.
        if(p.ammo==Hit::ATGM&&!traps.empty()){
            auto mine=std::find_if(traps.begin(),traps.end(),[&](const FieldMine& m){
                return m.side!=p.side&&clock>=m.armed&&close(m.p,where,mineScreenRadius);
            });
            if(mine!=traps.end()){
                effects.push_back({Fx::Intercept,mine->p,where,clock,.4f,mine->side,1.f,.25f,1.8f});
                effects.push_back({Fx::Boom,where,where,clock,.5f,p.side,1.2f,1.8f});
                if(visible(where))cue(Cue::Burst,where,.55f);
                neutralize(p,mine->side);traps.erase(mine);continue;
            }
        }
        for(auto& gun:entities){
            if(gun.side==p.side||gun.interceptTimer>0||!gun.ready())continue;
            float reach=gun.interceptRange(p.ammo);
            if(!reach||!close(gun.p,where,reach)||(building(gun.kind)&&!account(gun).online())||
               (gun.kind==K::Interceptor&&!gun.rounds))continue;
            if(gun.kind==K::Interceptor&&!--gun.rounds)returnToBase(gun);
            gun.interceptTimer=gun.deckScreen()?3.8f:gun.guarding()?2.45f:2.75f;
            gun.shot=std::max(gun.shot,.32f);
            effects.push_back({Fx::Intercept,gun.p,where,clock,.34f,gun.side,1.f,gun.top()*.83f,4.f});
            effects.push_back({Fx::Boom,where,where,clock,.42f,p.side,1.23f,4.f});
            if(visible(where))cue(Cue::Burst,where,.57f);
            neutralize(p,gun.side);
            break;
        }
    }
    for(auto& p:shots)if(p.flight>0&&clock-p.time>=p.flight){
        if(!p.amount){
            effects.push_back({Fx::Intercept,p.start,p.end,clock,.17f,p.side,.4f,.2f,.4f});
            continue;
        }
        if(p.empowered&&p.ammo==Hit::Drone){
            if(auto* carrier=find(p.from);carrier&&!carrier->wing()){
                auto active=std::find_if(scans.begin(),scans.end(),[&](auto& s){return s.kind==K::Carrier&&s.source==p.from;});
                if(active==scans.end()){
                    scans.push_back({p.from,p.side,K::Carrier,p.end,clock,5});
                    effects.push_back({Fx::Scan,p.end,p.end,clock,5,p.side,blastRadius(K::Carrier)});
                    visibility();
                }
            }
        }
        if(p.radius>0)damageArea(p.from,p.side,p.end,p.ammo,p.amount,p.radius);
        else if(!p.victim)pointImpact(p.from,p.side,p.end,p.ammo,p.amount);
        else if(auto* t=find(p.victim);t&&t->side!=p.side){
            if(p.ammo==Hit::Torpedo&&!torpedoLine(p.start,t->p))continue;
            effects.push_back({Fx::Hit,t->p,p.start,clock,p.ammo==Hit::Precision?.34f:.49f,p.side,
                p.ammo==Hit::Cannon||p.ammo==Hit::ATGM?1.28f:p.ammo==Hit::Precision?.66f:1.03f,t->altitude+t->spec().height*.55f,0,p.ammo});
            if(p.ammo==Hit::Torpedo){
                effects.push_back({Fx::Splash,t->p,t->p,clock,.7f,p.side,2.3f,0});
                if(visible(t->p))cue(Cue::Depth,t->p);
            }
            auto* agent=find(p.from);
            if(p.empowered&&agent){
                if(p.ammo==Hit::Rocket){
                    if(!agent->wing()&&vehicle(t->kind))t->rooted=std::max(t->rooted,1.55f);
                    if(agent->wing())damageArea(p.from,p.side,t->p,Hit::Salvo,44,2.5f);
                }
                if(p.ammo==Hit::Precision&&!agent->wing())t->marked=4;
                if(agent->kind==K::Mariner&&!agent->wing()&&p.ammo==Hit::Torpedo)
                    t->disarmed=std::max(t->disarmed,2.6f);
            }
            hit(p.victim,p.from,p.side,p.ammo,p.amount);
            if(p.empowered&&agent&&agent->wing()&&p.ammo==Hit::Precision&&!t->alive)agent->shot=std::min(agent->shot,1.1f);
        }
    }
    std::erase_if(shots,[&](const Shot& p){return p.flight<=0||clock-p.time>=p.flight;});
    std::erase_if(effects,[](const Effect& f){return f.life<=0;});
}
bool Game::risksAllies(int side,P p,K launcher,Hit ammo,bool salvo,const Entity* gun)const{
    if(!friendlyFire(ammo))return false;
    const float radius=launcher==K::Mortar&&ammo==Hit::HE?4.25f:
        launcher==K::Interceptor&&ammo==Hit::Bomb?impactSize(AimKind::Dive):munitionRadius(launcher,ammo);
    int extra=gun?gun->extraBombs():0;
    for(int shot=(salvo?burstSize(launcher):1)+extra;shot>0;--shot){
        P centre=salvo?p+salvoOffset(launcher,shot,gun?gun->faction:factions[side],gun?p-gun->p:P{1,0},extra):p;
        if(!salvo&&shot>1&&gun)centre+=aim(angle(p-gun->p)+pi/2)*(extra==1?.92f:shot==2?2.45f:-2.45f);
        auto inDanger=[&](const Entity& u){
            return u.alive&&u.side==side&&damageTable[int(ammo)][int(u.spec().armor)]>0&&u.gap(centre)<=radius;
        };
        if(std::any_of(entities.begin(),entities.end(),inDanger)||
           std::any_of(houses.begin(),houses.end(),inDanger)||
           std::any_of(relays.begin(),relays.end(),inDanger))return true;
    }
    return false;
}
void Game::damageArea(Id from,int side,P p,Hit ammo,int raw,float radius){
    bool wet=arena.shore(p)<0;
    effects.push_back({wet?Fx::Splash:Fx::Boom,p,p,clock,wet?1.05f:.89f,side,radius*.8f,wet?-.1f:.38f,0,ammo});
    if(!wet&&radius>1.3f)effects.push_back({Fx::Scorch,p,p,clock,7.5f,side,radius*.73f,0,0,ammo});
    if(visible(p))cue(wet?Cue::Depth:Cue::Blast,p,.76f);
    auto splash=[&](Entity& t){
        if(!t.alive||(t.side==side&&!friendlyFire(ammo)))return;
        float d=t.gap(p);
        if(d>radius)return;
        float scale=d<.55f?1.f:std::max(.23f,1-d/(radius*1.28f));
        if(t.side==side)scale*=.5f;
        applyHit(t,from,side,ammo,raw,scale);
    };
    for(auto& t:entities)splash(t);
    for(auto* group:{&houses,&relays})for(auto& s:*group)splash(s);
}
void Game::deactivate(Entity& t,bool sold,bool alliedLoss){
    if(audit)audit->push_back({frame,t.side,sold?"remove":"destroy",t.id,t.kind,t.p});
    if(civic(t.kind)){destroyObjective(t);return;}
    if(!t.side&&impossible()&&hasIntel(1,t))
        std::erase_if(expert.observed,[&](auto& s){return s.id==t.id;});
    if(!sold&&!alliedLoss)protocolLoss(t);
    t.alive=false;t.hp=0;
    if(!t.passengers.empty()){
        int lost=int(t.passengers.size());
        for(Id id:t.passengers){
            auto& u=entities[std::size_t(id-1)];
            if(!sold&&!alliedLoss)protocolLoss(u);
            if(audit)audit->push_back({frame,u.side,"destroy",u.id,u.kind,t.p});
            u.hp=0;u.carrier=0;u.alive=false;
        }
        account(t).losses+=lost;
        if(!alliedLoss)sides[1-t.side].kills+=lost;
        if(t.playerOwned()&&!t.courier())notify(std::wstring(t.spec().name)+L"  遭摧毁，载员阵亡",2,4);
        t.passengers.clear();t.occupied=0;
    }
    // Only buildings occupy the permanent terrain. A soldier's death must not
    // invalidate every other unit's route in the middle of a large battle.
    if(building(t.kind)||t.anchored)dirty=true;
    else rosterChanged=true;
    if(sold)return;
    if(infantry(t.kind))fallen.push_back({t.p,t.yaw,t.side,t.wing(),t.kind==K::Hero,t.seaborne,t.id%2,frame+60});
    if(t.side&&expert.showing()){
        if(t.parading)++expert.paradeLosses;
        if(t.id==expert.engineer&&expert.prize){
            // Only our own casualty and its last assignment are known.
            expert.ambushes.push_back({expert.prize,t.p,clock+32.f});
            expert.prize=expert.engineer=0;
            expert.nextCapture=clock+2.f;
        }
    }
    const bool structure=building(t.kind);
    float r=structure?t.spec().width*.76f:collider(t.kind)*1.37f;
    effects.push_back({Fx::Boom,t.p,t.p,clock,structure?1.65f:1.03f,t.side,r,t.altitude+(structure?1.3f:.55f)});
    if(!atSea(t)&&!flying(t.kind)&&!infantry(t.kind)&&r>1.f)effects.push_back({Fx::Scorch,t.p,t.p,clock,8.f,t.side,r,0});
    if(atSea(t))effects.push_back({Fx::Splash,t.p,t.p,clock,1.15f,t.side,r*1.27f,-.17f});
    if(visible(t.p))cue(Cue::Blast,t.p,structure?1.f:infantry(t.kind)?.34f:.69f);
    if(t.kind==K::Hero){
        if(!t.side||visible(t.p))notify(std::wstring(t.side?L"击败敌方英雄  ·  ":L"英雄阵亡，可重新训练  ·  ")+t.spec().shortName,t.side?1:2,5);
    }else if(t.playerOwned()&&(structure||t.kind==K::MCV||t.kind==K::Hauler)){
        notify(std::wstring(t.spec().name)+L"  被摧毁",2,4);
    }
}
void Game::hit(Id victim,Id from,int side,Hit ammo,int raw,float scale){
    Entity* p=find(victim);if(!p||p->side==side)return;
    applyHit(*p,from,side,ammo,raw,scale);
}
void Game::applyHit(Entity& t,Id from,int side,Hit ammo,int raw,float scale){
    if(ammo==Hit::Crush){
        const auto* mover=find(from);
        if(!mover||mover->side!=side||!mover->canCrush(t))return;
    }
    int amount=t.incoming(ammo,raw,scale);
    if(amount<=0)return;
    float dealt=std::min(t.hp,float(amount));
    if(t.playerOwned()&&building(t.kind)&&clock-t.lastHit>9){
        notify(std::wstring(L"警报  ·  ")+t.spec().name+L" 遭到攻击",2,4);
        cue(Cue::Siren,t.p);
    }
    if(t.kind==K::Sub)t.exposed=std::max(t.exposed,1.25f);
    t.lastHit=clock;t.hp-=amount;
    // A shell can wreck the port, but an engineer must secure the command post.
    if(t.portHQ()&&t.hp<1.f)t.hp=1.f;
    if(t.playerOwned()){
        // Remember our impact position, never the hidden attacker's position.
        int n=0;
        while(n+1<int(contacts.size())&&contacts[n].recent(clock)&&!close(contacts[n].p,t.p,16.f))++n;
        for(int i=n;i>0;--i)contacts[i]=contacts[i-1];
        contacts[0]={t.p,t.kind,clock};
    }
    bool dead=t.hp<=0;
    tension.impact(dealt,side==t.side?1-side:side,command(t.kind),dead);
    if(dead&&t.side>=0&&t.side!=side&&from>0&&from<=int(entities.size())){
        // A projectile may land after its gunner has entered a building or a transport.
        auto& shooter=entities[from-1];
        if(shooter.side==side&&(shooter.alive||shooter.carrier)&&shooter.promotes()){
            int value=t.bounty();
            // A destroyed ferry kills its passengers. Occupants of a collapsing house escape.
            if(transport(t.kind))for(Id id:t.passengers)value+=entities[id-1].bounty();
            int level=shooter.stars();
            shooter.killValue+=value;
            if(shooter.stars()>level){
                P where=shooter.p;
                float height=shooter.top();
                if(auto* host=find(shooter.carrier)){where=host->p;height=host->top();}
                effects.push_back({Fx::Promotion,where,where,clock,1.46f,side,1,height,0,Hit::None,shooter.stars()});
                if(!side)cue(Cue::Rank,where);
            }
            if(militaryUnit(t.kind)&&!t.reinforcement&&shooter.modified(ProtocolId::Pursuit)){
                shooter.momentum=6;shooter.shot=std::min(shooter.shot,.4f);
            }
        }
    }
    if(dead){
        if(!civic(t.kind)){
            if(t.side!=side){
                if(arena.north&&from>0&&from<=int(entities.size())&&entities[from-1].side==side)++account(entities[from-1]).kills;
                else ++sides[side].kills;
            }
            account(t).losses++;
        }
        deactivate(t,false,t.side==side);
        if(t.drum()){
            // Mark the source destroyed before tracing the blast. A second
            // drum can ignite its neighbours, but never this one again.
            effects.push_back({Fx::Boom,t.p,t.p,clock,1.12f,side,fuelRadius*.87f,.85f,0,Hit::HE});
            effects.push_back({Fx::Scorch,t.p,t.p,clock,21.f,side,fuelRadius*.69f,0,0,Hit::HE});
            if(visible(t.p))cue(Cue::Blast,t.p,1.f);
            auto burn=[&](Entity& v){
                if(!v.alive||flying(v.kind))return;
                float strength=fuelFalloff(v.gap(t.p));
                if(strength<=0)return;
                // Burning fuel is an environmental hazard to both sides.
                applyHit(v,from,side,Hit::HE,fuelDamage,strength);
            };
            for(auto& v:entities)burn(v);
            for(auto& v:relays)burn(v);
            for(auto& v:houses)burn(v);
        }
        if(ammo==Hit::Crush&&t.volatileTroop())impactCharge(t,t.p,true);
    }
}
}
