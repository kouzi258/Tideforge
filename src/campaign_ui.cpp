#include "app.hpp"

namespace forge {
namespace {
struct Entry {
    const Rule* stats;
    const wchar_t *title,*purpose,*tactics;
    float scale,focus;
};
constexpr Entry entries[]={
    {&courierRule,L"海燕运输机",L"高速空投",L"岚翼用海燕突袭北港。夺回指挥部后，按 Alt + V 指定中岛北部的空投区。",.89f,1.21f},
    {&drumRule,L"燃油桶",L"可引爆目标",L"击中一只油桶能引爆附近的油桶。等敌军着陆后再开火，注意把己方地面部队撤到爆炸范围外。",2.86f,2.56f},
    {&portBuildings[0],L"海关钟楼",L"可驻扎建筑",L"钟楼靠近西岸指挥部。守军能从窗口射击，建筑遭到集火时，可提前按 F 撤出。",.92f,2.32f},
    {&portBuildings[1],L"渔港货栈",L"可驻扎建筑",L"港区阻击开局已选中三名防空兵，右键货栈就能进驻。把另外三个位置留给对地步兵。",1.f,2.14f},
    {&portBuildings[2],L"渡轮客站",L"可驻扎建筑",L"北港的客站能掩护登陆队。将步枪兵与火箭兵一起派进去，能同时对付空降步兵和装甲车。",1.f,2.16f}
};
static_assert(std::size(entries)==int(Special::Terminal));
std::wstring timestamp(int ticks){
    int s=std::max(0,ticks+19)/20;
    return num(s/60)+L":"+(s%60<10?L"0":L"")+num(s%60);
}
void aircraft(std::vector<Instance>& list,int side,P p,float height,float yaw,float phase,
              float flash=0,float bank=0,float pitch=0,float scale=1){
    auto pos=art::V{p.x,height,p.z};
    auto size=art::V{scale,scale,scale};
    list.push_back({Art::courier+side,pos,yaw,size,Mat::Solid,flash,bank,pitch});
    for(float sign:{-1.f,1.f}){
        // Apply the hull's roll, pitch and yaw before spinning each airscrew on its own axis.
        auto z=sign*1.84f;
        float y=1.22f*std::cos(bank)-z*std::sin(bank);
        z=1.22f*std::sin(bank)+z*std::cos(bank);
        float x=1.71f*std::cos(pitch)-y*std::sin(pitch);
        y=1.71f*std::sin(pitch)+y*std::cos(pitch);
        auto at=pos+art::V{x*std::cos(yaw)+z*std::sin(yaw),y,z*std::cos(yaw)-x*std::sin(yaw)}*scale;
        list.push_back({Art::propeller,at,yaw,size,Mat::Solid,flash,bank+sign*phase,pitch});
    }
}
}
void App::collectCampaign(){
    if(page==Page::Models){
        auto scale=entries[missionModel].scale;
        figures.push_back({Art::studio,{0,0,0},spin*.2f});
        if(missionModel==0)aircraft(figures,paint,{},.13f,spin,wall*19,0,0,0,scale);
        else{
            int mesh=missionModel==1?Art::drum:Art::port+3*(missionModel-2)+(pose?paint+1:0);
            figures.push_back({mesh,{0,.01f,0},spin,{scale,scale,scale}});
        }
        return;
    }
    if(page==Page::Menu){
        bool hold=chapterIndex!=int(Chapter::Strike);
        figures.push_back({Art::port+(hold?0:6),{51.2f,.01f,-9.4f},-.14f});
        figures.push_back({Art::port+3,{43.95f,.01f,-9.4f},-.11f});
        for(P at:std::initializer_list<P>{{51,-4.2f},{49.2f,-3.57f},{51.5f,-2.36f}})
            figures.push_back({Art::drum,{at.x,.01f,at.z}});
        addObject(hold?K::Flak:K::Tank,0,{46,-3},-.35f,hold?-1.69f:-.35f);
        addObject(hold?K::Skyguard:K::Rocket,0,{47.4f,-.54f},-.16f);
        addObject(K::Rifle,0,{49.65f,-.5f},-.46f);
        addObject(K::Frigate,0,{56.9f,-9.8f},-1.56f,-1.67f,0,Mat::Solid,0,1,1,-.58f);
        aircraft(figures,hold?1:0,{48.65f+.35f*std::sin(wall*.42f),-2.57f},9.68f+.12f*std::cos(.76f*wall),
                 hold?-2.55f:-.72f,wall*22,0,.11f*std::sin(.82f*wall),.036f,1.18f);
        return;
    }
    auto& g=sim();
    if(campaign->north)if(auto* port=g.find(campaign->north->portHQ);port&&port->kind==K::Base&&g.shown(*port)){
        int flag=port->commandGroup==Detachment::White?0:port->side==1?1:2;
        figures.push_back({Art::standard+flag,{port->p.x+3.23f,0,port->p.z+2.45f},.29f+.12f*std::sin(4.3f*timeOfDay)});
    }
    for(auto& route:campaign->flights)if(auto* u=g.find(route.plane)){
        P p=popup()?u->p:u->previous+(u->p-u->previous)*tween();
        auto flash=bound(1-(g.clock+tween()*timeStep-u->lastHit)/.18f,0.f,1.f)*.68f;
        aircraft(figures,u->side,p,u->altitude,u->yaw,(g.clock+tween()*timeStep)*23,flash,
            .042f*std::sin((g.frame+tween())*.085f),u->occupied?.018f:.055f);
    }
    for(auto& chute:campaign->chutes){
        auto& u=g.entities[chute.soldier-1];
        float t=bound((g.frame-chute.start+tween())/Campaign::descent,0.f,1.f);
        float sway=std::sin(t*pi*2+u.id)*std::sin(t*pi);
        P p=chute.exit+(chute.land-chute.exit)*(1-(1-t)*(1-t))+P{0,.49f*sway};
        float y=(Campaign::height+.45f)*(1-t)*(1-.27f*t);
        figures.push_back({Art::part(u.kind,livery(u.side)),{p.x,y,p.z},u.yaw,{1,1,1},Mat::Solid,0,.12f*sway});
        float open=bound(t*5.f,.08f,1.f);
        figures.push_back({Art::canopy+u.side,{p.x,y,p.z},u.yaw,{open,.42f+.58f*open,open},Mat::Solid,0,.12f*sway});
    }
    for(auto& debris:campaign->wrecks){
        float t=(g.frame-debris.start+tween())/22;
        float dir=debris.side?-1.f:1.f;
        for(int i=0;i<13;i++){
            float age=.035f*i;
            if(t<age)break;
            float v=t-age;
            auto at=debris.point+P{dir*(7.f*v-.69f),.4f*std::sin(i*5.2f)};
            auto screen=view.project(at,debris.altitude*(1-v*v)+.86f+age*3.5f);
            float radius=view.zoom*(.4f+age*2);
            particles.glow(screen,radius*1.9f,radius*1.8f,0x271b19,.72f*(1-age));
            if(i<5)particles.glow(screen,radius,radius,0xff8625,.95f-.17f*i);
        }
        aircraft(figures,debris.side,debris.point+P{dir*7.f*t,0},debris.altitude*(1-t*t),
            debris.side?pi:0,g.clock*14,.34f*(1-t),dir*t*2.32f,-t*.87f,1-.35f*t);
    }
}

void App::resetCampaign(){
    if(!campaign)return;
    campaign.reset();campaignSave.reset();
    game=std::make_unique<Game>(difficulty,mist);
}
void App::campaignHub(){
    closeDuel();lesson.reset();resetCampaign();matchError.clear();editFunds(false);
    display.prepareCampaign();
    page=Page::Menu;front=FrontPanel::Campaign;menuCursor=7;
    selected.clear();dialog(Overlay::None);resetInput();layout();
}
void App::startCampaign(Chapter chapter){
    closeDuel();lesson.reset();matchError.clear();editFunds(false);
    display.prepareCampaign();
    chapterIndex=int(chapter);
    campaign=std::make_unique<Campaign>(chapter,northLevel<0?difficulty:northLevel);
    game=campaign->make();
    resetMatchScreen();
    if(campaign->north){
        northCamera();saveCampaign();sound(Cue::Ready);return;
    }
    choose(campaign->guard);
    production=1;infantryTab=campaign->defend();
    view.elevation=.91f;
    setView(campaign->defend()?P{-22,6}:P{6,1},std::min(view.area.w/68.f,view.area.h/55.f));
    saveCampaign();sound(Cue::Ready);
}
void App::saveCampaign(){
    campaign->savePoint=false;campaign->checkpointFrame=sim().frame;
    campaignSave=std::make_unique<CampaignSnapshot>(sim(),*campaign,view,selected,sites);
    campaignSave->simulation.sounds.clear();
}
void App::retryCampaign(){
    if(!campaignSave){startCampaign(campaign->chapter);return;}
    auto& save=*campaignSave;
    game=std::make_unique<Game>(save.simulation);
    *campaign=save.script;campaign->folded=false;
    resetMatchScreen();
    if(cinematic()){northCamera();return;}
    view.elevation=save.camera.elevation;
    setView(save.camera.center,save.camera.zoom);
    sites=save.pins;choose(save.selection);
    message(L"已返回检查点    "+timestamp(sim().frame),1);
}
void App::focusMission(){
    northTrack=false;
    P goal=campaign->objective(sim());
    largeRadar=false;
    setView(goal,std::min(view.area.w/44.f,view.area.h/36.f));
    markers.push_back({goal,gold,wall});
}
void App::callFlight(){
    if(mode==Mode::Airdrop){cancelMode();return;}
    auto why=campaign->dropIssue(sim());
    if(!why.empty()){message(why,2);sound(Cue::Reject,.65f);return;}
    if(campaign->north&&campaign->north->blackOut&&!largeRadar&&
        !view.area.contains(view.project(NorthMission::power)))northOrder();
    cancelMode();toastUntil=0;mode=Mode::Airdrop;
}

void App::previewMission(int index){
    if(!campaign&&front!=FrontPanel::Campaign)return;
    if(index<0||index>=int(std::size(entries)))return;
    bool enter=page!=Page::Models;
    if(enter){
        priorPage=page;priorOverlay=overlay;overlay=Overlay::None;
        page=Page::Models;
        paint=current()?std::max(0,current()->side):chapterIndex==int(Chapter::Strike)?0:1;
        cancelMode();layout();
    }
    missionModel=index;buttons.clear();
    pose=enter&&current()&&portBuilding(current()->feature)&&current()->side>=0;
    spin=missionModel==0?-.76f:.46f;
    pitch=missionModel==0?.58f:.47f;modelZoom=1;modelTurn=wall+2.5f;
}
float App::missionModelFocus()const{return entries[missionModel].focus;}
void App::drawMissionModels(){
    const auto& entry=entries[missionModel];
    auto& spec=*entry.stats;
    float side=w()-368,x=side+24;
    art.fill({0,0,w(),62},ink);logo({20,15},32);
    art.text(L"危港行动    /    战役图鉴",{72,6,404,48},22,paper,true);
    button({w()-163,11,141,40},L"返回    Esc",Op::Back);
    art.fill({side,62,368,h()-62},0x0d202c);art.line({side,62},{side,h()},trim);
    art.text(L"战役专属    /    0"+num(missionModel+1),{x,98,318,31},15,gold,true);
    art.text(spec.name,{x,142,322,53},30,paper,true);
    art.text(entry.purpose,{x,193,322,35},17,subtle);
    auto stat=[&](int i,const wchar_t* label,std::wstring_view text){
        float y=254.f+50*i;
        art.line({x,y},{x+320,y},trim);
        art.text(label,{x,y,144,47},15,subtle);
        art.text(text,{x+139,y,180,47},17,paper,true,Align::Right);
    };
    bool plane=missionModel==0,drum=missionModel==1;
    stat(0,L"耐久",num(spec.hp));
    stat(1,L"防护",armorNames[int(spec.armor)]);
    stat(2,plane?L"飞行速度":drum?L"爆炸半径":L"驻军射程",plane?L"14 格 / 秒":drum?L"6.5 格":L"+3 格");
    stat(3,plane?L"单次空投":drum?L"波及范围":L"驻扎上限",drum?L"双方地面目标":L"6 名步兵");
    art.text(L"战场用法",{x,488,318,35},19,cyan,true);
    art.text(entry.tactics,{x,539,318,148},17,paper,false,Align::Left,1,true);
    art.text(plane?L"运输机沿指定航线飞越战场，分批空投。被击落后，仅已跳伞的士兵能继续着陆。":
             drum?L"左键选中可查看耐久和爆炸范围。选中一支有对地火力的部队，右键油桶即可射击。":
             L"右键建筑派步兵进驻，选中建筑后按 F 撤出。建筑被毁时，驻军会受伤并撤离。",
             {x,704,318,127},16,subtle,false,Align::Left,1,true);
    button({20,83,104,40},pitch>1.4f?L"斜俯视":L"俯视",Op::Angle);
    if(!drum){
        button({136,83,155,40},paint?L"红队涂装   空格":L"蓝队涂装   空格",Op::Paint);
        if(!plane)button({303,83,135,40},pose?L"撤出驻军    F":L"预览驻军    F",Op::Pose,0,pose);
    }
    art.fill({0,h()-154,side,154},0x091923);
    art.text(L"拖动旋转     滚轮缩放     ←  →  切换",{22,h()-147,side-44,36},15,subtle);
    float stride=(side-36.f)/5;
    for(int i=0;i<5;i++){
        Rect r{22+stride*i,h()-102,stride-8,81};
        bool pick=missionModel==i;
        art.fill(r,pick?0x31433f:r.contains(mouse)?0x213e4c:0x132d3c,1,4);
        art.stroke(r,pick?gold:trim,pick?1.8f:1.f,1,4);
        art.text(L"0"+num(i+1),{r.x+15,r.y+7,r.w-22,26},14,pick?gold:subtle,true);
        art.text(entries[i].title,{r.x+14,r.y+32,r.w-21,39},19,pick?gold:paper,true);
        zone(r,Op::MissionModel,i);
    }
}
void App::drawBriefing(){
    bool hold=chapterIndex!=int(Chapter::Strike);
    float x=std::max(58.f,w()*.068f),y=(h()-770.f)*.5f;
    float span=479.f;
    art.gradient({0,0,w(),h()},0x07161f,0x07161f,.87f,.04f,true);
    art.gradient({0,0,x+span+240,h()},0x06151e,0x081821,1,0,true);
    art.gradient({0,h()*.69f,w(),h()*.31f},ink,0x05151e,0,.84f);
    art.fill({0,0,x+span+20,h()},0x05171f,.46f);
    logo({x,y+2},39);
    art.text(L"铸 潮    /    单 人 战 役",{x+54,y,294,42},18,cyan,true);
    button({x+span-238,y+1,115,40},L"战役图鉴   F3",Op::MissionModel,0,false,L"查看海燕运输机、燃油桶和三种驻军楼",14);
    button({x+span-113,y+1,113,40},L"返回    Esc",Op::Back);
    bool main=chapterIndex==int(Chapter::North);
    art.text(main?L"逆潮夺港":L"危港行动",{x-3,y+63,span,84},59,paper,true);
    art.fill({x,y+165,46,3},gold);
    art.text(main?L"第一关   /   北港群岛   ·   联合作战教程":L"断潮湾  ·  港口争夺战",{x+64,y+147,372,38},18,gold,true);
    for(int i=0;i<3;i++){
        Rect r{x+i*(span+10)/3.f,y+209,(span-20)/3.f,89};
        bool picked=i==chapterIndex;
        art.fill(r,picked?0x173d47:r.contains(mouse)?0x19333f:0x0b222e,.99f,5);
        art.stroke(r,picked?cyan:trim,picked?1.65f:1.f,1,5);
        art.text(!i?L"01   主线教学":i==1?L"02   支线防御":L"03   支线进攻",{r.x+17,r.y+7,190,28},14,picked?cyan:subtle,true);
        art.text(!i?L"逆潮夺港":i==1?L"港区阻击":L"空桥反击",{r.x+16,r.y+34,190,42},24,picked?paper:subtle,true);
        if(picked)art.fill({r.x+1,r.y+23,3,42},cyan);
        zone(r,Op::ChapterPick,i);
    }
    if(main){
        art.text(L"率领七艘舰艇和两辆侦察车北上",{x,y+316,span,46},24,paper,true);
        art.text(L"北港失守。你与南线海堤共享视野，只指挥自己的部队。初始资金 10,000，科技限用，双方禁用超级武器。",
                 {x,y+365,span,70},17,subtle,false,Align::Left,1,true);
        constexpr const wchar_t* actions[]={L"提防侧岛伏兵，护送登陆艇穿越海峡。",L"掩护工程师，夺回北港及两处金矿。",L"引爆发电区的油桶，夹击中岛指挥部。"};
        for(int i=0;i<3;++i){
            float top=y+435+37*i;
            art.text(L"0"+num(i+1),{x,top,36,35},15,gold,true);
            art.text(actions[i],{x+40,top,span-40,35},16,paper);
        }
        art.line({x,y+559},{x+span,y+559},trim);
        art.text(L"北港与伏兵",{x,y+567,112,37},16,cyan,true);
        art.text(L"中岛双方固定为困难",{x+130,y+567,span-130,37},15,subtle,false,Align::Right);
        for(int i=0;i<4;++i)
            button({x+i*121,y+610,115,40},duelChoices[i].name,Op::NorthLevel,i,(northLevel<0?difficulty:northLevel)==i,
                   L"共同调整北港与侧岛伏兵的反应。各守本岛，没有增援。",15);
        button({x,y+670,span,58},L"出发    /    进入第一关     Enter",Op::LaunchMission,0,true,L"",20);
        art.text(L"1 / 2 / 3 切换关卡    ·    空格跳过序幕    ·    关内自动检查点",{x,y+739,span,30},14,subtle);
        float edge=std::min(w()*.07f,110.f);
        drawNorthChart({w()-edge-465,y+9,465,755});
        return;
    }
    art.text(hold?L"守住西岸指挥部 90 秒":L"摧毁东岸指挥部",{x,y+334,span,42},25,paper,true);
    art.text(hold?L"三波敌军将从东面空降。最后一波分两路突入，拦住空降兵和装甲车就能提前结束防守。":
        L"带领装甲部队穿过港区，掩护海燕机群从西向东突入。敌军指挥部一旦陷落，行动即告完成。",
        {x,y+387,span,80},17,subtle,false,Align::Left,1,true);
    auto row=[&](int i,std::wstring_view title,std::wstring_view detail){
        float top=y+482+i*53;
        art.line({x,top},{x+span,top},trim,1,.82f);
        art.text(title,{x,top+1,99,49},16,cyan,true);
        art.text(detail,{x+103,top+1,span-103,49},16,paper);
    };
    row(0,hold?L"拦截航线":L"打开通道",hold?L"将防空兵派进货栈，截击运兵机。":L"右键集火塔旁的红色油桶，削弱防空。");
    row(1,hold?L"守住街区":L"指定空投",hold?L"每栋民房可驻扎 6 人，按 F 撤出。":L"Alt + V 标记落点，V 选中空降队。");
    row(2,hold?L"引爆油桶":L"保护乘员",hold?L"等敌军落地再射击，友军先撤离红圈。":L"击落前已跳伞的士兵仍可落地。");
    button({x,y+670,span,58},hold?L"开始防守      Enter":L"发起反击      Enter",Op::LaunchMission,0,true,L"",20);
    art.text(L"1 / 2 / 3 切换关卡      ·      关内自动设置临时检查点",{x,y+739,span,30},14,subtle);
    float right=w()-std::max(43.f,w()*.052f);
    art.text(hold?L"02     /     敌机来袭":L"03     /     西岸空援",{right-441,y+633,441,36},17,gold,true,Align::Right);
    art.text(L"海燕快速运输机",{right-449,y+670,449,50},32,paper,true,Align::Right);
    art.text(L"275 耐久     /     6 名乘员     /     分批空投",{right-432,y+724,432,33},16,paper,false,Align::Right);
}

void App::drawFlightZones(bool radar){
    auto& c=*campaign;auto& g=sim();
    auto project=[&](P p){return radar?miniPoint(p):view.project(p);};
    float factor=radar?miniMap().w/g.arena.spanX():view.zoom;
    float tilt=radar?1.f:std::sin(view.elevation);
    auto ring=[&](P p,float radius,RGB color,float alpha){
        float d=radius*factor;
        XY at=project(p);
        art.circle(at,d,d*tilt,color,0,.078f*alpha);
        art.circle(at,d,d*tilt,color,radar?1.25f:2.1f,alpha);
    };
    auto mark=[&](P point,bool inbound,RGB tint,float alpha){
        XY p=project(point);
        ring(point,3.89f,tint,alpha);
        float dir=c.defend()?1.f:-1.f;
        float start=5.2f*factor;
        for(int i=0;i<(inbound?6:3);i++){
            float dx=dir*(start+i*factor*2.6f);
            auto a=p+XY{dx,0};
            art.line(a,a+XY{factor*1.55f*dir,0},tint,radar?1.5f:2.4f,alpha*.89f);
        }
        XY tip=p+XY{dir*4.23f*factor,0};
        float d=radar?3.f:7.f;
        art.triangle(tip,tip+XY{dir*d*1.66f,-d},tip+XY{dir*d*1.66f,d},tint,alpha);
        art.line(p+XY{-d,0},p+XY{d,0},tint,2,alpha);
        art.line(p+XY{0,-d},p+XY{0,d},tint,2,alpha);
    };
    if(c.defend()&&c.wave<Campaign::waves){
        mark(Campaign::dropSites[c.wave],false,gold,.86f);
        if(c.wave==Campaign::waves-1)mark(Campaign::secondFlight,false,gold,.86f);
    }
    for(auto& route:c.flights)if(auto* plane=g.find(route.plane);plane&&plane->occupied)
        mark(route.zone,true,ownerColor(plane->side),.78f+.21f*std::sin(wall*4));
    if(c.north)drawNorthMap(radar);
    if(c.defend())return;
    if(!c.north)if(auto* base=g.find(c.target))ring(base->p,5.3f,gold,.82f);
    if(mode!=Mode::Airdrop||popup())return;
    bool mini=miniMap().contains(mouse);
    auto zone=mini?pickMini(mouse).point:view.world(mouse);
    bool hovering=mini||battlefieldAt(mouse),risk=false;
    for(auto& gun:g.entities)if(gun.ready()&&gun.side==1&&(
        (gun.kind==K::Sam&&g.powered(gun))||
        (c.north&&g.shown(gun)&&(gun.kind==K::Flak||gun.kind==K::Skyguard)))){
        ring(gun.p,gun.range(),danger,.78f);
        float dx=std::max(gun.p.x-zone.x-5.25f,0.f);
        if(norm({dx,gun.p.z-zone.z})<=gun.range())risk=true;
    }
    if(!hovering)return;
    auto why=c.dropIssue(g,zone);
    RGB tint=!why.empty()?danger:risk?gold:cyan;
    mark(zone,true,tint,1);
    if(!radar&&!mini){
        auto pt=project(zone);
        std::wstring msg=!why.empty()?why:risk?L"航线穿过敌方防空区":L"投放 6 人   ·   左键确认";
        float width=msg.size()*15.f+27;
        Rect tag{bound(pt.x-width*.5f,4.f,view.area.right()-width-4),bound(pt.y+24,68.f,h()-41),width,30};
        art.fill(tag,ink,.95f,4);art.text(msg,tag,14,tint,true,Align::Center);
    }
}

Rect App::missionPanel()const{
    if(campaign&&campaign->north)return {15,75,campaign->folded?266.f:378.f,campaign->folded?43.f:184.f};
    return {15,75,campaign&&campaign->folded?267.f:354.f,campaign&&campaign->folded?43.f:166.f};
}
void App::drawMission(){
    if(campaign->north){drawNorthMission();return;}
    auto& c=*campaign;auto& g=sim();
    auto r=missionPanel();
    const float x=r.x+14,y=r.y;
    bool hold=c.defend();
    int left=Campaign::holdTime-g.frame;
    std::wstring head=hold?L"坚守港区    "+timestamp(left):L"空桥反击    "+num(c.available)+L" 架次";
    art.fill(r,0x081e2a,.963f,6);art.stroke(r,0x426675,1,1,6);
    art.fill({r.x,r.y+10,3,23},gold);
    art.text(head,{x,y,204,42},17,gold,true);
    button({r.right()-45,y+7,35,29},c.folded?L"+":L"−",Op::MissionFold,0,false,c.folded?L"展开任务":L"折叠任务",18);
    if(c.folded)return;
    auto* homeBase=g.find(c.home);
    if(hold)art.text(c.wave?L"第 "+num(c.wave)+L" / 3 波":L"备战中",{x+188,y,96,42},14,paper,true,Align::Right);
    else art.text(L"03  /  03",{x+188,y,96,42},14,paper,true,Align::Right);
    auto* objective=g.find(hold?c.home:c.target);
    float ratio=objective?objective->ratio():0.f;
    RGB mark=ratio<.34f?danger:hold?cyan:gold;
    art.text(hold?L"保护西岸指挥部":L"摧毁东岸指挥部",{x,y+41,214,25},15,paper,true);
    art.text(num(int(std::ceil(ratio*100)))+L"%",{x+217,y+41,108,25},14,mark,true,Align::Right);
    art.fill({x,y+71,325,4},trim);art.fill({x,y+71,325*ratio,4},mark);
    std::wstring detail;
    if(hold){
        if(c.wave==0)detail=c.occupied?L"再派步兵进下方的客站":L"派防空兵进货栈，拦截东侧来机";
        else if(!c.occupied)detail=L"步兵右键驻楼，按 F 撤出";
        else detail=L"留意两路突袭，守住南侧客站";
        detail+=c.wave<Campaign::waves?L"    "+timestamp(Campaign::dispatchAt[c.wave]-g.frame)+L" 来袭":L"    残敌 "+num(c.remaining(g));
    }else{
        detail=c.brokenLine?L"前哨已清除，沿南线空投。V 选择空降队":L"先点射防空塔旁的油桶，打开空投通道";
        if(homeBase&&homeBase->ratio()<.5f)detail=L"西岸指挥部告急，立即回防";
    }
    art.text(detail,{x,y+78,326,34},14.5f,subtle);
    button({x,y+118,144,35},L"定位    Alt + G",Op::FocusMission,0,false,
        hold?L"查看当前威胁或下一波空投区":L"查看前沿防空塔或敌方指挥部",14);
    if(hold){
        art.text(L"击落 "+num(c.intercepted)+L" 架    ·    引爆 "+num(c.burned(g))+L" 桶",{x+149,y+118,177,35},14,cyan,true,Align::Right);
    }else{
        auto why=c.dropIssue(g);
        std::wstring text=mode==Mode::Airdrop?L"取消空投    Esc":!c.available?L"空投已用完":g.frame<c.readyAt?L"整备中    "+timestamp(c.readyAt-g.frame):L"空投    Alt + V";
        button({x+154,y+118,171,35},text,Op::CallFlight,0,why.empty(),why.empty()?L"左键点地面或小地图。每架运送 6 人，先避开防空火力。":why,14);
    }
}
void App::drawMissionEnd(){
    auto& c=*campaign;auto& g=sim();
    bool won=g.winner==0,hold=c.defend();
    Rect r{(w()-568)*.5f,(h()-418)*.5f,568,418};
    art.fill(r,0x0b202b,.99f,9);art.stroke(r,trim,1.4f,1,9);
    float x=r.x+34,y=r.y;
    art.text(std::wstring(L"危港行动    /    ")+c.name(),{x,y+20,340,38},17,gold,true);
    art.text(timestamp(g.frame),{x+350,y+20,150,38},17,subtle,true,Align::Right);
    art.text(c.north?(won?L"北港光复":L"突击受挫"):!won?L"西岸失守":hold?L"守住了港区":L"危港行动完成",{x,y+65,500,55},33,won?good:danger,true);
    auto sentence=!won?L"指挥部失守。可从关内检查点继续指挥。":hold?L"敌军攻势受挫。下一关由你指挥海燕空降队反攻。":L"东岸指挥部已攻克，西岸船队重新控制港口。";
    if(c.north)art.text(c.north->result,{x,y+117,500,57},16,paper,false,Align::Left,1,true);
    else art.text(sentence,{x,y+126,500,38},16,paper);
    art.fill({x,y+178,500,78},0x112e3c,1,5);
    for(int i=0;i<3;i++){
        int stat=i==0?(hold?c.intercepted:c.landed[0]):i==1?(hold?c.savedDrops:c.lost[0]):c.burned(g);
        auto tag=i==0?(hold?L"击落敌机":L"成功空降"):i==1?(hold?L"阻止空降":L"机上伤亡"):L"引爆油桶";
        if(c.north){
            tag=i==0?L"护送登陆艇":i==1?L"接管北港":L"摧毁电站";
            stat=i==0?int(c.north->team(g,2).size()):i==1?int(c.north->portTakenAt>0):
                int(c.north->plants.size())-c.north->alivePlants(g);
        }
        art.text(tag,{x+i*166,y+184,166,26},14,subtle,true,Align::Center);
        art.text(num(stat),{x+i*166,y+209,166,39},24,cyan,true,Align::Center);
    }
    button({x,y+277,500,51},won?(hold?L"下一关   ·   空桥反击      Enter":L"返回战役选关      Enter"):L"返回检查点    "+timestamp(c.checkpointFrame)+L"      Enter",
           won?Op::NextMission:Op::RetryMission,0,true,L"",17);
    button({x,y+344,154,42},L"重玩本关",Op::LaunchMission);
    button({x+164,y+344,154,42},L"战役选关",Op::MissionHub);
    button({x+328,y+344,172,42},L"主菜单    Esc",Op::Confirm,1);
}
}
