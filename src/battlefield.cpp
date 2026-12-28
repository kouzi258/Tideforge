#include "app.hpp"
#include "facility_ui.hpp"
#include "tactics.hpp"
#include <format>
#include "trajectory.hpp"
namespace forge {
void App::addObject(K k,int side,P p,float yaw,float turret,int stance,Mat material,float flash,float scale,float heightScale,float baseY,int skin){
    if(skin<0)skin=livery(side);
    art::V at{p.x,baseY,p.z},size{scale,heightScale*scale,scale};
    if(building(k)&&!afloat(k)&&material==Mat::Solid&&page!=Page::Models){
        auto& r=profile(k);
        if(page==Page::Match&&sim().offshore(p)){
            float edge=k==K::Wall?.03f:.8f;
            figures.push_back({Art::platform+skin,at,0,{(r.width+edge)*scale/6,1,(r.depth+edge)*scale/6}});
        }else if(k!=K::Wall)figures.push_back({Art::slab,at,0,{(r.width+.72f)*scale,1,(r.depth+.72f)*scale},Mat::Pad});
    }
    figures.push_back({k==K::Wall?Art::wallMesh(skin,stance):Art::part(k,skin,stance),at,yaw,size,material,flash});
    if(Art::head(k))figures.push_back({Art::part(k,skin,5),at,turret,size,material,flash});
}
void App::collect(){
    figures.clear();particles.items.clear();battleCaptions.clear();
    if(page==Page::Models&&missionModel>=0){collectCampaign();return;}
    if(page==Page::Models){
        float diameter=std::max({profile(model).width,profile(model).depth,profile(model).height});
        float size=5.3f/diameter;
        figures.push_back({Art::studio,{0,0,0},spin*.2f});
        int stance=infantry(model)&&pose?3:transport(model)&&pose?4:0;
        float spinHead=model==K::Gunship?wall*13.3f:turntable(model)?wall*(model==K::Sentinel?1.72f:.64f):pose?.68f:0;
        addObject(model,paint,{},spin,spin+spinHead,stance,Mat::Solid,0,size);
        if(pose&&model==K::Tank)figures.back().mesh=Art::part(model,livery(paint),7);
        if(pose&&(model==K::Hauler||model==K::Siege))
            figures.push_back({Art::part(model,livery(paint),7),{},spin,{size,size,size}});
        return;
    }
    if(page==Page::Menu&&front==FrontPanel::Campaign){collectCampaign();return;}
    if(page==Page::Menu){
        // A beachhead on the real terrain, using the same rigs as the match.
        addObject(K::Bastion,0,{41.2f,-9.5f},0,-.67f+.22f*std::sin(wall*.29f),0,Mat::Solid,0,.89f);
        addObject(K::Citadel,0,{45.85f,-12.6f},0,-.42f+.19f*std::sin(wall*.23f),0,Mat::Solid,0,.80f);
        for(int i=0;i<3;++i)addObject(K::Wall,0,{40.65f+i*2.f,-6.2f},0,0,i==0?1:i==2?2:3);
        addObject(K::Hauler,0,{43.2f,-3.1f},-.68f,0,4);
        addObject(K::Bombard,0,{48.5f,-8.15f},-.66f,-.41f+.08f*std::sin(.3f*wall));
        addObject(K::Skyguard,0,{46.8f,-3.25f},-.32f);
        addObject(K::Mortar,0,{49.18f,-3.52f},-.48f,0,3);
        addObject(K::Sapper,0,{51.21f,-3.72f},-.65f);
        addObject(K::Medic,0,{46.85f,.32f},-.68f);
        addObject(K::Hero,0,{49.21f,1.18f},-.68f,0,0,Mat::Solid,0,1.36f);
        addObject(K::Engineer,0,{51.4f,-.22f},-.63f);
        figures.push_back({Art::mine+livery(0),{51.97f,.015f,-2.39f},.27f});
        auto sea=[&](K k,P p,float yaw,float gun){
            addObject(k,0,p,yaw,gun,0,Mat::Solid,0,1,1,-.62f+.06f*std::sin(2*wall+p.z));
        };
        sea(K::Lander,{56.4f,-3.9f},-2.38f,0);
        sea(K::Frigate,{57.1f,-11.2f},-2.1f,-1.95f);
        addObject(K::Gunship,0,{52.15f,-9.3f},-.37f,wall*18.5f,0,Mat::Solid,0,1,1,3.4f+.14f*std::sin(wall*2));
        return;
    }
    auto& g=sim();
    // Count only visible combatants. Activity in fog must never change the
    // density of bars or effects around the player's own units.
    auto visibleTroops=std::count_if(g.entities.begin(),g.entities.end(),[&](auto& unit){
        return unit.alive&&!building(unit.kind)&&g.shown(unit)&&view.area.contains(view.project(unit.p,unit.altitude));
    });
    crowdedBattle=visibleTroops*10500.f>view.area.w*view.area.h;
    collectOperations();
    collectBattleEffects();
    collectUnitEffects();
    collectSkillEffects();
    collectStrategicEffects();
    collectProtocolEffects();
    for(const auto& casualty:g.fallen){
        if(!g.visible(casualty.p)||!view.area.inset(-3*view.zoom).contains(view.project(casualty.p)))continue;
        float y=casualty.wet?-.4f:.008f;
        float sink=bound(1-(casualty.until-g.frame)/7.f,0.f,1.f);
        figures.push_back({Art::body(casualty.side+2*int(casualty.wing),casualty.hero,casualty.pose),
                           {casualty.p.x,y-sink*.9f,casualty.p.z},casualty.yaw});
    }
    for(int i=0;i<int(g.houses.size());i++){
        auto& h=g.houses[i];
        if(!h.alive||!view.area.inset(-view.zoom*7).contains(view.project(h.p)))continue;
        float flash=bound(1-(g.clock-h.lastHit)/.16f,0.f,1.f)*.77f;
        if(h.fieldFort&&!g.shown(h))continue;
        int mesh=h.fieldFort?Art::bunker+std::max(0,h.side)*2+int(!h.passengers.empty()):Art::house((i/2)%3,g.shown(h)?h.side:-1);
        if(h.drum())mesh=Art::drum;
        if(portBuilding(h.feature))mesh=Art::port+3*(int(h.feature)-int(Special::Customs))+h.side+1;
        figures.push_back({mesh,{h.p.x,.01f,h.p.z},0,{1,1,1},Mat::Solid,flash});
    }
    if(!g.drill&&!g.blitz)for(int i=0;i<int(g.arena.mines.size());++i){
        auto& m=g.arena.mines[i];auto* ref=g.refineryAt(i);
        if(ref&&g.shown(*ref))continue;
        if(!view.area.inset(-view.zoom*5).contains(view.project(m.pad)))continue;
        const bool sea=g.offshore(m.pad);
        figures.push_back({Art::apron+int(sea),{m.pad.x,sea?-.34f:.015f,m.pad.z},0});
    }
    if(!g.drill)for(auto& relay:g.relays){
        if(!relay.alive)continue;
        if(!view.area.inset(-view.zoom*6).contains(view.project(relay.p)))continue;
        int owner=relay.side;
        if(!relay.seaborne){
            float flash=bound(1-(g.clock-relay.lastHit)/.16f,0.f,1.f)*.77f;
            figures.push_back({Art::service+3*int(relay.service)+owner+1,{relay.p.x,.01f,relay.p.z},0,{1,1,1},Mat::Solid,flash});
            continue;
        }
        art::V mount{relay.p.x,-.62f+.04f*std::sin(g.clock+relay.p.z),relay.p.z};
        figures.push_back({Art::relay+owner+1,mount,0});
        figures.push_back({Art::radar+owner+1,mount,timeOfDay*1.66f});
    }
    for(const auto& m:g.traps)if((spectator||g.mineVisible(0,m))&&view.area.inset(-40).contains(view.project(m.p)))
        figures.push_back({Art::mine+livery(m.side),{m.p.x,.024f,m.p.z},.3f});
    if(!spectator&&g.mist)for(const auto& seen:g.memory[0]){
        if(!seen.hidden||g.canSee(0,seen.p)||!view.area.inset(-view.zoom*8).contains(view.project(seen.p)))continue;
        addObject(seen.kind,1,seen.p,afloat(seen.kind)?angle(seen.p):0,0,0,Mat::Memory,0,1,1,
                  afloat(seen.kind)?-.61f:.015f,1+2*int(seen.faction));
    }
    for(auto& u:g.entities)if(u.alive&&g.shown(u)){
        if(u.courier())continue;
        P pos=u.p;
        if(u.moving&&!popup()&&u.previous!=u.p)pos=u.previous+(u.p-u.previous)*bound(accum/timeStep,0.f,1.f);
        if(!view.area.inset(-view.zoom*8).contains(view.project(pos)))continue;
        float flash=bound(1-(g.clock+tween()*timeStep-u.lastHit)/.14f,0.f,1.f)*.49f;
        int stance=infantry(u.kind)?(u.kneeling()?3:u.moving?1+(int(u.step*2.3f)%2):0):u.cargo||u.occupied?4:0;
        bool wet=amphibious(u.kind)&&u.seaborne;
        int skin=u.side+2*int(u.faction);
        if((wet&&infantry(u.kind))||u.anchored)stance=0;
        if(u.kind==K::Wall)stance=u.wallMask;
        if(u.transform>0){
            float phase=u.kind==K::MCV?1-u.transform/3:u.transform/3;
            if(phase<.62f){
                addObject(K::MCV,u.side,pos,u.yaw,u.yaw,0,Mat::Solid,flash,1,1-.69f*phase,u.seaborne?-.32f:0);
                if(u.seaborne)figures.push_back({Art::part(K::MCV,skin,6),{pos.x,-.32f,pos.z},u.yaw});
            }
            if(phase>.18f)addObject(K::Base,u.side,pos,0,0,0,Mat::Solid,flash,.75f+.25f*phase,.07f+.93f*(phase-.18f)/.82f);
        }else{
            float scale=1;
            if(infantry(u.kind)&&view.zoom<19)scale=1.12f;
            float height=u.deploy>0?bound(1-u.deploy/1.22f,.12f,1.f):1.f;
            float y=u.altitude,rot=u.turret;
            if(amphibious(u.kind)){
                float depth=bound(.5f-g.arena.shore(pos)*.32f,0.f,1.f);
                y+=depth*(-.31f+.035f*std::sin(timeOfDay*2.7f+u.id));
            }
            if(flying(u.kind)){
                if(!u.onPad())y+=.1f*std::sin(timeOfDay*2.52f+u.id);
                if(u.kind==K::Gunship)rot=u.yaw+timeOfDay*18.5f;
                if(u.kind==K::Seeker)rot=u.yaw+timeOfDay*1.73f;
            }else if(afloat(u.kind)){
                y+=.055f*std::sin(timeOfDay*1.95f+u.id);
                if(u.hiddenSub())y-=.14f;
            }
            if(turntable(u.kind)){
                float rotorSpeed=building(u.kind)?u.kind==K::Lab?.49f:u.kind==K::Academy?.24f:.68f:1.67f;
                if(g.pending(u.id))rotorSpeed=3.1f;
                if(u.silenced()||(superweapon(u.kind)&&!g.powered(u)))rotorSpeed=0;
                rot=u.yaw+timeOfDay*rotorSpeed;
            }
            auto firstPart=figures.size();
            addObject(u.kind,u.side,pos,building(u.kind)&&!afloat(u.kind)?0:u.yaw,rot,stance,
                      u.hiddenSub()?Mat::Dive:Mat::Solid,flash,scale,height,y,u.side+2*int(u.faction));
            if(u.kind==K::Tank&&u.alternate)figures.back().mesh=Art::part(u.kind,skin,7);
            if(Art::head(u.kind)&&!turntable(u.kind)&&!flying(u.kind)&&!support(u.kind)){
                float phase=(g.clock+tween()*timeStep-u.lastFire)/.22f;
                if(phase>=0&&phase<1){
                    auto& head=figures.back();
                    float recoil=phase<.18f?phase/.18f:(1-phase)/.82f;
                    P push=aim(rot)*(recoil*(u.kind==K::Bombard?.27f:tower(u.kind)?.12f:.15f));
                    head.p.x-=push.x;head.p.z-=push.z;
                }
            }
            if(u.anchored||(u.kind==K::Siege&&u.skill>0))figures.push_back({Art::part(u.kind,skin,7),
                {pos.x,y,pos.z},u.yaw,{scale,scale,scale},Mat::Solid,flash});
            if(wet)figures.push_back({Art::part(u.kind,skin,6),{pos.x,y,pos.z},u.yaw,{scale,scale,scale},Mat::Solid,flash});
            if(u.kind==K::Airfield&&u.ready())for(int i=0;i<hangarSlots;i++)
                figures.push_back({Art::pad+u.side*2+int(i<u.slots),{pos.x+1.32f*(i-2),.057f,pos.z+3.12f},0,{.56f,1,.55f}});
            if(u.bump>0){
                // Two axles pass the contact in sequence. Rotate the entire rig
                // in chassis space, including a gun aiming off the vehicle axis.
                float phase=bound(1-u.bump/.5f,0.f,1.f);
                float lift=std::sin(pi*phase),buck=.18f*std::sin(phase*2*pi)*lift;
                float roll=.068f*std::sin(phase*3*pi)*lift*(u.id%2?1.f:-1.f);
                for(auto i=firstPart;i<figures.size();i++){
                    auto& part=figures[i];float delta=part.yaw-u.yaw;
                    part.p.y+=lift*(.28f+.135f*std::abs(std::sin(phase*2*pi)));
                    part.pitch=buck*std::cos(delta)+roll*std::sin(delta);
                    part.bank=roll*std::cos(delta)-buck*std::sin(delta);
                }
            }
            if(!u.mainForce())for(auto i=firstPart;i<figures.size();++i){
                auto& m=figures[i].mat;
                if(m==Mat::Solid)m=u.commandGroup==Detachment::White?Mat::White:
                    u.commandGroup==Detachment::South?Mat::South:Mat::Occupation;
            }
            if(flying(u.kind)||ship(u.kind)||wet)for(auto i=firstPart;i<figures.size();i++){
                figures[i].bank=flying(u.kind)?u.bank:.025f*std::sin(2.f*timeOfDay+u.id);
                figures[i].pitch=u.pitch;
            }
        }
    }
    collectProtocolFields();
    if(campaign)collectCampaign();
    for(const auto& f:g.effects)if(f.kind==Fx::Fire&&projectile(f.ammo)>=0){
        Trajectory path(f,g);float t=bound((g.clock+tween()*timeStep-f.begin)/f.life,0.f,1.f);
        P p=path.at(t);
        float y=path.height(t);
        if(!g.visible(p)||!view.area.inset(-90).contains(view.project(p,y)))continue;
        const float scale=f.ammo==Hit::Rocket?.69f:f.radius<.75f?.62f:1.f;
        figures.push_back({projectile(f.ammo)+(f.ammo==Hit::Drone?livery(f.side):f.side),{p.x,y,p.z},angle(path.delta),{scale,scale,scale},Mat::Solid,0,
                          f.ammo==Hit::Torpedo||f.ammo==Hit::Drone?0.f:t*3.6f,path.pitch(t)});
    }
    for(auto& u:g.entities)if(u.ready()&&u.order.type==Act::BuildFort&&g.shown(u)){
        P p=u.order.dest;
        figures.push_back({Art::bunker+u.side*2,{p.x,0,p.z},0,{1,.08f+.91f*u.channel/fortWork,1},Mat::Good});
    }
    if(mode==Mode::Salvo&&battlefieldAt(mouse)&&!popup()){
        if(auto* unit=current();unit&&unit->aimKind()==AimKind::Fort){
            P p=snapped(view.world(mouse));bool legal=casterAt(p,0)!=nullptr;
            figures.push_back({Art::bunker,{p.x,.02f,p.z},0,{1,1,1},legal?Mat::Good:Mat::Bad});
        }
    }
    if(mode==Mode::Site&&battlefieldAt(mouse)&&placement!=K::None){
        P loc=buildPoint(view.world(mouse));
        if(placement==K::Wall&&drag==Drag::Wall){
            auto line=g.wallPlan(wallOrigin,loc);
            bool valid=g.blitz||(int(line.size())-1)*rule(K::Wall).cost<=g.sides[0].cash;
            for(auto p:line)if(!placementIssue(K::Wall,p).empty())valid=false;
            for(int i=0;i<int(line.size());i++){
                int axis=line.front().x==line.back().x?4:1;
                int mask=i>0?axis:0;if(i+1<int(line.size()))mask|=2*axis;
                if(line.front().x<line.back().x||line.front().z<line.back().z)mask=(mask&5)*2+(mask&10)/2;
                addObject(K::Wall,0,line[i],0,0,mask,valid?Mat::Good:Mat::Bad,0,1,1,.028f);
            }
        }else addObject(placement,0,loc,afloat(placement)?angle(loc):0,0,0,placementIssue(placement,loc).empty()?Mat::Good:Mat::Bad,0,1,1,afloat(placement)?-.61f:.028f);
    }
}
void App::render(){
    layout();buttons.clear();hint.clear();collect();
    View world=view;
    if(page==Page::Menu)world={{0,0,w(),h()},{44.f+std::sin(wall*.15f)*.4f,-4.72f},h()/14.7f,.56f,.28f+.04f*std::sin(wall*.14f),1.22f};
    if(page==Page::Menu&&front==FrontPanel::Campaign)
        world={{0,0,w(),h()},{43.8f,-5.9f},h()/21.0f,.63f,.21f+.032f*std::sin(wall*.14f),1.72f};
    if(page==Page::Models){
        float ratio=std::max({profile(model).height,profile(model).width,profile(model).depth});
        float look=profile(model).height*2.65f/ratio;
        if(missionModel>=0){
            world={{0,62,w()-368,h()-62-154},P{},std::min((w()-368)/12.5f,(h()-217)/9.8f)*modelZoom,pitch,0,missionModelFocus()};
        }else world={{0,62,w()-368,h()-62-231},P{},std::min((w()-368)/13.f,(h()-257)/9.35f)*modelZoom,pitch,0,look};
    }
    display.scene(world,page==Page::Match?game.get():nullptr,figures,timeOfDay,page!=Page::Models,tween()*timeStep,&particles);
    display.beginUI();
    if(page==Page::Menu)drawMenu();
    else if(page==Page::Models)drawModels();
    else if(cinematic())drawNorthIntro();
    else {
        drawMap();drawBar();drawAside();
        if(lesson&&!popup())drawTutorial();
        if(campaign&&!popup())drawMission();
        if(online&&!popup())drawChat();
    }
    if(popup()){buttons.clear();hint.clear();drawOverlay();}
    drawTooltip();display.endUI();
}
void App::capture(const std::filesystem::path& file){
    render();display.capture(file);display.present(false);
}
void App::drawMini(){
    auto r=miniMap();auto& g=sim();
    auto pt=[&](P p){return miniPoint(p);};
    art.fill(r.inset(-6),0x071722,.94f,5);art.stroke(r.inset(-6),0x4c6976,1,.87f,5);
    art.fill(r,0x184357);
    const auto& terrain=g.arena.overview();
    // Span rasterization keeps this tactical overview cheap even with partial visibility.
    for(int z=-g.arena.halfZ;z<g.arena.halfZ;z+=2){
        RGB prev=0;int firstX=-g.arena.halfX;
        auto finish=[&](int x){
            if(!prev)return;
            XY p=pt({float(firstX),float(z)});
            art.fill({p.x,p.y,r.w*(x-firstX)/g.arena.spanX()+.64f,r.h*2/g.arena.spanZ()+.51f},prev);
        };
        for(int x=-g.arena.halfX;x<g.arena.halfX;x+=2){
            int cell=World::id(x,z);
            RGB v=g.fog[cell]==0?0x0b283a:g.fog[cell]==1?0x11384e:0x1b556d;
            if(!g.water.land[cell])v=g.fog[cell]>0?0x497777:0x213e4c;
            if(terrain[cell]==2)v=g.fog[cell]?0xdebe80:0x685840;
            if(terrain[cell]==3){
                bool rough=!g.grid.land[cell];
                v=g.fog[cell]==0?0x233844:g.fog[cell]==1?0x43535a:rough?0x596457:0x9e9774;
            }
            if(v!=prev){finish(x);firstX=x;prev=v;}
        }
        finish(g.arena.halfX);
    }
    if(!g.drill&&!g.seen(enemyStart())){
        XY spawn=pt(enemyStart());
        art.stroke({spawn.x-5,spawn.y-5,10,10},danger,1.65f,.94f);
        art.line({spawn.x-3,spawn.y},{spawn.x+3,spawn.y},danger,1.35f);
        art.line({spawn.x,spawn.y-3},{spawn.x,spawn.y+3},danger,1.35f);
    }
    if(!g.blitz)for(auto& o:g.arena.mines){
        XY p=pt(o.p);art.circle(p,3.9f,3.9f,0x172738);art.circle(p,2.7f,2.7f,gold);
        if(g.offshore(o.p))art.circle(p,4.2f,4.2f,0x6affed,1.25f);
    }
    if(!g.drill)for(auto& s:g.relays){
        if(!s.alive)continue;
        XY p=pt(s.p);RGB c=ownerColor(s.side);
        float k=largeRadar?1.3f:1.f;
        art.circle(p,6.4f*k,6.4f*k,ink);art.circle(p,5.5f*k,5.5f*k,c,1.15f);
        if(s.supply())art.fill({p.x-2.5f*k,p.y-2.5f*k,5*k,5*k},gold);
        else if(s.service==Service::Hospital){
            art.fill({p.x-k,p.y-3.5f*k,2*k,7*k},0x74ebc2);art.fill({p.x-3.5f*k,p.y-k,7*k,2*k},0x74ebc2);
        }else{
            art.line({p.x-2.6f*k,p.y+2.6f*k},{p.x+1.6f*k,p.y-1.6f*k},0xff9d58,2*k);
            art.circle({p.x+1.4f*k,p.y-1.4f*k},1.95f*k,1.95f*k,0xff9d58,1.25f*k);
        }
    }
    for(auto& h:g.houses)if(h.alive&&(!h.fieldFort||g.shown(h))){
        XY p=pt(h.p);RGB c=g.shown(h)&&h.side>=0?ownerColor(h.side):0xb5c9ce;
        if(h.drum()){
            art.circle(p,3.2f,3.2f,ink);
            art.circle(p,2.3f,2.3f,0xff793e);
            continue;
        }
        art.fill({p.x-2.5f,p.y-2.5f,5,5},0x121f27);
        art.stroke({p.x-2.4f,p.y-2.4f,4.8f,4.8f},c,1.25f);
    }
    if(!spectator&&g.mist)for(const auto& seen:g.memory[0])if(seen.hidden&&!g.canSee(0,seen.p)){
        XY p=pt(seen.p);float d=seen.kind==K::Wall?1.4f:largeRadar?4.4f:2.55f;
        art.stroke({p.x-d,p.y-d,2*d,2*d},0xf4ab95,1.2f,.88f);
    }
    if(campaign)drawFlightZones(true);
    drawRoute(true);
    for(auto& e:g.entities)if(e.alive&&g.shown(e)){
        XY p=pt(e.p);
        float d=(command(e.kind)?9.f:building(e.kind)?5.8f:3.6f)*(largeRadar?1.25f:1.f);
        RGB c=e.commandGroup==Detachment::South?0x58eda2:e.commandGroup==Detachment::White?paper:
            e.commandGroup==Detachment::Occupation?0xffa134:e.side?danger:0x63ceff;
        if(g.arena.north&&!largeRadar&&!command(e.kind))d*=.75f;
        if(e.courier()){
            float dir=e.side?-1.f:1.f;
            art.circle(p,6,6,ink,0,.88f);
            art.triangle(p+XY{6*dir,0},p+XY{-4*dir,-3},p+XY{-4*dir,3},c);
            art.line(p+XY{0,-4.5f},p+XY{0,4.5f},c,2.f);
        }else if(flying(e.kind))art.triangle({p.x,p.y-3.9f},{p.x-3,p.y+2.4f},{p.x+3,p.y+2.4f},e.side?0xffb587:0xbbffed);
        else if(ship(e.kind))art.circle(p,2.6f,2.6f,c);
        else art.fill({p.x-d/2,p.y-d/2,d,d},c);
        if(command(e.kind))art.stroke({p.x-5,p.y-5,10,10},paper);
        if(superweapon(e.kind)){
            art.circle(p,5.5f,5.5f,e.kind==K::Pulse?0xe7a6ff:gold,1.65f);
            art.circle(p,2,2,c);
        }
        if(g.clock-e.lastHit<2)art.circle(p,6,6,0xffc067,1.5f,.85f);
        if(e.kind==K::Hero){
            art.circle(p,5,5,ink,2);
            art.circle(p,4.5f,4.5f,e.side?danger:gold,1.7f);
        }
        if(!e.side&&std::find(selected.begin(),selected.end(),e.id)!=selected.end())
            art.circle(p,largeRadar?5.f:3.6f,largeRadar?5.f:3.6f,paper,1.25f,.94f);
    }
    auto ringOnMap=[&](K k,P where,RGB c){
        auto spot=pt(where);float radius=blastRadius(k);
        art.circle(spot,radius*r.w/g.arena.spanX(),radius*r.h/g.arena.spanZ(),c,2.f,.94f);
        art.circle(spot,2,2,c);
    };
    for(auto& a:g.missions)ringOnMap(a.kind,a.p,a.side?danger:gold);
    if(mode==Mode::Salvo&&r.contains(mouse))if(auto* u=current();u&&globalSkill(u->kind))ringOnMap(u->kind,miniWorld(mouse),cyan);
    float dx=r.w*view.area.w/g.arena.spanX()/view.zoom,dz=r.h*view.area.h/(g.arena.spanZ()*view.zoom*std::sin(view.elevation));
    XY mid=pt(view.center);
    float x=std::max(r.x,mid.x-dx*.5f),y=std::max(r.y,mid.y-dz*.5f);
    art.stroke({x,y,std::min(r.right(),mid.x+dx*.5f)-x,std::min(r.bottom(),mid.y+dz*.5f)-y},paper,1.55f,.92f);
    art.stroke(r,0x6c8d9c,1,.86f);
    if(spectator)return;
    drawRadarTools();
    if(!g.drill)return;
    button({r.x-5,r.bottom()+1,r.w*.5f+3,31},g.drill?L"演练区  H":L"返回基地  H",Op::Home,0,false,g.drill?L"回到演练区":L"定位己方指挥部或基地车",13);
    button({r.center().x+1,r.bottom()+1,r.w*.5f+4,31},L"全选部队  F2",Op::All,0,false,L"选择全部作战单位，不包括基地车和矿车",13);
}
// Draw only exposed arcs of overlapping blasts. Splitting each circle at
// its intersections keeps the silhouette exact at the joints, even on zoom.
static void fuelContour(Canvas& pen,const View& view,const std::vector<const Entity*>& drums,RGB color){
    std::vector<float> cuts;
    cuts.reserve(2*drums.size());
    for(auto* origin:drums){
        cuts={-pi,pi};
        for(auto* other:drums)if(other!=origin){
            P delta=other->p-origin->p;
            float cosine=norm(delta)/(2*fuelRadius);
            if(cosine>=1)continue;
            float offset=std::acos(cosine),centre=angle(delta);
            for(float t:{centre-offset,centre+offset})cuts.push_back(std::remainder(t,2*pi));
        }
        std::sort(cuts.begin(),cuts.end());
        auto at=[&](float theta){return origin->p+aim(theta)*fuelRadius;};
        for(size_t i=1;i<cuts.size();++i){
            float a=cuts[i-1],b=cuts[i];
            if(b-a<.0001f)continue;
            P sample=at((a+b)*.5f);
            if(std::any_of(drums.begin(),drums.end(),[&](const Entity* e){
                return e!=origin&&close(sample,e->p,fuelRadius);
            }))continue;
            int count=int(std::ceil((b-a)*10));
            auto segment=view.project(at(a));
            for(int j=1;j<=count;++j){
                auto end=view.project(at(a+(b-a)*j/count));
                pen.line(segment,end,ink,4,.65f);
                pen.line(segment,end,color,2.1f,.96f);
                segment=end;
            }
        }
    }
}
void App::drawMap(){
    auto& g=sim();auto r=view.area;
    auto cam=[&](P p,float y=0){return view.project(p,y);};
    float size=view.zoom,sy=std::sin(view.elevation);
    auto ring=[&](P p,float radius,RGB color,float thick=1.8f,float a=1){
        float d=radius*size;XY at=cam(p);
        if(thick>0)art.circle(at,d,d*sy,ink,thick+2,.57f*a);
        art.circle(at,d,d*sy,color,thick,a);
    };
    auto label=[&](XY p,const std::wstring& msg,RGB c=paper,float fs=13.f){
        float span=14;
        for(wchar_t ch:msg)span+=ch>255?fs:fs*.64f;
        Rect b{p.x-span/2,p.y-fs*.9f,span,fs*1.78f};
        if(b.x<r.x||b.right()>r.right()||b.y<r.y||b.bottom()>r.bottom())return;
        art.fill(b,0x0b1b27,.89f,3);art.text(msg,b,fs,c,true,Align::Center);
    };
    // Draw this warning above unit labels, including the one on the
    // building being targeted. Clamp it inside the play area at high zoom.
    XY fireNoticeAt{};
    RGB fireNoticeColor=gold;
    const wchar_t* fireNotice=nullptr;
    auto warnFire=[&](XY spot,float radius,const wchar_t* message,RGB color){
        float offset=std::min(30.f+size*sy*radius,135.f);
        float y=spot.y+offset<r.bottom()-93?spot.y+offset:spot.y-offset;
        fireNoticeAt={bound(spot.x,r.x+106,r.right()-106),bound(y,r.y+24,r.bottom()-84)};
        fireNoticeColor=color;fireNotice=message;
    };
    bool inside=battlefieldAt(mouse)&&!popup();
    Id hover=inside&&mode!=Mode::Site&&mode!=Mode::Protocol&&mode!=Mode::Airdrop&&drag==Drag::None?hitAt(mouse):0;
    auto* lead=current();
    auto* hovered=g.find(hover);
    if(!spectator&&g.mist){
        const auto* hot=inside&&!hover&&drag==Drag::None&&mode==Mode::Normal?g.silhouette(0,view.world(mouse)):nullptr;
        for(const auto& seen:g.memory[0]){
            if(!seen.hidden||g.canSee(0,seen.p)||!r.inset(-size*8).contains(cam(seen.p)))continue;
            const auto& spec=rule(seen.kind,seen.faction);
            float a=(spec.width+.34f)*.5f,b=(spec.depth+.34f)*.5f;
            XY corners[]={cam(seen.p+P{-a,-b}),cam(seen.p+P{a,-b}),cam(seen.p+P{a,b}),cam(seen.p+P{-a,b})};
            bool highlight=hot==&seen;
            RGB color=highlight?gold:0xffbca4;
            for(int j=0;j<4;++j){
                XY c=corners[j],d=corners[(j+1)%4]-c;
                float len=std::sqrt(d.x*d.x+d.y*d.y);
                int runs=std::max(1,int(len/10));
                for(int t=0;t<runs;++t)
                    art.line(c+d*(float(t)/runs),c+d*((t+.55f)/runs),color,highlight?2.f:1.2f,highlight?1.f:.73f);
            }
            if(highlight||(seen.kind!=K::Wall&&size>13.f)){
                auto at=cam(seen.p);
                auto name=std::wstring(spec.shortName)+L"  ·  残影";
                if(highlight)name+=L"   "+num((g.frame-seen.seen)/20)+L" 秒前";
                label({at.x,at.y+size*b*sy+12},name,color,12.5f);
                if(highlight&&lead&&!lead->side&&indirectFire(lead->kind))
                    label({at.x,at.y+size*b*sy+37},L"右键炮击此处   /   X 停火",gold,13);
            }
        }
    }
    if(!spectator)for(auto& pin:sites){
        auto p=cam(pin.point);
        if(!r.contains(p))continue;
        const auto& desc=profile(pin.kind);
        float dx=desc.width*size,dy=desc.depth*size*sy;
        Rect preview{p.x-dx/2,p.y-dy/2,dx,dy};
        art.fill(preview,cyan,.11f);art.stroke(preview,cyan,1.6f,.93f,2);
        label({p.x,p.y},std::wstring(desc.shortName)+L" · 已选址",cyan,12);
    }
    if(mode==Mode::Site){
        bool atSea=placement==K::Shipyard||(!landOnly(placement)&&g.offshore(view.world(mouse)));
        // Only the exposed part of each circle is a building limit. Drawing
        // all circles in a dense base obscures the very sites being evaluated.
        struct Reach {P p;float radius;};
        std::vector<Reach> providers;
        for(auto& b:g.entities)if(b.ready()&&b.playerOwned()){
            float limit=b.reach(atSea);
            if(limit>0)providers.push_back({b.p,limit});
        }
        for(const auto& b:providers){
            int steps=int(bound(2*pi*b.radius*size/9.f,72.f,420.f));
            P prev=b.p+P{b.radius,0};
            for(int n=1;n<=steps;++n){
                P next=b.p+aim(2*pi*n/steps)*b.radius;
                P middle=(prev+next)*.5f;
                if(r.inset(-12).contains(cam(middle))&&std::none_of(providers.begin(),providers.end(),
                    [&](const Reach& other){return &b!=&other&&close(middle,other.p,other.radius);})){
                    art.line(cam(prev),cam(next),ink,4.5f,.62f);
                    art.line(cam(prev),cam(next),good,2.15f,.98f);
                }
                prev=next;
            }
        }
        if(placement==K::Shipyard&&suggestedDock!=World::invalid){
            XY p=cam(suggestedDock);
            float w=profile(placement).width*size,d=profile(placement).depth*size*sy;
            art.stroke({p.x-w/2,p.y-d/2,w,d},gold,2.2f,.93f);
            label({p.x,p.y-d/2-21},L"推荐泊位",gold);
        }
        if(inside){
            P at=buildPoint(view.world(mouse));auto& desc=profile(placement);
            std::wstring wallCost;
            auto why=placementIssue(placement,at);
            if(drag==Drag::Wall){
                auto line=g.wallPlan(wallOrigin,at);at=line.back();
                int price=int(line.size())*rule(K::Wall).cost;
                why=!g.blitz&&price-rule(K::Wall).cost>g.sides[0].cash?L"连建围墙资金不足":L"";
                for(P point:line)if(why.empty())why=placementIssue(K::Wall,point);
                wallCost=g.blitz?num(int(line.size()))+L" 段围墙    松开确认":num(int(line.size()))+L" 段围墙    追加 $"+num(price-rule(K::Wall).cost)+L"    松开确认";
                if(why==L"连建围墙资金不足")why+=L"    还差 $"+num(price-rule(K::Wall).cost-g.sides[0].cash);
            }
            XY p=cam(at);
            RGB k=why.empty()?good:danger;
            float x=desc.width*size,y=desc.depth*size*sy;
            Rect box{p.x-x/2,p.y-y/2,x,y};art.fill(box,k,.17f);art.stroke(box,k,2.3f);
            if(placement!=K::Wall){
                // Only reveal clearance around nearby buildings that the
                // player can see. A wall may still join another wall or tower.
                auto clearance=[&](const Entity& entity,float gap){
                    auto& other=entity.spec();
                    float width=other.width+2*gap,depth=other.depth+2*gap;
                    float dx=std::abs(at.x-entity.p.x)-(desc.width+width)*.5f;
                    float dz=std::abs(at.z-entity.p.z)-(desc.depth+depth)*.5f;
                    if(dx>4||dz>4||gap<=0)return;
                    auto pt=cam(entity.p);
                    Rect corridor{pt.x-width*size*.5f,pt.y-depth*size*sy*.5f,width*size,depth*size*sy};
                    bool blocked=dx<0&&dz<0;
                    art.stroke(corridor,blocked?danger:gold,blocked?2.4f:1.36f,blocked?.92f:.68f,3);
                    if(blocked){
                        float left=std::max(box.x,corridor.x),top=std::max(box.y,corridor.y);
                        art.fill({left,top,std::min(box.right(),corridor.right())-left,std::min(box.bottom(),corridor.bottom())-top},danger,.37f);
                    }
                };
                for(auto& e:g.entities)if(e.alive&&building(e.kind)&&g.shown(e))clearance(e,siteGap(placement,e.kind));
                for(auto* group:{&g.houses,&g.relays})for(auto& e:*group)if(e.alive&&g.shown(e))clearance(e,2.4f);
            }
            if(tower(placement)||placement==K::Depot)
                ring(at,placement==K::Depot?8.f:desc.range,k,1.44f,.89f);
            if(placement==K::Refinery&&g.padAt(at)>=0){
                auto& o=g.arena.mines[g.padAt(at)];
                art.line(p,cam(o.p),gold,2.3f,.88f);
                ring(o.p,o.r+.21f,gold);
            }
            label({bound(p.x,164.f,r.right()-164.f),bound(box.bottom()+26,r.y+115,r.bottom()-26)},why.empty()?(!wallCost.empty()?wallCost:placement==K::Wall?L"左键拖动连建   ·   按段计费":(atSea?L"水面部署  ·  ":L"陆地部署  ·  ")+std::wstring(desc.name)):why,k,14);
        }
    }
    for(const auto& m:g.traps)if((spectator||g.mineVisible(0,m))){
        XY p=cam(m.p);
        if(!r.inset(-30).contains(p))continue;
        bool armed=g.clock>=m.armed;
        RGB tint=m.side?danger:armed?gold:cyan;
        ring(m.p,std::max(.65f,6.f/size),tint,1.65f,.95f);
        bool highlight=inside&&close(view.world(mouse),m.p,1.f);
        if(highlight||(lead&&(lead->kind==K::Sapper||lead->kind==K::Engineer)&&selected.size()==1)){
            ring(m.p,mineRadius,tint,1.35f,.67f);
            label({p.x,p.y-24},spectator?(m.side?L"红方磁雷":L"蓝方磁雷"):m.side?L"敌方磁雷":armed?L"磁雷就绪":L"引信启动中",tint,12);
        }
    }
    for(const auto& screen:g.smoke)if(screen.side==0||g.visible(screen.p)){
        XY center=cam(screen.p);
        if(!r.inset(-size*smokeRadius).contains(center))continue;
        float age=g.clock-screen.begin,left=screen.until-g.clock;
        float alpha=std::min({1.f,.4f+age*2,left});
        ring(screen.p,smokeRadius,0xb6eaff,1.6f,.82f*alpha);
        for(int i=0;i<30;++i){
            float phase=float(i)*2.39996f+age*.085f;
            P drift=aim(phase)*(std::sqrt((i+.25f)/30)*smokeRadius*.81f);
            float t=.5f+.5f*std::sin(1.12f*age+i*5.3f);
            XY p=cam(screen.p+drift,.43f+t*.74f);
            float width=size*(1.38f+t*.53f);
            art.circle(p,width,width*.78f,0xa9c7d4,0,.15f*alpha);
            art.circle({p.x,p.y-width*.15f},width*.8f,width*.57f,0xe7f5fc,0,.11f*alpha);
        }
        label({center.x,center.y-size*smokeRadius*sy-17},left<1.5f?L"烟幕将散":L"烟幕",cyan,13);
    }
    if(!g.blitz)for(auto& o:g.arena.mines){
        if(g.drill)continue;
        int index=int(&o-g.arena.mines.data());
        bool placing=placement==K::Refinery&&mode==Mode::Site;
        bool inspect=lead&&(lead->kind==K::Hauler||lead->kind==K::Refinery)&&
                     (lead->order.mine==index||lead->rallyMine==index||lead->order.type==Act::Idle);
        bool over=inside&&(oreAt(mouse)==index||close(view.world(mouse),o.pad,3.15f));
        if(!placing&&!inspect&&!over)continue;
        XY p=cam(o.p),pad=cam(o.pad);float d=o.r*size;
        if(!r.inset(-d).contains(p)&&!r.inset(-d).contains(pad))continue;
        auto* ref=g.refineryAt(index);
        bool occupied=ref&&g.shown(*ref);
        RGB color=occupied?(ref->side?danger:cyan):placing&&g.site(0,K::Refinery,o.pad,0,true).empty()?good:gold;
        if(!occupied&&(!placing||!over)){
            for(int i=0;i<8;++i){
                auto a=cam(o.loadPoint()+(o.unloadPoint()-o.loadPoint())*(i/8.f));
                auto b=cam(o.loadPoint()+(o.unloadPoint()-o.loadPoint())*((i+.54f)/8.f));
                art.line(a,b,color,2,.88f);
            }
            if(size>=7)label({pad.x,pad.y+size*sy*2.23f+13},L"精炼厂地基",color,12);
        }
        if(over||inspect||size>15){
            label({p.x,p.y-d*sy-23},occupied&&ref->side==0?(g.minerAt(index)?L"金矿  ·  采集中":L"金矿  ·  缺矿车"):
                  g.offshore(o.p)?L"海上金矿":L"金矿",gold,12.5f);
            ring(o.p,o.r+.25f,gold,1.5f,.72f);
        }
    }
    if(campaign)drawFlightZones(false);
    for(auto& buildingAt:g.houses)if(buildingAt.alive&&(!buildingAt.fieldFort||g.shown(buildingAt))){
        XY p=cam(buildingAt.p,buildingAt.top());
        if(!r.inset(-60).contains(p))continue;
        bool inspect=hovered==&buildingAt||lead==&buildingAt;
        bool known=g.shown(buildingAt);
        RGB tint=ownerColor(known?buildingAt.side:-1);
        if(buildingAt.drum()){
            if(inspect&&mode!=Mode::Airdrop&&(!hovered||!hovered->drum()||hovered==&buildingAt)){
                auto chain=Campaign::blastChain(g,buildingAt);
                bool friendly=false;
                bool field=chain.size()>5;
                float top=p.y,bottom=p.y;
                for(auto* drum:chain){
                    bool first=drum==&buildingAt;
                    if(field){
                        float y=cam(drum->p).y;
                        top=std::min(top,y-fuelRadius*size*sy);
                        bottom=std::max(bottom,y+fuelRadius*size*sy);
                    }else{
                        ring(drum->p,fuelRadius,first?danger:0xff973e,first?2.4f:1.8f,first?.95f:.83f);
                        if(!first)art.line(cam(drum->p),cam(buildingAt.p),gold,1.3f,.66f);
                    }
                    auto near=[&](const Entity& v){return v.alive&&v.side==0&&!flying(v.kind)&&v.gap(drum->p)<=fuelRadius;};
                    friendly=friendly||std::any_of(g.entities.begin(),g.entities.end(),near)||
                        std::any_of(g.houses.begin(),g.houses.end(),near)||std::any_of(g.relays.begin(),g.relays.end(),near);
                }
                auto risk=chain.size()>1?num(int(chain.size()))+L" 桶连爆":std::wstring(L"燃油桶");
                auto note=p+XY{0,-29};
                if(field){
                    fuelContour(art,view,chain,friendly?danger:0xff973e);
                    ring(buildingAt.p,1.45f,gold,2.4f,.96f);
                    note.x=bound(p.x,r.x+115,r.right()-115);
                    if(bottom+42<r.bottom()-85)note.y=bottom+23;
                    else if(top>r.y+43)note.y=top-22;
                }
                label(note,risk+(friendly?L"   ·   圈内有友军":L"   ·   右键集火"),friendly?danger:gold,13.5f);
            }
            if(inspect||buildingAt.ratio()<1){
                art.fill({p.x-24,p.y-10,48,5},ink);
                art.fill({p.x-23,p.y-9,46*buildingAt.ratio(),3},danger);
            }
            continue;
        }
        if(inspect||size>9||buildingAt.side==0){
            std::wstring name=known&&buildingAt.side>=0?g.houseSeats(buildingAt)>0?L"驻军  ·  仍有空位":L"驻军已满":L"可驻扎";
            if(portBuilding(buildingAt.feature))name=std::wstring(buildingAt.spec().name)+
                (buildingAt.side<0?L"  ·  可驻扎":L"  ·  "+num(buildingAt.occupied)+L" / 6");
            if(!known)name=L"驻军楼";
            if(buildingAt.fieldFort)name=buildingAt.side<0?L"野战堡  ·  可进驻":L"野战堡  ·  已驻扎";
            if(inspect&&known&&buildingAt.side<1&&lead&&infantry(lead->kind))name+=L"  ·  右键进入";
            label(p+XY{0,-14},name,tint,12.5f);
            if(known&&(inspect||buildingAt.ratio()<1)){
                art.fill({p.x-38,p.y,76,6},ink);
                art.fill({p.x-37,p.y+1,74*buildingAt.ratio(),4},tint);
            }
        }
        if(inspect)ring(buildingAt.p,4,tint,1.8f,.93f);
    }
    if(!g.drill&&size<8.5f&&!g.seen(enemyStart())){
        XY p=cam(enemyStart());
        if(r.inset(60).contains(p)){
            ring(enemyStart(),5.8f,danger,1.6f,.96f);
            label({p.x,p.y-5.8f*size*sy-15},L"敌方初始位置",danger,13);
        }
    }
    if(!g.drill)for(auto& s:g.relays){
        if(!s.alive)continue;
        // Anchor banners to the rear roof edge, keeping facility signage
        // and selection outlines visible at close zoom.
        XY p=cam(s.p,s.spec().height);
        p.y-=size*sy*s.spec().depth*.39f;
        if(!r.inset(-90).contains(p))continue;
        bool sight=g.visible(s.p)||s.side==0;
        RGB color=ownerColor(s.side);
        bool focus=lead==&s||hovered==&s||(lead&&lead->kind==K::Engineer);
        if(sight&&s.seaborne&&(focus||s.contested))ring(s.p,8,color,1.45f,s.contested?.96f:.53f);
        std::wstring title=s.supply()?(s.seaborne?L"海上补给站":L"陆上补给站"):s.spec().shortName;
        if(sight&&s.contested)title+=L"  ·  争夺中";
        else if(sight&&s.progress>0)title+=L"  ·  占领中";
        else if(s.side==0)title+=L"  已占领";
        else if(s.side==1)title+=L"  敌控";
        if(focus||s.contested||s.progress>0||size>10)label({p.x,p.y-21},title,color,12.5f);
        if(sight&&(s.ratio()<1||lead==&s||hovered==&s)){
            art.fill({p.x-45,p.y-8,90,6},ink);art.fill({p.x-44,p.y-7,88*s.ratio(),4},color);
        }
        if(sight&&s.progress>0){
            art.fill({p.x-45,p.y,90,6},ink);
            art.fill({p.x-44,p.y+1,88*s.progress/4,4},ownerColor(s.occupant));
        }
    }
    if(g.drill){
        for(float z:{-3.f,5.f,14.f}){
            P mark{-25,z};XY where=cam(mark);
            if(!r.inset(54).contains(where))continue;
            ring(mark,.82f,cyan,2,.94f);
            art.circle(where,3,3,cyan);
            label({where.x,where.y+size*sy+19},L"右键试跑",cyan);
        }
        if(lead&&!lead->side&&lead->moving&&!lead->path.empty()){
            XY prev=cam(lead->p);
            for(auto waypoint:lead->path){
                XY end=cam(waypoint);art.line(prev,end,ink,3.6f,.63f);art.line(prev,end,good,1.86f);
                art.circle(end,4,4,good);prev=end;
            }
        }
    }
    if(!g.drill&&mode!=Mode::Protocol&&mode!=Mode::Airdrop&&lead&&(selected.size()==1||mode==Mode::Salvo)){
        float radius=lead->anchored?relayReach:lead->kind==K::Depot?8:lead->kind==K::Airfield||lead->kind==K::Shipyard?10:lead->range();
        if(mode==Mode::Salvo)radius=lead->aimKind()!=AimKind::None?skillReach(lead->aimKind()):globalSkill(lead->kind)?0:maxSkillRange(lead->kind);
        if(support(lead->kind)){
            radius=serviceRange(lead->kind);
            if(lead->order.type==Act::Follow)if(auto* buddy=g.find(lead->order.target)){
                art.line(cam(lead->p),cam(buddy->p),good,1.6f,.77f);
                ring(buddy->p,collider(buddy->kind)+.4f,good,1.75f,.78f);
            }
        }
        if(lead->kind==K::Hero&&!lead->wing()&&lead->cooldown==0)ring(lead->p,heroRadius,gold,1.66f,.85f);
        if(lead->servicing()&&!lead->side){
            radius=0;
            if(auto* airfield=g.find(lead->home);airfield&&airfield->side==lead->side){
                auto atPad=g.runway(*airfield);
                ring(atPad,2.62f,gold,1.72f,.91f);
                XY dest=cam(atPad,padHeight(airfield->faction)),source=cam(lead->p,lead->altitude);
                if(!lead->onPad()){
                    XY ray=dest-source;
                    float len=norm({ray.x,ray.y});
                    for(float n=0;n<len;n+=14)art.line(source+ray*(n/len),source+ray*(std::min(n+7.f,len)/len),gold,1.83f,.81f);
                    label(dest+XY{0,24},L"补给机场",gold);
                }
            }
        }
        if(lead->kind==K::Sapper||lead->kind==K::Engineer)ring(lead->p,8.f,good,1.24f,.48f);
        if(lead->kind==K::Warden&&lead->cooldown==0)ring(lead->p,overloadRadius,0xd5aaff,1.24f,.72f);
        if(lead->kind==K::Frigate||lead->kind==K::Seeker)
            ring(lead->p,lead->kind==K::Seeker?20.f:lead->skill>0?27.f:15.f,0x60f3cc,1.24f,.58f);
        if(radius>0){
            ring(lead->p,radius,lead->side?danger:cyan,1.44f,.65f);
            float nearLimit=mode==Mode::Salvo?(lead->aimKind()==AimKind::None?minSkillRange(lead->kind):0):lowRange(lead->kind);
            if(nearLimit>0)ring(lead->p,nearLimit,danger,1.4f,.93f);
        }
        if(lead->kind==K::MCV&&lead->ready()){
            P c=snapped(lead->p);
            Rect pad{cam(c).x-3.5f*size,cam(c).y-3*size*sy,7*size,6*size*sy};
            RGB valid=g.site(lead->side,K::Base,c,lead->id).empty()?good:danger;
            art.fill(pad,valid,.097f);art.stroke(pad,ink,3,.6f);art.stroke(pad,valid,1.58f);
        }
        if(lead->hasRally&&!lead->side){
            auto flag=lead->attackRally?gold:cyan;
            XY to=cam(lead->rally);art.line(cam(lead->p),to,flag,1.65f);
            label(to,lead->attackRally?L"攻移集结":L"集结",flag,12);
        }
    }
    if(mode==Mode::Landing&&inside&&lead){
        auto landing=g.landing(lead->kind,view.world(mouse));
        auto point=landing.valid()?landing.ground:view.world(mouse);
        RGB c=landing.valid()?good:danger;
        ring(point,2.5f,c,2.25f,.96f);
        if(landing.valid()){
            art.line(cam(lead->p,lead->altitude),cam(landing.approach),cyan,1.85f,.88f);
            art.line(cam(landing.approach),cam(point),good,2.24f);
            if(ship(lead->kind))ring(landing.approach,1.74f,cyan);
        }
        XY at=cam(point);
        label({at.x,at.y+size*2.5f*sy+24},landing.valid()?L"可卸载":L"无法卸载",c);
    }
    if(mode==Mode::Salvo&&inside&&lead&&lead->aimKind()!=AimKind::None){
        AimKind kind=lead->aimKind();
        P dest=view.world(mouse);
        if(kind==AimKind::Fort)dest=snapped(dest);
        auto* caster=casterAt(dest,hover);
        auto* emitter=caster?caster:lead;
        float rad=kind==AimKind::Flare?blastRadius(K::Scout):kind==AimKind::Fort?2.84f:impactSize(kind);
        bool attack=impactSize(kind)>0;
        if(attack)if(auto* t=g.contactAt(*emitter,dest,hover))dest=t->p;
        RGB tint=!caster?danger:attack?gold:good;
        ring(dest,rad,tint,2.4f,.98f);
        art.line(cam(emitter->p,emitter->altitude),cam(dest),tint,1.9f,.94f);
        bool risk=attack&&std::any_of(g.entities.begin(),g.entities.end(),[&](const Entity& e){
            return e.ready()&&!e.side&&e.id!=emitter->id&&!flying(e.kind)&&e.gap(dest)<=rad;
        });
        if(caster&&risk)warnFire(cam(dest),rad,L"爆炸范围内有友军",danger);
        else if(attack&&caster)warnFire(cam(dest),rad,L"确认后将在撞击时牺牲",tint);
        else if(!caster){
            auto why=g.skillIssue(*lead,dest,hover);
            label(cam(dest)+XY{0,35},why.empty()?L"技能尚未就绪":why,danger);
        }else label(cam(dest)+XY{0,44},kind==AimKind::Fort?g.blitz?L"构筑野战堡":L"构筑野战堡  $"+num(fortPrice):L"照明范围",tint);
    }else if(mode==Mode::Salvo&&inside&&lead&&wingHero(lead->kind,lead->faction)){
        P dest=view.world(mouse),dir=unit(dest-lead->p),offset=P{-dir.z,dir.x}*dashWidth;
        auto error=g.dashIssue(*lead,dest);
        RGB color=error.empty()?good:danger;
        for(float s:{-1.f,1.f})art.line(cam(lead->p+offset*s),cam(dest+offset*s),color,1.6f,.92f);
        art.line(cam(lead->p),cam(dest),color,2.1f,.95f);
        ring(dest,.81f,color,2.1f,.94f);
        label(cam(dest)+XY{0,31},error.empty()?L"突袭落点":error,color);
    }else if(mode==Mode::Salvo&&inside&&lead&&!globalSkill(lead->kind)){
        P centre=view.world(mouse);
        auto kind=lead->kind;
        float d=dist(lead->p,centre);
        bool legal=d<=maxSkillRange(kind)&&d>=minSkillRange(kind);
        if(kind==K::Mortar){
            bool risk=lead->wing()&&g.risksAllies(0,centre,kind,Hit::HE);
            ring(centre,lead->wing()?4.25f:smokeRadius,legal&&!risk?lead->wing()?gold:cyan:danger,2.4f);
            if(risk)warnFire(cam(centre),4.25f,L"燃烧区内有友军",danger);
        }
        else{
            auto hit=lead->spec().hit;
            float blast=munitionRadius(kind,hit);
            bool risk=g.risksAllies(0,centre,kind,hit,true,lead);
            RGB color=legal&&!risk?gold:danger;
            for(int shot=lead->burstCount();shot>0;--shot){
                P impact=centre+lead->burstOffset(shot,centre-lead->p);
                ring(impact,blast,color,1.25f,.72f);
                art.circle(cam(impact),2.75f,2.75f,color);
            }
            if(!legal||risk)warnFire(cam(centre),blast+1,!legal?L"超出技能射程":L"齐射可能误伤友军",color);
        }
    }
    if(lead&&!lead->side&&!g.drill&&(mode==Mode::Normal||mode==Mode::Ground)&&((inside&&(mode==Mode::Ground||ctrl))||lead->order.type==Act::Ground)){
        bool preview=inside&&(mode==Mode::Ground||ctrl);
        P aimAt=preview?view.world(mouse):lead->order.dest;
        float splash=0;
        bool available=false,risk=false,tooNear=false,tooFar=false,immobile=false;
        // Check each distinct blast in a mixed selection, even if the first
        // unit carries a rifle. A direct-fire unit alone poses no splash risk.
        std::array<bool,kinds> checked{};
        for(auto id:selected){
            auto* u=g.find(id);
            if(!u||u->side||!u->ready()||civic(u->kind))continue;
            if(!preview&&(u->order.type!=Act::Ground||!close(u->order.dest,aimAt,.1f)))continue;
            auto h=u->floorWeapon();
            if(h==Hit::None)continue;
            available=true;
            float d=dist(aimAt,u->p);
            tooNear|=d<lowRange(u->kind);
            tooFar|=d>u->range()&&!building(u->kind);
            immobile|=d>u->range()&&building(u->kind);
            if(checked[ix(u->kind)])continue;
            checked[ix(u->kind)]=true;
            splash=std::max(splash,munitionRadius(u->kind,h));
            risk|=g.risksAllies(0,aimAt,u->kind,h);
        }
        XY spot=cam(aimAt);
        if(available&&r.inset(-12).contains(spot)){
            RGB c=risk||immobile?danger:gold;
            ring(aimAt,std::max(12/size,splash),c,1.75f);
            for(float sign:{-1.f,1.f}){
                art.line(spot+XY{4*sign,0},spot+XY{17*sign,0},c,2);
                art.line(spot+XY{0,4*sign},spot+XY{0,17*sign},c,2);
            }
            const wchar_t* tip=risk?L"友军在爆炸范围内":immobile?L"超出炮塔射程":tooNear?L"射程盲区，部队将后撤":tooFar?L"部队将进入射程":L"强制攻击地面";
            warnFire(spot,splash,tip,c);
        }
    }
    if(mode==Mode::Engineering&&hovered&&lead&&building(hovered->kind)){
        bool legal=g.engineerIssue(*lead,*hovered).empty();
        art.line(cam(lead->p),cam(hovered->p),legal?good:danger,2.1f,.92f);
    }
    for(const auto& eng:g.entities)if(eng.alive&&eng.order.type==Act::Engineer&&g.shown(eng)){
        if(auto* b=g.find(eng.order.target);b&&g.shown(*b)){
            float duration=b->side!=eng.side?4.f:2.f;
            RGB tint=eng.side?danger:good;
            if(eng.work>0){
                XY point=cam(b->p,b->top());
                point.y-=size*sy*b->spec().depth*.36f+39;
                label({point.x,point.y-16},b->side!=eng.side?L"接管中":L"抢修中",tint);
                art.fill({point.x-52,point.y-2,104,7},ink);
                art.fill({point.x-50,point.y,100*bound(eng.work/duration,0.f,1.f),3},tint);
            }else if(lead==&eng)art.line(cam(eng.p),cam(b->p),tint,1.8f,.85f);
        }
    }
    // Explicitly queued goals only. No scripted lanes are drawn on the battlefield.
    if(lead&&!lead->side&&lead->order.type==Act::Unload){
        auto& o=lead->order;
        ring(o.dest,2.5f,good,1.67f,.87f);
        art.line(cam(lead->p,lead->altitude),cam(o.approach),cyan,1.53f,.7f);
        art.line(cam(o.approach),cam(o.dest),good,2.21f);
        label(cam(o.dest),L"卸载点",good,12);
    }
    // Keep health, ownership and selection visible through overlapping explosions.
    drawRoute(false);
    for(auto& e:g.entities)if(e.alive&&g.shown(e)){
        bool pick=std::find(selected.begin(),selected.end(),e.id)!=selected.end();
        bool over=hover==e.id;
        XY at=cam(e.p,e.altitude);
        if(!r.inset(-170).contains(at))continue;
        auto& info=e.spec();
        RGB c=e.commandGroup==Detachment::South?0x58eda2:e.commandGroup==Detachment::Occupation?0xffa134:
            e.side?danger:pick?good:cyan;
        bool b=building(e.kind);
        if(e.courier()){
            XY pos=cam(e.p,e.top());
            float top=pos.y-size*sy*3.4f;
            label({pos.x,top-19},e.occupied?L"海燕   ·   机上 "+num(e.occupied)+L" 人":L"海燕   ·   投放完毕",c,13);
            art.fill({pos.x-46,top,92,6},ink);
            art.fill({pos.x-45,top+1,90*e.ratio(),4},e.ratio()<.24f?gold:c);
            if(pick||over)art.circle(at,size*4.15f,size*sy*4.15f,c,2,.84f);
            continue;
        }
        if(e.parading&&g.expert.parades&&close(e.p,g.expert.square,13))ring(e.p,.73f,0xffac77,1.65f,.89f);
        if(e.capturedDesign&&building(e.kind)&&size>=9)label(cam(e.p,e.top()+1.2f),L"缴获图纸",gold,13);
        if(e.kind==K::Hero){
            ring(e.p,1.02f,gold,1.53f,.82f);
            if(size>8)ring(e.p,1.22f,e.side?danger:cyan,1.24f,.62f);
        }
        if(pick||over){
            RGB outline=over&&!pick&&!e.side?paper:c;
            if(b){
                float x=info.width*size+7,y=info.depth*size*sy+7;
                Rect br{at.x-x/2,at.y-y/2,x,y};art.stroke(br,ink,4,.66f,3);art.stroke(br,outline,2,1,3);
            }else if(flying(e.kind)){
                float width=(collider(e.kind)+.51f)*size;
                XY ground=cam(e.p);
                art.line(at,ground,outline,1.15f,.66f);
                art.circle(ground,4,3,outline,1.35f);
                art.circle(at,width,width*sy,ink,3.8f,.62f);
                art.circle(at,width,width*sy,outline,1.9f);
            }else ring(e.p,collider(e.kind)+(infantry(e.kind)?.22f:.36f),outline,2);
        }
        const bool distant=size<8.5f&&!g.drill;
        float width=(b?info.width:e.kind==K::Hero?2.36f:infantry(e.kind)?1.14f:2.f)*size;
        float wide=distant?bound(width,b?18.f:8.f,b?34.f:16.f):bound(width,b?52.f:14.f,b?98.f:54.f);
        float y=cam(e.p,e.top()).y-(b?size*sy*info.depth*.36f:collider(e.kind)*size*.57f)-7;
        bool damaged=e.ratio()<.999f;
        bool needsMeter=e.disarmed>0||e.marked>0||e.repair||e.cargo||e.occupied||e.harvest>0||!e.ready()||fixedWing(e.kind);
        bool showHealthy=needsMeter||(!crowdedBattle&&e.side&&size>15);
        if(!(mode==Mode::Site&&b&&!damaged&&e.ready())&&(pick||over||e.kind==K::Hero||(distant?damaged&&e.ratio()<.35f:damaged||showHealthy))){
            float hh=distant?2.5f:pick||b?5.f:3.2f;
            Rect hp{at.x-wide*.5f,y,wide,hh};art.fill(hp.inset(-1.25f),ink,.93f);
            art.fill({hp.x,hp.y,hp.w*e.ratio(),hp.h},e.ratio()<.24f?0xffad38:c);
            if(!e.queue.empty()||!e.ready()||e.harvest>0){
                float ratio=e.transform>0?1-e.transform/3:e.deploy>0?1-e.deploy/1.1f:
                    e.harvest>0?e.harvest/(timeStep*(e.cargo?unloadTicks:loadTicks)):e.queue.front().fraction;
                art.fill({hp.x-1,y+hh+1,wide+2,4},ink);
                art.fill({hp.x,y+hh+2,wide*bound(ratio,0.f,1.f),2},gold);
                if(e.kind==K::Base&&e.queue.size()==2){
                    art.fill({hp.x-1,y+hh+5,wide+2,4},ink);
                    art.fill({hp.x,y+hh+6,wide*e.queue.back().fraction,2},cyan);
                }
            }
            if(transport(e.kind)&&e.occupied>0){
                int seats=capacity(e.kind);float bw=wide/seats;
                for(int i=0;i<seats;i++)art.fill({hp.x+i*bw,y+hh+2,bw-1,3.5f},i<e.occupied?gold:ink);
            }
            if(e.roundLimit()&&!e.side&&!distant){
                art.fill({hp.x-1,y+hh+1,wide+2,5},ink);
                float ammo=e.flight==Flight::Loading?e.resupply/serviceTime(e.kind):float(e.rounds)/e.roundLimit();
                art.fill({hp.x,y+hh+2,wide*ammo,3},e.servicing()?cyan:gold);
                if(e.flight==Flight::Ready)for(int j=1;j<e.roundLimit();j++)art.fill({hp.x+j*wide/e.roundLimit()-.7f,y+hh+2,1.4f,3},ink);
            }
            if(e.cargo>0)art.fill({hp.x,y-5,wide,3},gold);
            if(!distant&&e.stars()>0){
                const int stars=e.stars();
                const float spacing=pick||over?11.f:8.5f;
                art.fill({hp.x-spacing*stars-2,hp.y+(hh-spacing)*.5f-1,spacing*stars+1,spacing+2},ink,.88f,2);
                for(int j=0;j<stars;j++)rankStar(art,{hp.x-1.5f-spacing*(j+.5f),hp.y+hh*.5f},spacing*.5f,gold);
            }
            if(e.skill>0||e.marked>0||e.slowed>0||e.repair||e.disarmed>0||e.smoked||e.hiddenSub()){
                RGB st=e.disarmed>0?0xd39bff:e.marked>0?danger:e.slowed>0?gold:e.smoked||e.hiddenSub()?cyan:good;
                art.circle({hp.right()+6,y+1},4,4,ink);art.circle({hp.right()+6,y+1},2.8f,2.8f,st);
            }
        }
        bool emblem=b&&!g.drill&&!civic(e.kind)&&e.kind!=K::Wall&&!distant;
        if(emblem&&size<13&&!command(e.kind)&&!over&&!pick){
            facilityMark(art,e.kind,{at.x,y-12},18);
        }
        if(g.drill){
            std::wstring tag=info.shortName;
            if(e.side&&lead&&!lead->side){
                bool ok=lead->canCrush(e);
                tag+=ok?L"   可碾压":L"   绕行";
                label({at.x,y-(e.kind==K::Medic?11.f:20.f)},tag,ok?good:danger,13);
            }else label({at.x,y-(e.kind==K::Hauler&&!e.side?33.f:20.f)},tag,e.side?danger:cyan,13);
        }else if(over||(mode!=Mode::Site&&(command(e.kind)||(!distant&&(e.kind==K::Hero||(!e.side&&pick&&e.roundLimit())||!e.ready()||(b&&(pick||(size>=13&&e.kind!=K::Wall)))))))){
            std::wstring title=info.shortName;
            if(command(e.kind))title=(spectator?(e.side?L"红方":L"蓝方"):(e.side?L"敌方":L"己方"))+title;
            if(e.commandGroup==Detachment::South)title=std::wstring(L"友军 · ")+info.shortName;
            if(e.portHQ())title=L"北港指挥部 · 工程师接管";
            if(e.kind==K::Hero)title=std::wstring(L"★ ")+title;
            if(e.roundLimit()&&!e.side)title=g.flightStatus(e);
            if(e.kind==K::Airfield&&!e.side&&(pick||over||size>=18))title+=e.slots>=hangarSlots?L"  机位已满":L"  有空位";
            if(e.transform>0)title=e.kind==K::MCV?L"展开中":L"收起中";
            if(over&&e.portHQ()&&std::any_of(selected.begin(),selected.end(),[&](Id id){
                auto* person=g.find(id);return person&&person->playerOwned()&&person->kind==K::Engineer;
            }))title=L"北港指挥部  ·  右键接管";
            else if(over&&b&&lead&&!lead->side&&lead->kind==K::Engineer&&(mode==Mode::Engineering||selected.size()==1)){
                auto why=g.engineerIssue(*lead,e);
                title+=L"  ·  ";title+=why.empty()?(e.side?L"可接管":L"可抢修"):why;
            }else if(over&&e.side&&lead&&!lead->side){
                int count=0;
                for(auto id:selected)if(auto* a=g.find(id);a&&g.eligible(*a,e))count++;
                if(mode==Mode::Crush)title+=lead->canCrush(e)?L"  ·  可碾压":L"  ·  不可碾压";
                else if(selected.size()>1&&count>0)title+=count==int(selected.size())?L"  ·  可集火":L"  ·  部分可攻击";
                else if(count&&lead->silenced())title+=L"  ·  暂时停火";
                else if(count){
                    Hit weapon=lead->weapon(info.armor);
                    if(weapon!=Hit::None){
                        int effect=damageTable[int(weapon)][int(e.protection(weapon))];
                        if(g.interceptionRisk(*lead,e,weapon))
                            title+=lead->kind==K::Tank?L"  ·  敌方拦截网，F 换主炮":L"  ·  飞弹可能被拦截";
                        else title+=L"  ·  "+std::wstring(hitNames[int(weapon)])+(effect>=120?L"克制":effect<65?L"受阻":L"有效");
                    }
                    if(lead->canCrush(e))title+=L"  ·  可碾压";
                }else title+=lead->canCrush(e)?L"  ·  可碾压":L"  ·  武器不匹配";
            }
            if(transport(e.kind)&&!e.side){
                if(over&&lead&&seatCost(e.kind,lead->kind)>0)title+=L"  ·  右键登乘";
                else title+=e.occupied>=capacity(e.kind)?L"  满载":e.occupied?L"  仍有空位":L"  空载";
            }
            if(over&&!e.side&&lead&&lead->id!=e.id&&assists(lead->kind,e.kind))title+=L"  ·  右键跟随";
            if(e.shield>0&&(over||pick))title+=L"  ·  壁垒";
            if(e.smoked&&(over||pick))title+=L"  ·  烟幕";
            if(e.disarmed>0&&(over||pick||command(e.kind)))title+=L"  ·  电磁封锁";
            if(emblem&&title.size()<10){
                const float span=33+13.f*title.size();
                Rect plate{at.x-span*.5f,y-26,span,22};
                art.fill(plate,ink,.91f,4);
                facilityMark(art,e.kind,{plate.x+11,plate.y+11},20);
                art.text(title,{plate.x+22,plate.y,span-22,22},12.7f,e.side?0xffba9e:paper,true,Align::Center);
            }else label({at.x,y-15},title,e.side?0xffab94:e.kind==K::Hero?gold:0xade5ff,12.5f);
        }
    }
    // One carpet strike can trigger many simultaneous salvage payments.
    // Limit the readout in world space as well as on the zoomed-out map.
    std::array<XY,2> receipts{};
    int receiptCount=0;
    for(auto& f:g.effects){
        if(f.kind!=Fx::Income&&f.kind!=Fx::Promotion)continue;
        if(!g.visible(f.a)&&!g.visible(f.b))continue;
        float t=bound((g.clock+tween()*timeStep-f.begin)/f.life,0.f,1.f);
        XY p=cam(f.a,f.h);
        switch(f.kind){
        case Fx::Income:{
            if(f.side&&!spectator)break;
            XY at{p.x,p.y-35-32*t};
            if(receiptCount==int(receipts.size())||!r.inset(12).contains(at))break;
            if(receiptCount&&std::abs(receipts[0].x-at.x)<std::max(198.f,14*size)
                &&std::abs(receipts[0].y-at.y)<std::max(110.f,12*size*sy))break;
            receipts[receiptCount++]=at;
            label(at,std::wstring(spectator?(f.side?L"红方  +":L"蓝方  +"):L"+")+num(f.value),gold,14);
            break;
        }
        case Fx::Promotion:label({p.x,p.y-30-32*t},f.value==3?L"晋升三星":f.value==2?L"晋升二星":f.value==1?L"晋升一星":L"晋升",gold,13);break;
        default:break;
        }
    }
    // Keep the tactical messages above units even with many strikes in progress.
    for(auto& [box,title,tint,progress]:battleCaptions){
        bool guiding=progress>=0;
        art.fill(box,ink,guiding?.95f:.88f,4);
        if(guiding)art.stroke(box,tint,1,1,4);
        art.text(title,box,guiding?15.f:13.5f,tint,true,Align::Center);
        if(guiding)art.fill({box.x+3,box.bottom()-3,(box.w-6)*progress,2},tint);
        else art.fill({box.x+4,box.bottom()-2,box.w-8,1.5f},tint);
    }
    for(auto& m:markers){
        float t=wall-m.when;ring(m.pos,.48f+1.45f*t,m.color,2.24f,1-t);
        art.circle(cam(m.pos),3,3,m.color,0,1-t);
    }
    if(fireNotice)label(fireNoticeAt,fireNotice,fireNoticeColor,14);
    if(drag==Drag::Select&&dragMoved){
        Rect box{std::min(anchor.x,mouse.x),std::min(anchor.y,mouse.y),std::abs(anchor.x-mouse.x),std::abs(anchor.y-mouse.y)};
        art.fill(box,good,.17f);art.stroke(box,ink,2.8f,.63f);art.stroke(box,good,1.5f);
    }
    art.gradient({0,62,r.w,87},ink,ink,.27f,0);
    art.gradient({0,h()-84,r.w,84},ink,ink,0,.33f);
    if(norm2(panIntent)>.01f){
        auto arrow=[&](XY at,XY dir){
            XY across{dir.y,-dir.x};
            for(float w0:{0.f,7.f}){
                XY tip=at-dir*w0;
                for(float side:{-1.f,1.f}){
                    XY tail=tip-dir*7+across*(9*side);
                    art.line(tail,tip,ink,5,.82f);
                    art.line(tail,tip,cyan,2.5f,.97f-w0*.055f);
                }
            }
        };
        if(std::abs(panIntent.x)>.1f)arrow({panIntent.x>0?r.right()-9:9.f,r.center().y},{panIntent.x>0?1.f:-1.f,0});
        if(std::abs(panIntent.z)>.1f)arrow({r.center().x,panIntent.z>0?r.bottom()-9:r.y+9},{0,panIntent.z>0?1.f:-1.f});
    }
    if(spectator)return;
    if(g.drill)drawMini();
    float navigationY=campaign?missionPanel().bottom()+7:lesson?tutorialPanel().bottom()+7:76.f;
    button({15,navigationY,92,36},L"全图  T",Op::Fit,0,false,L"缩放到整个战场",14);
    button({114,navigationY,89,36},view.elevation>1.4f?L"斜俯视":L"正俯视",Op::Angle,0,false,L"切换相机角度",14);
    if(!g.drill){
        button({15,navigationY+43,92,34},L"基地  H",Op::Home,0,false,L"H 回基地，Ctrl + H 选中并轮换基地车和指挥部",13);
        button({114,navigationY+43,89,34},L"全军  F2",Op::All,0,false,L"选择全部作战单位，不包括基地车和矿车",13);
    }
    drawStrategy();
    drawProtocolRail();
    if(!g.drill)drawSquads();
    std::wstring instructions;
    if(siteTool())instructions=std::wstring(mode==Mode::Sell?L"出售":L"维修")+L"    左键点己方建筑    Shift 连续操作    右键取消";
    else if(mode==Mode::Airdrop)instructions=L"左键指示空投点    红圈为敌方防空范围    右键取消";
    else if(mode==Mode::Protocol)instructions=std::wstring(protocolSpec(supportId).name)+L"    左键指定战场或小地图    右键取消";
    else if(mode==Mode::Site)instructions=placement==K::Wall?L"左键拖动连建    松开确认    按段计费    右键取消":
        std::wstring(siteOrder()&&siteOrder()->fraction<1?L"提前选址 · 完工自动部署   ":L"放置   ")+profile(placement).shortName+
        (placement==K::Refinery?L"   点击金矿或标记地基":L"   Alt 吸附附近空位")+L"    右键取消";
    else if(mode==Mode::Engineering)instructions=L"左键指定中立设施或建筑    接管敌方或抢修己方    右键取消";
    else if(mode==Mode::Ground)instructions=L"左键指定落点，持续开火    爆炸可能误伤友军    右键取消";
    else if(lead&&lead->order.type==Act::Ground)instructions=L"持续攻击地面    X 停火    Ctrl + 右键更换落点";
    else if(mode==Mode::Advance)instructions=lead&&building(lead->kind)?L"攻移集结    在战场或小地图上指定新兵的目标地点":L"攻击移动    左键指定位置，沿途接战    Shift 连点";
    else if(mode==Mode::Patrol)instructions=L"巡逻    左键设点，Shift 连点构成环线    退格撤销路点";
    else if(mode==Mode::Crush)instructions=L"碾压    点击目标或地面，等级不足时避让";
    else if(mode==Mode::Landing&&lead)instructions=lead->kind==K::Lift?L"机降    左键选择陆地，右键取消":L"登陆    左键选择岸边陆地，登陆艇将自动靠岸";
    else if(mode==Mode::Salvo&&lead&&globalSkill(lead->kind))
        instructions=std::wstring(lead->spec().action)+L"    左键点战场或小地图    右键取消";
    else if(mode==Mode::Salvo&&lead)instructions=std::wstring(lead->spec().action)+
        (lead->aimKind()==AimKind::Rush||lead->aimKind()==AimKind::Dive?L"    左键指定可见敌军    撞击会误伤友军    右键取消":
             lead->aimKind()==AimKind::Fort?L"    左键选择附近空地    完工时扣款    右键取消":L"    左键指定圈内位置    右键取消");
    else if(lead&&lead->committing())instructions=L"已锁定目标    X 中止突击";
    else if(lead&&lead->order.type==Act::BuildFort)instructions=L"构筑工事中    X 取消作业，不扣款";
    else if(lead&&!lead->side&&lead->order.type==Act::Patrol)instructions=L"循环巡逻    P + Shift 加点    退格撤点    X 停止";
    else if(shift&&lead&&!lead->side&&!building(lead->kind))instructions=L"Shift 右键追加指令    退格撤销最后一个路点";
    else if(lead&&!lead->side&&productionSite(lead->kind)&&lead->kind!=K::Refinery)instructions=lead->reinforce?
        L"右键设置集结点    X 撤旗    右键编队栏改派增援":L"右键设置集结点    右键编队栏让新兵自动入队";
    else if(g.drill)instructions=L"选中载具后查看可碾压目标    H 回到演练区     F4 重置";
    else if(!g.started)instructions=lead&&lead->kind==K::MCV&&!lead->side?L"基地车已选中    按 F 展开基地，或右键移动":L"选中蓝色基地车，按 F 展开基地";
    else if(auto* f=finished())instructions=std::wstring(profile(f->queue[f->readyKit()].kind).name)+L" 已就绪    Enter 选址，放好后返回";
    else if(!g.blitz&&!g.count(0,K::Refinery,true)&&g.first(0,K::Base))instructions=L"先预制精炼厂    放在金矿旁的金色地基上";
    else if(!g.sides[0].online())instructions=L"电力不足    炮塔停火，生产减速";
    else if(lead&&lead->kind==K::MCV)instructions=L"按 F 在脚下展开基地，绿色区域可部署";
    else if(lead&&!lead->side&&transport(lead->kind)&&selected.size()==1)
        instructions=g.reservedSeats(*lead)?L"部队正在登乘，请保持运输单位待命":lead->order.type==Act::Unload?L"部队运送中    X 取消卸载":
            lead->occupied?L"按 F 再点击目的地，运输单位自动卸载":lead->kind==K::Lift?L"选中步兵，右键运输机登机":L"选中步兵或作战车辆，右键登陆艇登艇";
    else if(lead&&!lead->side&&lead->kind==K::Hauler)instructions=lead->anchored?L"施工信标已展开    F 收起":L"右键接替空缺金矿    F 展开施工信标";
    else if(lead&&!lead->side&&selected.size()==1){
        if(magazine(lead->kind)&&lead->flight==Flight::Stranded)
            instructions=L"重建机场后自动返回    空舱时可右键撤离";
        else if(magazine(lead->kind)&&lead->servicing())
            instructions=L"自动补给中    右键预定后续目标，X 取消后续任务";
        else if(lead->kind==K::Tank&&lead->alternate)
            instructions=std::wstring(lead->wing()?L"反甲导弹":L"短程榴弹")+L"已装填    F 切回穿甲主炮";
        else if(lead->transform>0)instructions=lead->kind==K::MCV?L"正在展开指挥部":L"正在收起指挥部";
        else if(!building(lead->kind)&&lead->spec().action&&*lead->spec().action){
            instructions=std::wstring(L"F  ")+lead->spec().action+L"    "+fieldHint(lead->kind,lead->faction);
            if(instructions.size()>40)instructions=fieldHint(lead->kind,lead->faction);
        }
    }
    if(!instructions.empty()&&(mode!=Mode::Normal||g.drill||(!lesson&&!campaign&&(!g.started||finished()||largeRadar||g.clock<35))))label({r.w*.5f+54,h()-(g.drill?81:133)},instructions,gold,largeRadar?13.3f:14.5f);
    if(hovered&&hovered->side&&!building(hovered->kind)&&mode==Mode::Crush)
        ring(hovered->p,collider(hovered->kind)+.6f,lead&&lead->canCrush(*hovered)?good:danger);
    float y=91;
    for(auto& missile:g.missions)if(missile.side){
        // This warning stays accessible even if unit notifications arrive.
        Rect callout{r.w*.52f-207,y-16,414,43};
        const float remaining=bound(missile.start+missile.duration-g.clock,0.f,missile.duration);
        art.fill(callout,callout.contains(mouse)?0x722e2b:0x461d24,.975f,5);
        art.stroke(callout,danger,1.6f,.96f,5);
        art.fill({callout.x+4,callout.bottom()-5,(callout.w-8)*remaining/missile.duration,3},danger);
        art.portrait(missile.kind,livery(1),{callout.x+4,callout.y,49,39});
        bool own=missile.exhibition&&missile.kind==K::Orbital;
        art.text(own?L"敌军锁定己方基地":L"敌方"+std::wstring(profile(missile.kind,1).shortName)+L"来袭",{callout.x+59,callout.y,172,38},16,paper,true);
        art.text(remaining<1.5f?L"快撤离":L"引导中",{callout.x+235,callout.y,75,38},17,gold,true);
        art.text(L"点击定位",{callout.x+307,callout.y,103,38},14,paper,true,Align::Center);
        zone(callout,Op::ShowStrike,missile.source,1,L"定位打击中心，迅速疏散机动部队或打断敌方引导");
        y+=50;
    }
    float noticeX=campaign?std::max(r.w*.52f,(r.w+missionPanel().right())*.5f):lesson?std::max(r.w*.52f,(r.w+tutorialPanel().right())*.5f):r.w*.52f;
    for(auto& m:g.messages){
        if(mode==Mode::Site&&m.tone!=2)continue;
        if(mode!=Mode::Site&&m.tone!=2&& &m!=&g.messages.back())continue;
        label({noticeX,y},m.text,m.tone==1?good:m.tone==2?danger:paper,14);
        y+=29;
    }
    drawSiteCursor();
    if(wall<toastUntil)label({noticeX,y},toast,toastTone==2?danger:toastTone==1?good:paper,14);
}
}
