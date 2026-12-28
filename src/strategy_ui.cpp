#include "app.hpp"
#include <format>

namespace forge {
namespace {
const wchar_t* stage(int t){return t>=3?L"尖端":t==2?L"进阶":L"基础";}
constexpr RGB violet=0xd5aaff,amber=0xffb352;
RGB colorOf(K k){return k==K::Pulse?violet:k==K::Orbital?amber:cyan;}
}
void App::drawTech(){
    auto& g=sim();
    bool inBattle=page==Page::Match;
    const bool north=inBattle&&g.arena.north;
    float x=(w()-1104)*.5f,y=(h()-804)*.5f;
    Rect outer{x,y,1104,804};
    art.fill(outer,0x0a1b28,1,9);art.stroke(outer,0x527186,1.4f,.95f,9);
    logo({x+26,y+24},40);
    art.text(L"科技树",{x+83,y+18,172,50},30,paper,true);
    art.text(north?L"逆潮夺港   /   本关可生产的装备   ·   点击查看图鉴":
        inBattle?std::wstring(L"当前科技    ")+stage(g.technology(0))+L"     /     点击装备查看图鉴":std::wstring(factionName(player))+L"    /    点击装备查看图鉴",
        {x+224,y+24,585,40},16,cyan,true);
    button({x+926,y+25,150,40},L"返回   F10",Op::Back);
    const wchar_t* title[]={L"基础工业",L"战术研究",L"战略科技"};
    const wchar_t* requirements[]={L"展开基地车，建造精炼厂",L"精炼厂 → 研究所",L"保留研究所 → 实验室"};
    constexpr RGB hue[]={0x73eab5,0x64d9fd,0xe3b6ff};
    constexpr K labs[]={K::Refinery,K::Academy,K::Lab};
    for(int col=0;col<3;col++){
        float bx=x+24+col*356,by=y+92;
        int level=col+1;
        bool live=!inBattle||level<=g.technology(0);
        RGB color=hue[col];
        art.fill({bx,by,344,577},0x102838,1,5);
        art.fill({bx,by,344,4},color);
        art.text(stage(level),{bx+14,by+13,50,41},16,color,true);
        art.text(title[col],{bx+65,by+15,140,40},21,paper,true);
        if(north&&level==3){
            art.text(L"本关禁用",{bx+212,by+15,116,40},15,gold,true,Align::Right);
            auto ruleRow=[&](int i,K kind,const wchar_t* titleText,const wchar_t* detail){
                Rect box{bx+12,by+65+i*125.f,320,115};
                art.fill(box,0x19384b,1,4);
                art.portrait(kind,livery(0),{box.x+4,box.y+6,98,95},.82f);
                art.text(titleText,{box.x+105,box.y+7,208,33},16,i<2?gold:cyan,true);
                art.text(detail,{box.x+105,box.y+36,205,71},14,paper,false,Align::Left,1,true);
            };
            ruleRow(0,K::Orbital,L"全战区禁止超武",L"双方均不能建造或发射轨道武器和电磁脉冲武器。");
            ruleRow(1,K::Carrier,L"配发航母仅此一艘",L"保护舰队旗舰，用无人机压制守军。北港船厂无法补造。");
            ruleRow(2,K::Academy,L"研究所的权限",L"只开放左侧列出的战术装备。实验室和战略科技不开放。");
            ruleRow(3,K::Refinery,L"两条北港矿线",L"夺港后，保留下来的精炼厂会派出矿车。保护矿区以获得持续收入。");
            continue;
        }
        if(inBattle)art.text(live?L"已开放":L"未解锁",{bx+220,by+15,108,40},14,live?good:subtle,true,Align::Right);
        auto key=inBattle&&g.blitz&&!col?K::Base:labs[col];
        auto& info=profile(key);
        Rect lab{bx+12,by+63,320,85};
        art.fill(lab,lab.contains(mouse)?0x305063:0x19384b,1,4);
        art.portrait(key,livery(0),{lab.x,lab.y+1,100,81});
        art.text(info.name,{lab.x+106,lab.y+6,204,28},17,color,true);
        art.text(!inBattle?L"科技前置":g.built(0,key)?L"已部署":g.count(0,key,true)?L"部署中":L"尚未建成",{lab.x+106,lab.y+35,211,23},13,paper,true);
        art.text(north&&!col?L"夺港后接收设施与矿车":inBattle&&g.blitz?L"已永久解锁   ·   无限资源":requirements[col],{lab.x+106,lab.y+57,211,22},13,subtle);
        zone(lab,Op::Inspect,ix(key));
        int idx=0;
        for(int branch=1;branch<=4;branch++)for(auto k:branch==4?std::span<const K>(defenses):catalogue(branch)){
            if(tier(k)!=level||superweapon(k)||(north&&g.restriction(0,k)))continue;
            auto& t=profile(k);
            float step=level==1?58.f:68.f;
            float u=bx+12+float(idx%3)*108,v=by+159+(idx/3)*step;
            Rect tile{u,v,104,step-4};
            bool hot=tile.contains(mouse);
            bool factory=!inBattle||g.built(0,t.factory);
            art.fill(tile,hot?0x375768:0x173343,1,4);
            art.portrait(k,livery(0),{u+13,v+1,78,tile.h-30},live||!inBattle?1.f:.56f);
            art.text(t.shortName,{u+3,tile.bottom()-33,98,17},13,paper,true,Align::Center);
            art.text(branch==4?L"防御":profile(t.factory).shortName,{u,tile.bottom()-16,104,15},11.4f,factory?subtle:0xeeb487,true,Align::Center);
            if(hot)art.stroke(tile,color,1.25f,1,4);
            zone(tile,Op::Inspect,ix(k));idx++;
        }
        if(level==2){
            art.line({bx+15,by+439},{bx+329,by+439},trim);
            art.text(L"前置被毁或遭接管时",{bx+19,by+447,305,28},16,gold,true);
            art.text(L"已出厂的部队保留。未完成的受限订单自动取消，资金全部返还。重新部署研究所即可恢复相应科技。",{bx+19,by+475,308,86},15,subtle,false,Align::Left,1,true);
        }
        if(level==3){
            for(int i=0;i<2;i++){
                K k=i?K::Pulse:K::Orbital;
                auto& t=profile(k);
                Rect b{bx+12,by+368+i*100.f,320,95};
                art.fill(b,b.contains(mouse)?0x344a67:0x20324b,1,4);
                art.portrait(k,livery(0),{b.x+3,b.y+4,111,86});
                art.text(std::wstring(t.name)+(i?L"   C":L"   Z"),{b.x+117,b.y+7,201,29},17,colorOf(k),true);
                art.text(i?L"电磁压制":L"战略打击",{b.x+117,b.y+37,190,24},14,paper);
                art.text((inBattle?g.factions[0]:player)==Faction::Gale?(i?L"敌阵瘫痪，友军过载":L"中心落弹，环形追击"):(i?L"敌阵瘫痪，净化友军":L"聚焦贯穿，友军得盾"),{b.x+117,b.y+62,196,28},14,subtle);
                zone(b,Op::Inspect,ix(k));
            }
        }
    }
    art.text(north?L"初始资金  $10,000    ·    你和南线友军全程共享视野，各自管理部队、生产线和资金。":
        inBattle&&g.blitz?L"巅峰决战   ·   无需电力和科研，保留机场机位、弹药和人口上限。打断超武需要摧毁或封锁发射设施。":L"超级武器会公开位置。预警期间摧毁设施、切断供电、封锁武器或摧毁科技前置，均可打断引导。",
        {x+28,y+683,1050,32},15,subtle);
    art.text(north?L"兵种需要图标下方的生产建筑。生产栏标记「禁用」的项目在本关无法解锁。":
        L"兵种需要图标下方的生产建筑。按 Shift+B 打开防御栏，建造围墙、炮塔或超武。",{x+28,y+735,778,43},15,paper,true);
    if(inBattle&&!g.drill&&!g.blitz&&!north){
        K next=!g.built(0,K::Refinery)?K::Refinery:!g.built(0,K::Academy)?K::Academy:K::Lab;
        auto* existing=g.first(0,next);
        bool ordered=g.count(0,next,true)>0;
        std::wstring action=existing?L"查看":finished(next)?L"放置":ordered?L"查看队列":L"预制";
        if(!ordered&&(!g.first(0,K::Base)))action=L"返回基地";
        else if(!ordered||existing||finished(next))action+=profile(next).name;
        button({x+814,y+731,262,48},action,Op::Research,ix(next),true);
    }else button({x+814,y+731,262,48},L"返回    Esc",Op::Back,0,true);
}
void App::drawStrategy(){
    auto& g=sim();if(g.drill)return;
    const bool distant=view.zoom<8.5f;
    float top=largeRadar?miniMap().bottom()+14.f:76.f;
    for(int s=0;s<2;s++)for(K k:{K::Orbital,K::Pulse}){
        auto* u=g.first(s,k);if(!u||(s&&!u->ready()))continue;
        bool aiming=current()==u&&mode==Mode::Salvo;
        bool ready=g.powered(*u)&&u->cooldown<=0;
        auto* active=g.pending(u->id);
        Rect box{view.area.right()-203.f,top,188,distant?34.f:46.f};
        RGB tag=colorOf(k),role=s?danger:tag;
        art.fill(box,box.contains(mouse)?0x304555:0x0a1b29,.952f,4);
        art.stroke(box,aiming||active?paper:ready?role:trim,aiming?1.9f:1.15f,.93f,4);
        art.fill({box.x+1,box.y+2,3,box.h-4},role);
        if(distant){
            std::wstring prefix=s?L"敌方 ":k==K::Orbital?L"Z  ":L"C  ";
            art.text(prefix+profile(k,s).shortName,{box.x+10,box.y,90,31},13.5f,role,true);
            art.text(aiming?L"指定目标":g.strategicStatus(*u),{box.x+94,box.y,84,31},13.5f,ready?paper:subtle,true,Align::Right);
        }else{
            art.portrait(k,livery(s),{box.x+7,box.y+2,49,40});
            art.text((s?L"敌方  ":k==K::Orbital?L"Z   ":L"C   ")+std::wstring(profile(k,s).shortName),{box.x+57,box.y+1,126,21},13.5f,role,true);
            art.text(aiming?L"指定目标":g.strategicStatus(*u),{box.x+57,box.y+20,126,20},13.5f,ready?paper:subtle,true);
        }
        float fraction=active?1-(g.clock-active->start)/active->duration:1-u->cooldown/cooldowns[ix(k)];
        art.fill({box.x+6,box.bottom()-4,(box.w-9)*fraction,2},role);
        if(!s&&ready)zone(box,Op::Aim,ix(k),0,L"选中后点击战场或小地图锁定目标");
        else zone(box,Op::ShowStrike,u->id,0,active?L"定位即将命中的区域":L"定位超级武器");
        top+=box.h+5;
    }
    if(g.impossible()&&radioVisible)drawRadio(top);
}
void App::collectStrategicEffects(){
    auto& g=sim();
    auto at=[&](P p,float y=0.f){return view.project(p,y);};
    float zoom=view.zoom,ratio=std::sin(view.elevation);
    auto circle=[&](XY c,float r,RGB color,float stroke,float opacity){
        if(r>0&&opacity>.002f)particles.circle(c,r,r*ratio,color,stroke,opacity);
    };
    auto glow=[&](XY p,float radius,RGB light,float brightness){
        particles.glow(p,radius*1.42f,radius*1.35f,light,brightness);
        particles.glow(p,radius*.69f,radius*.69f,0xe8ffff,brightness*.93f);
        particles.glow(p,radius*1.44f,radius*.21f,0xffffff,brightness*.71f);
    };
    for(auto& e:g.entities)if(e.ready()&&g.shown(e)&&building(e.kind)&&(superweapon(e.kind)||e.kind==K::Lab)){
        float roof=e.kind==K::Orbital?4.3f:e.kind==K::Lab?3.5f:5.28f;
        XY head=at(e.p,roof);
        if(!view.area.inset(-70).contains(head))continue;
        auto* guiding=g.pending(e.id);
        RGB color=colorOf(e.kind);
        if(g.powered(e)){
            glow(head,zoom*(guiding?3.2f:1.36f),color,.61f+.24f*std::cos(g.clock*3.f));
            if(guiding){
                float phase=(g.clock-guiding->start)/guiding->duration;
                XY peak=at(e.p,7+phase*23);
                particles.line(head,peak,color,zoom*.65f,.28f);
                particles.line(head,peak,0xfff2d7,zoom*.13f,.91f);
                for(int n=0;n<4;n++){
                    float u=std::fmod(g.clock*1.18f+float(n)*.25f,1.f);
                    circle(at(e.p,roof+7*u),zoom*(2.f-u),color,2,1.f-u);
                }
            }
        }
    }
    auto target=[&](P p,K kind,int side,float t,bool preview,bool wing){
        float rad=blastRadius(kind)*zoom;
        XY c=at(p);if(!view.area.inset(-rad-10).contains(c))return;
        RGB color=side?danger:wing?amber:kind==K::Orbital?cyan:colorOf(kind);
        if(!g.arena.inside(p))color=danger;
        float intensity=preview?.14f:.14f+.05f*std::sin(g.clock*11);
        circle(c,rad,color,0,intensity);circle(c,rad,ink,4,.74f);circle(c,rad,color,2,.99f);
        if(wing&&kind==K::Orbital){
            for(int n=0;n<Rain::pieces;n++){
                XY centre=at(p+Rain::offset(n));
                circle(centre,Rain::radius(n)*zoom,color,1.35f,.84f);
                particles.circle(centre,3.4f,3.4f,color,0,.93f);
            }
        }else circle(c,rad*.57f,color,1.2f,.68f);
        if(!preview)circle(c,rad*(1.f-t),paper,2.47f,.71f);
        for(int n=0;n<24;n++){
            P d=aim(2.f*pi*n/24.f)*(rad/zoom);
            particles.line(at(p+d*(n%3==0?.88f:.965f)),at(p+d),color,n%3==0?3.f:1.7f,.91f);
        }
        particles.line({c.x-19,c.y},{c.x+19,c.y},color,2.1f);
        particles.line({c.x,c.y-19},{c.x,c.y+19},color,2.1f);
        if(!preview&&view.area.inset(56).contains(c)){
            std::wstring caption=std::wstring(rule(kind,wing?Faction::Gale:Faction::Seawall).shortName)+L"   引导中";
            Rect bar{c.x-72,c.y-57,144,29};
            battleCaptions.push_back({bar,std::move(caption),color,t});
        }
    };
    if(mode==Mode::Salvo&&view.area.contains(mouse)&&!miniMap().contains(mouse))
        if(auto* e=current();e&&globalSkill(e->kind))target(view.world(mouse),e->kind,0,0,true,e->wing());
    for(auto& b:g.missions)target(b.p,b.kind,b.side,bound((g.clock-b.start)/b.duration,0.f,1.f),false,b.wing);
    for(auto& fx:g.effects){
        float t=bound((g.clock+tween()*timeStep-fx.begin)/fx.life,0.f,1.f),fade=1.f-t;
        if(fx.kind==Fx::RepairLink||fx.kind==Fx::Intercept){
            if(!g.visible(fx.a)&&!g.visible(fx.b))continue;
            bool friendly=fx.kind==Fx::RepairLink;
            XY startPos=at(fx.a,fx.h),end=at(fx.b,fx.h2);
            RGB c=friendly?good:0xfcd37a;
            particles.line(startPos,end,c,4.3f,fade*.19f);
            particles.line(startPos,end,c,1.6f,fade*.85f);
            glow(startPos+(end-startPos)*t,friendly?8.46f:13.4f,c,.92f);
            if(friendly){
                float phase=std::fmod(t+.5f,1.f);
                particles.glow(startPos+(end-startPos)*phase,12,12,good,.81f*fade);
                particles.glow(end,19,19,good,fade*.8f);
            }else{
                particles.glow(end,26,24,0xff8e45,fade);
                particles.circle(end,25*t,25*t,0xffdfa7,1.73f,fade);
            }
            continue;
        }
        if(fx.kind==Fx::Scan){
            if(fx.side)continue;
            float phase=std::fmod(3.5f*t,1.f);
            circle(at(fx.a),zoom*fx.radius,cyan,1.37f,.7f*fade);
            circle(at(fx.a),zoom*fx.radius*phase,cyan,2.8f,1-phase);
            continue;
        }
        if(fx.kind!=Fx::Beam&&fx.kind!=Fx::Shock)continue;
        bool beam=fx.kind==Fx::Beam;
        XY c=at(fx.a);
        float r=fx.radius*zoom;
        if(!view.area.inset(-r-60).contains(c))continue;
        RGB tint=beam?0x45caff:0xc387ff;
        float blast=1.f-std::pow(1.f-t,4.f);
        circle(c,r*blast,tint,0,.17f*fade);
        circle(c,r*blast,tint,9,fade*.64f);
        circle(c,r*blast,paper,2,fade);
        if(beam&&t<.64f){
            float strength=1.f-t/.64f;
            XY sky{c.x,-30};
            particles.line(sky,c,0x238ff8,zoom*5.5f*strength,.2f);
            particles.line(sky,c,0x56d6ff,zoom*3.36f*strength,.63f);
            particles.line(sky,c,0xb0fffa,zoom*1.8f*strength,.9f);
            particles.line(sky,c,0xffffff,zoom*.8f*strength,.98f);
            glow(c,zoom*8.8f*strength,0x78f5ff,1);
            for(int j=0;j<5;j++)circle(at(fx.a,j*2.3f+t*5),zoom*(.7f+j*.34f)*strength,0xb7fff8,2,strength);
        }
        for(int j=0;j<(beam?92:46);j++){
            float a=j*2.399963f;
            P d=aim(a);
            float v=.4f+.6f*std::abs(std::sin(j*7.557f));
            if(beam){
                float ht=(6.f+7*v)*4*t*fade;
                float distance=fx.radius*t*v;
                XY q=at(fx.a+d*distance,ht);
                particles.line(at(fx.a+d*(distance-.49f),ht-.58f),q,j%3?0x81eaff:0xe6ffff,2.64f,fade);
                particles.circle(q,zoom*.15f,zoom*.15f,0xbafffa,0,fade);
            }else{
                XY prev=c;
                for(int i=1;i<=8;i++){
                    float off=std::sin(2.51f*i+a*5+g.clock*23)*.34f;
                    P q=fx.a+d*(fx.radius*blast*float(i)/8*v)+aim(a+pi/2)*off;
                    XY next=at(q,1.f+off);
                    particles.line(prev,next,j%3?0x8caaff:0xf0d2ff,1.5f,.83f*fade);
                    prev=next;
                }
            }
        }
        glow(c,r*.24f*fade,beam?0xabfffb:0xacacff,fade);
    }
}
}
