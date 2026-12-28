#include "app.hpp"

namespace forge {
namespace {
using M=NorthMission;
using Stage=NorthStage;
constexpr RGB allied=0x5ce6ac,amber=0xffa754,steel=0x49707c;
constexpr auto startColor=0x65d5ff;
bool unloading(const Game& g,const M& mission){
    for(Id id:mission.transports)if(auto* ship=g.find(id);ship&&ship->order.type==Act::Unload)return true;
    return false;
}
bool offerCover(const Game& g,const M& mission){
    if(mission.stage==Stage::Beach&&!unloading(g,mission))return false;
    if(mission.landingAt&&g.frame-mission.landingAt>=15*20)return false;
    for(Id id:mission.flotilla)if(auto* u=g.find(id);u&&u->kind==K::Carrier)return u->cooldown<=0;
    return false;
}
float ease(float t,float a,float b){
    t=bound((t-a)/(b-a),0.f,1.f);return t*t*(3-2*t);
}
void course(Canvas& pen,XY a,XY b,float interval,float width,float opacity){
    float dx=b.x-a.x,dy=b.y-a.y,len=std::sqrt(dx*dx+dy*dy);
    if(len<.5f)return;
    XY dir{dx/len,dy/len};
    for(float d=0;d<len;d+=interval)
        pen.line(a+dir*d,a+dir*std::min(len,d+interval*.58f),gold,width,opacity);
}
}
void App::drawNorthChart(Rect r){
    const auto& m=northTheater();
    const auto& terrain=m.overview();
    art.fill(r,0x061c28,.96f,8);art.stroke(r,steel,1,.89f,8);
    art.text(L"北港群岛    /    作战海图",{r.x+24,r.y+9,r.w-120,44},18,paper,true);
    art.text(L"海堤舰队",{r.right()-113,r.y+12,89,38},14,cyan,true,Align::Right);
    Rect sea{r.x+16,r.y+61,r.w-32,r.h-124};
    art.fill(sea,0x0d3446);
    float k=sea.h/m.spanZ();
    auto chart=[&](P p){return sea.center()+XY{p.x*k+8,p.z*k};};
    for(int z=-m.halfZ;z<m.halfZ;z+=2){
        int startX=-m.halfX;
        RGB tint=0;
        auto span=[&](int to){
            if(!tint)return;
            auto q=chart({float(startX),float(z)});
            art.fill({q.x,q.y,(to-startX)*k+.3f,2*k+.3f},tint);
        };
        for(int x=-m.halfX;x<m.halfX;x+=2){
            int i=World::id(x,z);
            RGB c=terrain[i]==3?(m.shore(World::pos(i))>4?0x44716b:0x63877a):
                terrain[i]==2?0xbaa474:terrain[i]==1?0x6b847a:0;
            if(c!=tint){span(x);tint=c;startX=x;}
        }
        span(m.halfX);
    }
    for(int i=1;i<9;++i){
        float x=sea.x+sea.w*i/9;
        art.line({x,sea.y},{x,sea.bottom()},0xa0ccce,1,.11f);
    }
    for(int i=1;i<14;++i){
        float y=sea.y+sea.h*i/14;
        art.line({sea.x,y},{sea.right(),y},0xa0ccce,1,.11f);
    }
    art.stroke(sea,0x466573);
    for(auto& seam:m.mines){auto q=chart(seam.p);art.fill({q.x-2,q.y-2,4,4},0xf0bf55);}
    XY last=chart(M::fleet);
    for(auto p:M::channel){
        auto q=chart(p);course(art,last,q,11,2.3f,.98f);last=q;
        art.circle(q,3.2f,3.2f,gold);
    }
    course(art,last,chart(M::quay),10,2.3f,.98f);
    auto flag=[&](P p,const wchar_t* name,RGB color,bool right=false,float dy=0){
        XY q=chart(p);
        float edge=right?sea.right()-12:sea.x+11;
        float y=q.y+dy;
        art.line(q,{edge+(right?-53:53),y},color,1.35f,.96f);
        art.circle(q,8,8,ink);art.circle(q,7,7,color,2);art.circle(q,3,3,color);
        Rect tab{right?edge-107:edge,y-15,107,30};
        art.fill(tab,0x071d28,.96f,4);
        art.text(name,tab,15,color,true,Align::Center);
    };
    flag(M::port,L"北港  /  夺回",paper);
    flag(M::fuel,L"油库与电站",gold,true,-3);
    flag(m.bases[1],L"岚翼指挥部",0xff8979);
    flag(M::front,L"中央交战区",0xffc7a0);
    flag(m.bases[0],L"海堤友军",allied);
    flag(M::fleet,L"舰队出发",startColor,false,3);
    auto q=chart({0,-97});
    art.triangle({q.x,q.y+14},{q.x-6,q.y},{q.x+6,q.y},cyan);
    q=chart({-4,67});
    art.triangle({q.x,q.y-14},{q.x-6,q.y},{q.x+6,q.y},allied);
    art.text(L"北",{sea.right()-40,sea.y+10,28,29},14,subtle,true,Align::Center);
    art.line({r.x+25,r.bottom()-31},{r.x+51,r.bottom()-31},gold,2.6f);
    art.text(L"建议航线",{r.x+59,r.bottom()-52,100,41},14,paper,true);
    art.text(L"经东侧礁群    /    从北港反攻",{r.right()-286,r.bottom()-52,258,41},15,subtle,false,Align::Right);
}

void App::northCamera(){
    float t=(sim().frame+tween())*timeStep;
    auto shot=[&](P a,P b,float width,float endWidth,float pitch,float angle,float blend,float focus=1.7f){
        float span=width+(endWidth-width)*blend;
        view={{0,0,w(),h()},a+(b-a)*blend,std::min(w()/span,h()/(span*.525f)),pitch,angle,focus};
    };
    if(t<13){
        float approach=ease(t,.95f,3.8f),land=ease(t,4.2f,10.8f);
        shot({-5+17*approach,-119-13*approach},{2,-134},72-16*approach,40,.74f,-.16f+.19f*land,land,2.7f);
    }else if(t<22){
        float spread=ease(t,14.8f,21.6f);
        shot({-5,-30},{-5,-28},28,84,.68f+.19f*spread,.18f-.23f*spread,spread,1.6f);
    }else if(t<25)shot({-6,-61},{-4,-61},52,45,.76f,-.16f,ease(t,22,25));
    else if(t<29)shot({1,34},{-8,32},65,54,.66f,.19f,ease(t,25,29));
    else shot({47,150},{44,152},57,46,.81f,.16f*(1-ease(t,29,33)),ease(t,29,33));
}
void App::assumeCommand(){
    resetInput();buttons.clear();view={};view.elevation=.92f;
    layout();largeRadar=false;production=2;
    choose(campaign->north->flotilla);
    timeOfDay=sim().clock;setView(M::fleet+P{3,-4},std::min(view.area.w/54.f,view.area.h/42.f));
    message(L"舰队交由你指挥    ·    双击 1 返回舰队",1);
}
void App::drawNorthIntro(){
    auto& g=sim();auto& m=*campaign->north;
    auto t=(g.frame+tween())*timeStep;
    const wchar_t* place=t<13?L"北港   /   海堤白队":t<22?L"中岛北岸   /   岚翼基地":
        t<25?L"北岬   /   发电区":t<29?L"中岛   /   南北交火线":L"南湾   /   第七分舰队";
    const wchar_t* who=t<10?L"北港守备队":t<13?L"海堤战情室":t<25?L"前线侦察组":L"海堤南线指挥部";
    const wchar_t* line=t<3?L"已接通北港。白队正在值守，港池一切正常。":
        t<6?L"东面有两架岚翼运输机！他们在往指挥部上空投兵！":
        t<9.65f?L"工程师已经贴近指挥部，快切断他们的接管线路！":
        t<13?L"北港失守，白队信号中断。调出中岛的侦察画面。":
        t<17?L"发现岚翼基地车。它正在北岸展开。":
        t<22?L"两座重工厂、两座兵营、两座机场。敌军增援会源源不断。":
        t<25?L"发电站紧挨着油桶。打中一桶，就能让整条防线断电。":
        t<29?L"我们在中岛拖住他们。你带舰队穿过东侧水道，夺回北港。":
              L"护送两艘登陆艇。让工程师接管北港，我们从南北两侧夹击。";
    auto callout=[&](P p,float height,const wchar_t* caption,RGB tint,float span){
        XY at=view.project(p,height);
        Rect r{at.x-span*.5f,at.y-56,span,32};
        if(r.y<88||r.bottom()>h()-159||r.x<10||r.right()>w()-10)return;
        art.line({at.x,r.bottom()},at,tint,1.3f);
        art.circle(at,4,4,tint);
        art.fill(r,0x071823,.94f,4);art.fill({r.x,r.y+6,2,20},tint);
        art.text(caption,r,15,tint,true,Align::Center);
    };
    if(t<1.95f)callout({-12,-103},4.6f,L"北港   ·   港池",paper,147);
    if(t<3.25f)callout(M::port,5.4f,L"白队   ·   共享视野",paper,166);
    if(t>=6&&t<10){
        for(auto& e:g.entities)if(e.alive&&e.kind==K::Engineer&&e.order.target==m.portHQ){
            callout(e.p,2,L"岚翼工程师   ·   接管中",amber,190);
            auto at=view.project(e.p,2);
            art.fill({at.x-95,at.y-25,190*bound(e.work/4.f,0.f,1.f),3},amber);
            break;
        }
    }
    if(t>=10&&t<12.3f)callout(M::port,5.5f,L"北港   ·   岚翼占领",amber,166);
    if(t>=13.5f&&t<16.8f)callout(g.arena.bases[1],4,L"岚翼基地车",0xffafa1,123);
    if(t>=20.7f&&t<22){
        callout({-19,-40},4,L"机场 × 2",paper,105);
        callout({9,-27},4,L"重工厂 × 2",paper,122);
        callout({-19,-15},3,L"兵营 × 2",paper,105);
    }
    if(t>22.15f&&t<24.94f)callout(M::fuel,1.8f,L"燃油桶   ·   连锁爆炸",gold,188);
    if(t>29.4f)callout(M::fleet,3,L"你的舰队",startColor,110);
    art.gradient({0,0,w(),165},0x020d16,ink,.96f,0);
    art.fill({0,0,w(),50},0x04111a,.95f);
    art.text(L"铸潮     /     第一关     逆潮夺港",{38,2,350,45},17,gold,true);
    art.text(place,{w()*.25f,1,w()*.5f,46},17,paper,true,Align::Center);
    button({w()-220,8,181,34},L"跳过序幕    空格",Op::SkipIntro,0,false,L"跳至舰队接管点，保留相同的战况。",15);
    art.gradient({0,h()-224,w(),224},ink,0x020b12,0,.97f);
    art.fill({0,h()-119,w(),119},0x06151f,.9f);
    art.text(who,{15,h()-112,w()-30,36},16,t<10?paper:cyan,true,Align::Center);
    art.text(line,{44,h()-79,w()-88,51},23,paper,true,Align::Center);
    art.fill({0,h()-4,w()*t/33,4},gold);
    float mask=0;
    for(float cut:{13.f,22.f,25.f,29.f,33.f})mask=std::max(mask,1.f-std::abs(t-cut)*4.5f);
    if(mask>0)art.fill({0,50,w(),h()-169},0x06141c,mask);
}

void App::northPoint(int index){
    northTrack=false;
    auto& g=sim();auto& m=*campaign->north;
    P goal=index==1?M::port:index==2?M::front:index==3?g.arena.bases[0]:M::power;
    if(index==0){
        Group boats;
        for(Id id:m.flotilla)if(auto* u=g.find(id);u&&!u->carrier)boats.push_back(id);
        if(boats.empty()){message(L"舰队已损失",2);return;}
        largeRadar=false;frameGroup(boats);return;
    }
    largeRadar=false;setView(goal,std::min(view.area.w/60.f,view.area.h/44.f));
    markers.push_back({goal,index==3?allied:gold,wall});
}
void App::northOrder(){
    auto& g=sim();auto& m=*campaign->north;
    if(m.intro()||g.winner!=-1||popup())return;
    auto survivors=[&](const Group& group){
        Group result;for(auto id:group)if(auto* e=g.find(id);e&&e->playerOwned())result.push_back(id);
        return result;
    };
    largeRadar=false;cancelMode();
    const auto bay=[&]{setView({7,-117},std::min(view.area.w/76.f,view.area.h/56.f));};
    if((m.stage==Stage::Beach||m.stage==Stage::TakePort)&&offerCover(g,m)){
        auto* ship=g.first(0,K::Carrier);
        if(ship){
            choose({ship->id});bay();
            if(!close(ship->p,M::assembly,maxSkillRange(ship->kind))){
                if(ship->order.type!=Act::Move||ship->order.dest!=M::cover)
                    inputs().give(selected,{Act::Move,M::cover});
                message(L"航母正在就位，进入射程后再下令压制",1);
            }else pointerCommand(M::assembly,0,Act::Salvo,-1);
            return;
        }
    }
    switch(m.stage){
        case Stage::Channel:{
            auto group=survivors(m.flotilla);
            if(group.empty())return;
            choose(group);
            if(inputs().give(group,{Act::Advance,M::gate})){
                northPoint(0);
                northTrack=true;
                markers.push_back({M::gate,gold,wall});sound(Cue::Order);
                message(L"编队沿途交战    ·    拖动镜头可退出跟随",1);
            }
            break;
        }
        case Stage::Beach:{
            Group ferry;
            for(auto id:survivors(m.transports))if(!g.find(id)->passengers.empty())ferry.push_back(id);
            if(ferry.empty()){message(L"请选中工程师，从海滩登岛。");return;}
            choose(ferry);northTrack=false;
            bay();
            if(pointerCommand(M::quay,0,Act::Unload,-1)){
                if(auto* ship=g.first(0,K::Carrier);ship&&ship->order.type!=Act::Salvo){
                    inputs().give(Group{ship->id},{Act::Move,M::cover});
                    message(L"两栖部队抢滩  ·  航母正驶向掩护位",1);
                }
            }
            break;
        }
        case Stage::TakePort:{
            Group live;
            for(auto& u:g.entities)if(u.playerOwned()&&u.ready()&&u.kind==K::Engineer)live.push_back(u.id);
            if(live.empty()){
                choose(survivors(m.transports));message(L"工程师还在艇上，用 F 选择海滩卸载",2);
            }else{
                choose(live);setView({14,-127},std::min(view.area.w/52.f,view.area.h/43.f));
                message(L"先清理守军，再右键北港指挥部",1);
            }
            break;
        }
        case Stage::Power:{
            auto* ship=g.first(0,K::Carrier);
            if(ship){
                northPoint(4);
                choose({ship->id});
                if(inputs().give(selected,{Act::Move,M::strike}))message(L"航母驶向北岸  ·  进入 40 格内按 F 打击油桶",1);
            }else if(auto* heli=g.first(0,K::Gunship)){
                northPoint(4);choose({heli->id});
                if(!close(heli->p,M::beach,2)&&heli->order.type!=Act::Attack)
                    inputs().give(selected,{Act::Move,M::beach});
                message(L"火蜂前往北岸侦察  ·  看清红色油桶后右键攻击",1);
            }else if(g.built(0,K::Airfield)){
                cycleFactory(K::Airfield);
                production=3;infantryTab=false;
                message(g.count(0,K::Gunship,true)?L"火蜂正在生产  ·  出厂后再按 Alt + J":
                        L"按 W 生产火蜂  ·  也可派两栖侦察车渡海",1);
            }else{
                northPoint(4);
                if(auto* scout=g.first(0,K::Scout)){
                    choose({scout->id});
                    inputs().give(selected,{Act::Move,M::beach});
                    message(L"侦察车前往北岸  ·  看清红色油桶后右键攻击",1);
                }else if(campaign->available)callFlight();
                else message(L"按 B 重建机场，或让登陆部队从北岸进攻。");
            }
            break;
        }
        case Stage::Pincer:
            if(campaign->available){
                setView((M::power+g.arena.bases[1])*.5f,std::min(view.area.w/73.f,view.area.h/48.f));
                markers.push_back({M::power,cyan,wall});
            }else focusMission();
            break;
        default:focusMission();break;
    }
}
void App::drawNorthMap(bool radar){
    auto& g=sim();auto& m=*campaign->north;
    auto project=[&](P p){return radar?miniPoint(p):view.project(p);};
    const Rect clip=radar?miniMap():view.area;
    P goal=m.objective(g);
    if(m.stage==Stage::Channel){
        XY last=project(M::fleet);
        int index=0;
        for(P point:M::channel){
            XY q=project(point);
            if(index++>=m.bearing){
                course(art,last,q,radar?6.f:21.f,radar?1.55f:2.35f,radar?.96f:.62f);
                if(clip.contains(q))art.circle(q,radar?2.f:5.f,radar?2.f:5.f,gold);
            }
            last=q;
        }
        // Alert only on actual visual contact. The chart should not reveal
        // infantry waiting in fog or continue tracking them after sight lapses.
        for(const auto& post:m.outposts)if(post.engagedAt&&g.frame-post.engagedAt<180){
            P at{};int count=0;
            for(Id id:post.troops)if(auto* soldier=g.find(id);soldier&&g.shown(*soldier)){at+=soldier->p;++count;}
            if(!count)continue;
            XY here=project(at/float(count));
            if(!clip.contains(here))continue;
            if(radar){art.circle(here,6,6,amber,1.7f);continue;}
            Rect banner{here.x-55,here.y+39,110,27};
            if(banner.right()>clip.right()||banner.bottom()>h()-104)continue;
            art.line({here.x,here.y+21},{here.x,banner.y},amber,1.4f);
            art.fill(banner,0x101e28,.93f,4);
            art.text(L"岚翼  ·  伏兵",banner,14,amber,true,Align::Center);
        }
    }
    auto guide=[&](P p,RGB color,const wchar_t* label){
        auto at=project(p);
        if(!clip.contains(at))return;
        float r=radar?4.f:std::max(16.f,view.zoom*2.6f);
        art.circle(at,r,radar?r:r*std::sin(view.elevation),color,radar?1.5f:2.f);
        if(radar)return;
        art.line(at-XY{8,0},at+XY{8,0},color,2);
        art.line(at-XY{0,8},at+XY{0,8},color,2);
        Rect box{at.x-65,at.y+r+5,130,27};
        art.fill(box,0x061926,.94f,4);art.text(label,box,14,color,true,Align::Center);
    };
    if((m.stage==Stage::TakePort||m.stage==Stage::Beach)&&offerCover(g,m))
        guide(M::assembly,amber,L"航母压制点");
    if(m.stage==Stage::Pincer&&campaign->available)
        guide(M::power,cyan,L"建议空投区");
    XY q=project(goal);
    if(!clip.contains(q))return;
    float pulse=(std::sin(3.8f*wall)+1)*.5f;
    float d=radar?(largeRadar?9.f:4.7f):std::max(22.f,view.zoom*(m.stage==Stage::TakePort||m.stage==Stage::Pincer?5.f:2.8f));
    float sy=radar?1.f:std::sin(view.elevation);
    art.circle(q,d,d*sy,gold,radar?1.65f:2.7f,.95f);
    art.circle(q,d+4+pulse*7,(d+4+pulse*7)*sy,gold,radar?1.f:2.f,.7f-pulse*.55f);
    if(radar)return;
    auto text=m.stage==Stage::Channel?L"北上航道":m.stage==Stage::Beach?L"东滩登陆点":
              m.stage==Stage::TakePort?L"工程师接管":m.stage==Stage::Power?L"燃油管线":L"摧毁指挥部";
    float y=q.y+d*sy+15;
    if(y+31<h()-90){
        Rect tag{q.x-68,y,136,31};
        art.fill(tag,0x081b25,.94f,4);art.text(text,tag,15,gold,true,Align::Center);
    }
}
void App::drawNorthRadio(){
    auto& m=*campaign->north;
    float x=largeRadar?w()-322:miniMap().right()+14;
    float width=w()-16-x;
    const auto level=m.occupation.level;
    art.text(L"战区联络",{x,73,width,27},15,paper,true);
    auto row=[&](int i,const wchar_t* title,RGB color,int target){
        Rect box{x,104+i*32.f,width,28};
        art.fill(box,box.contains(mouse)?0x284957:0x102d3c,1,3);
        art.fill({x,box.y+6,3,16},color);
        art.text(title,{x+9,box.y,width-15,box.h},13.5f,color,true);
        zone(box,Op::NorthPoint,target,0,L"移动镜头，保留选中部队");
    };
    row(0,m.portTakenAt?L"北港   /   已接管":L"北港   /   岚翼守军",m.portTakenAt?cyan:amber,1);
    row(1,m.blackOut?L"电站   /   已瘫痪":L"电站   /   岚翼后方",m.blackOut?allied:danger,4);
    row(2,L"中岛   /   正面战场",paper,2);
    row(3,L"南线   /   海堤友军",allied,3);
    row(4,L"舰队   /   返回编队",startColor,0);
    art.text(std::wstring(L"北港  ")+duelChoices[level].name+L"   ·   中岛  困难",{x,265,width,30},12,subtle,true);
}

void App::drawNorthMission(){
    auto& c=*campaign;auto& m=*c.north;auto& g=sim();
    auto r=missionPanel();
    int step=bound(int(m.stage),1,5);
    constexpr const wchar_t* titles[]={L"穿过东侧水道",L"抢滩登陆",L"夺回北港",L"切断敌军电力",L"南北夹击"};
    art.fill(r,0x061c28,.96f,6);art.stroke(r,steel,1,.92f,6);
    art.fill({r.x,r.y+11,3,22},gold);
    float x=r.x+15,y=r.y;
    art.text(L"0"+num(step)+L"   /   "+titles[step-1],{x,y,211,43},17,gold,true);
    button({r.right()-45,y+7,35,29},c.folded?L"+":L"−",Op::MissionFold,0,false,c.folded?L"展开任务":L"折叠任务",18);
    if(c.folded)return;
    for(int i=0;i<5;++i)art.fill({x+211+i*18,y+19,14,4},i<step?gold:steel);
    std::wstring goal,tip,extra,shortcut;
    int boats=0;
    for(auto id:m.transports)boats+=g.find(id)!=nullptr;
    switch(m.stage){
        case Stage::Channel:
            goal=L"保护登陆艇   "+num(boats)+L" / 2     ·     通过东侧礁群";
            tip=L"按 1 选舰队，按 A 后左键点北面海湾。";
            extra=L"提防侧岛伏兵、猎潜舰、潜艇和武装直升机。";
            if(m.bearing>=1&&m.bearing<4)extra=L"提防右舷伏兵。按 4 选护航队，掩护登陆艇。";
            if(m.bearing>=4)extra=L"航母按 F 可发射无人机，提前打击岸防炮。";
            shortcut=northTrack?L"正在护航   ·   跟随中":L"舰队北上    Alt + J";break;
        case Stage::Beach:
            goal=L"在东滩卸下工程队与步兵";
            tip=L"按 2 选中登陆艇，按 F 后左键点金圈。";
            extra=L"航母可掩护登陆。手动指挥时先让它靠近北港。";
            shortcut=L"东滩卸载    Alt + J";break;
        case Stage::TakePort:
            goal=L"接管北港指挥部    ·    工程师 "+num(g.count(0,K::Engineer,true))+L" 人";
            tip=L"按 7 选步兵，按 A 后点向港内，先清守军。";
            extra=L"按 6 选工程师，右键指挥部，保护他 4 秒。";
            shortcut=L"选工程师    Alt + J";break;
        case Stage::Power:{
            goal=L"可选   /   引爆油桶    ·    电站 "+num(m.alivePlants(g))+L" 座";
            extra=c.available?L"Alt + V 可在北岸空投，按 V 选中落地部队。":L"空投已用完，可从北港运兵登陆中岛。";
            if(auto* ship=g.first(0,K::Carrier)){
                shortcut=L"航母靠岸    Alt + J";
                tip=L"航母靠近北岸后，按 3、F，左键点红色油桶。";
                if(ship->cooldown>0)extra=L"无人机整备中，还需 "+num(int(std::ceil(ship->cooldown)))+L" 秒。可先让航母靠岸。";
            }else if(g.first(0,K::Gunship)){
                shortcut=L"火蜂出击    Alt + J";
                tip=L"派火蜂飞近北岸，右键攻击金圈里的油桶。";
            }else if(g.built(0,K::Airfield)){
                shortcut=L"北港机场    Alt + J";
                tip=g.count(0,K::Gunship,true)?L"火蜂正在生产，出厂后按 Alt + J 飞往北岸。":L"航母已沉。按 K 再按 W 生产火蜂直升机。";
                extra=L"也可派两栖侦察车渡海，右键攻击红色油桶。";
            }else{
                shortcut=L"北岸支援    Alt + J";
                tip=g.first(0,K::Scout)?L"派两栖侦察车渡海，右键攻击红色油桶。":L"把部队送到中岛北岸，右键攻击红色油桶。";
            }
            break;
        }
        default:{
            const bool paratroops=std::any_of(g.entities.begin(),g.entities.end(),[](const Entity& e){
                return e.playerOwned()&&e.ready()&&infantry(e.kind)&&(e.groups&squadBit(8));
            });
            goal=L"突破中岛防线，摧毁岚翼指挥部";
            tip=c.available?L"按 Alt + V，在发电区废墟的蓝圈空投。":
                g.first(0,K::Carrier)&&paratroops?L"南线已进攻。让航母和空降兵从北侧夹击。":L"南线已进攻。指挥北线部队从后方夹击。";
            extra=paratroops?L"按 8 选空降兵，按 A 向南攻入岚翼指挥部。":
                  c.available?L"机动防空仍能开火，别直接空降到敌军头顶。":
                  g.built(0,K::Airfield)?L"按 K 再按 W 生产火蜂，支援地面部队。":L"用登陆艇运兵，或重建北港机场。";
            shortcut=c.available?L"定位空投区 Alt+J":L"定位总攻    Alt + J";break;
        }
    }
    if((m.stage==Stage::Beach||m.stage==Stage::TakePort)&&offerCover(g,m)){
        auto* ship=g.first(0,K::Carrier);
        bool ready=close(ship->p,M::assembly,maxSkillRange(ship->kind));
        tip=ready?L"按 3 选航母，按 F 后左键点橙色压制点。":L"让航母接近北港，进入 40 格射程后压制守军。";
        extra=L"步兵先清场，工程师随后接管金圈内的指挥部。";
        shortcut=ready?L"压制守军    Alt + J":L"航母就位    Alt + J";
    }
    art.text(goal,{x,y+42,r.w-28,27},16,paper,true);
    art.text(tip,{x,y+73,r.w-26,26},14.6f,cyan,true);
    art.text(extra,{x,y+100,r.w-26,25},14.5f,subtle);
    if(m.portTakenAt){
        button({x,y+136,94,35},L"目标 Alt+G",Op::FocusMission,0,false,L"定位任务目标",13);
        auto flight=mode==Mode::Airdrop?std::wstring(L"取消投放"):!c.available?std::wstring(L"空投用完"):
            c.readyAt>g.frame?L"整备 "+num((c.readyAt-g.frame+19)/20)+L" 秒":L"空投 × "+num(c.available);
        button({x+100,y+136,102,35},flight,Op::CallFlight,0,mode==Mode::Airdrop,L"Alt + V 选择空投点",13);
        button({x+208,y+136,140,35},shortcut,Op::NorthOrder,0,true,L"",13);
    }else{
        button({x,y+136,153,35},L"定位目标   Alt + G",Op::FocusMission,0,false,L"保留选兵，定位当前任务目标",14);
        button({x+160,y+136,188,35},shortcut,Op::NorthOrder,0,true,L"可随时改下自己的命令",14);
    }
}
}
