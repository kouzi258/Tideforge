#include "app.hpp"

namespace forge {
namespace {
using D=ProtocolId;
constexpr RGB branchInk[]={0x65dfff,0x95b5ff,0x68ebbe,0xff826d,0xffbd62,0xdf9aff};
constexpr RGB metal(D id){return branchInk[int(id)/3];}
std::wstring binding(int n){return std::wstring(L"Alt ")+wchar_t(L'A'+supportKeys[n]-SDLK_A);}
int activeIndex(D id){
    int index=0;
    for(int n=0;n<protocolSlot(id);++n)index+=protocolSpec(protocolAt(protocolFaction(id),n)).active();
    return index;
}
void emblem(Canvas& art,XY origin,float r,Faction faction,RGB c){
    for(int j:{-1,1}){
        auto p=[&](float a,float b){return origin+XY{r*j*a,r*b};};
        if(faction==Faction::Seawall){
            art.triangle(p(0,.97f),p(.77f,.28f),p(.83f,-.51f),c,.87f);
            art.triangle(p(.17f,.42f),p(.48f,-.22f),p(.16f,-.36f),ink);
            art.line(p(.04f,-.66f),p(.88f,-.86f),c,r*.165f);
        }else for(int i=0;i<3;++i){
            float y=i*.37f;
            art.triangle(p(.075f,y-.18f),p(1.05f-i*.21f,y-.86f+i*.13f),p(.09f,y+.18f),c,1-.2f*i);
        }
    }
    if(faction==Faction::Seawall)art.line(origin+XY{0,-.7f*r},origin+XY{0,.32f*r},paper,r*.15f);
}
void symbol(Canvas& art,XY mid,float r,D id,RGB c,bool muted=false){
    // All icons use one 24-unit grid so that they stay readable on the rail.
    float k=r/12.f;
    RGB hi=muted?c:paper;
    auto pt=[=](float x,float y){return mid+XY{x,y}*k;};
    auto path=[&](std::initializer_list<XY> chain,float size=1.7f,RGB col=0,float alpha=1){
        XY prev=*chain.begin();
        for(auto d=chain.begin()+1;d!=chain.end();++d){
            art.line(mid+prev*k,mid+*d*k,col?col:c,std::max(1.f,size*k),alpha);prev=*d;
        }
    };
    auto facet=[&](XY a,XY b,XY d,RGB col=0,float alpha=1){
        art.triangle(mid+a*k,mid+b*k,mid+d*k,col?col:c,alpha);
    };
    auto ring=[&](float x,float y,float d,float width=0,RGB col=0){
        art.circle(pt(x,y),d*k,d*k,col?col:c,width*k);
    };
    auto ray=[&](int n,float inner,float end,float offset=0,float size=1.65f){
        for(int i=0;i<n;++i){
            XY d{std::cos(offset+2*pi*i/n),std::sin(offset+2*pi*i/n)};
            path({d*inner,d*end},size);
        }
    };
    auto bolt=[&](float scale){
        facet(XY{3,-10}*scale,XY{-7,2}*scale,XY{1,2}*scale,hi);
        facet(XY{-3,10}*scale,XY{-1,-2}*scale,XY{7,-2}*scale,hi);
    };
    auto cross=[&](float s){
        path({{-s,0},{s,0}},3,hi);path({{0,-s},{0,s}},3,hi);
    };
    switch(id){
    case D::Hull:
        path({{0,10},{-7,4},{-9,-7},{0,-10},{9,-7},{7,4},{0,10}});
        facet({-5,-4},{5,-4},{0,4},hi);
        path({{-10,3},{-7,9},{-3,11}},1.3f);path({{10,3},{7,9},{3,11}},1.3f);break;
    case D::Dome:
        for(int i=0;i<14;i++){
            float a=pi*i/14,b=a+pi/14;
            path({{-10*std::cos(a),4-11*std::sin(a)},{-10*std::cos(b),4-11*std::sin(b)}},1.6f);
        }
        path({{-5,3},{-4,-3},{0,-7},{4,-3},{5,3}},1.2f);
        path({{-11,6},{0,9},{11,6}},1.6f,hi);path({{-9,-1},{9,-1}},1.2f);break;
    case D::EMP:
        bolt(1.05f);path({{-6,-8},{-10,-4},{-10,3},{-7,7}},1.8f);path({{6,8},{10,4},{10,-3},{7,-7}},1.8f);break;
    case D::Aviation:case D::Run:{
        for(float s:{-1.f,1.f}){
            facet({0,-11},{0,6},{s*3,0},hi);facet({s*1,-5},{s*1,1},{s*11,4});
            facet({0,3},{s*5,8},{0,7},hi);
            if(id==D::Run){path({{s*8,6},{s*8,10}});path({{s*8,-6},{s*8,-2}},1.4f);}
        }
        if(id==D::Run)path({{0,8},{0,12}},1.5f);
        else path({{-11,7},{0,11},{11,7}},1.3f);
        break;
    }
    case D::Survey:
        ring(0,0,9.4f,1.5f);ring(0,0,5.2f,1.2f);
        facet({0,0},{0,-9},{7,-6},c,.58f);path({{0,0},{9,-8}},1.6f,hi);ring(-4,5,2,0,hi);break;
    case D::Turnaround:
        path({{-10,2},{-9,-5},{-4,-9},{3,-9},{8,-5},{10,0}});
        facet({5,-1},{12,-2},{9,5});cross(4);path({{-7,5},{-3,9},{4,9}},1.6f,hi);break;
    case D::Recovery:
        for(int i=0;i<3;++i){
            float t=i*2*pi/3;auto q=[&](float x,float y){return XY{x*std::cos(t)-y*std::sin(t),x*std::sin(t)+y*std::cos(t)};};
            path({q(-6,-2),q(-1,-10),q(4,-4)},2.1f);
            facet(q(6,-1),q(0,-3),q(6,-7),hi);
        }ring(0,0,2);break;
    case D::Swarm:
        cross(5);for(float a:{-1.f,1.f})for(float b:{-1.f,1.f}){
            path({{a*3,b*3},{a*6,b*6}},1.6f);
            ring(a*7.5f,b*7.5f,3,1.5f);
        }break;
    case D::Grid:
        path({{-9,3},{-9,-6},{0,-10},{9,-6},{9,3}},1.4f);bolt(.73f);
        for(float x:{-8.f,8.f})ring(x,6,2.1f);
        path({{-6,7},{0,10},{6,7}},1.2f);break;
    case D::Pursuit:
        for(int i=0;i<3;++i){float x=i*6.f-10;
            path({{x,-8},{x+7,0},{x,8}},2.4f,i==2?hi:c,1.f-(2-i)*.18f);
        }break;
    case D::Frenzy:
        facet({0,-12},{-3,4},{3,4},hi);
        for(float x:{-1.f,1.f}){
            facet({11*x,-6},{3*x,0},{4*x,7});facet({8*x,9},{2*x,6},{x,11});
        }break;
    case D::Drop:
        for(int i=-2;i<=2;++i){
            float x=i*4.f;
            facet({x-2,-2},{0,-11},{x+2,-2},i%2?hi:c);
        }
        path({{-10,-2},{-7,-8},{0,-10},{7,-8},{10,-2}},1.55f);
        path({{-9,-1},{-3,6},{3,6},{9,-1}},1.3f);path({{0,-1},{0,6}},1.4f);
        art.fill({mid.x-4*k,mid.y+5*k,8*k,5*k},hi);break;
    case D::Racks:
        for(float x:{-7.f,0.f,7.f}){
            float y=std::abs(x)*.48f-2;
            path({{x,y-5},{x,y+4}},3.8f,x==0?hi:c);
            facet({x-3,y+4},{x+3,y+4},{x,y+9},x==0?hi:c);
            path({{x-3,y-9},{x,y-5},{x+3,y-9}},1.6f);
        }break;
    case D::Flare:ring(0,0,8,1.6f);ray(4,5,12);ring(0,0,2.5f,0,hi);break;
    case D::Bounty:
        ring(0,0,9,2);path({{-4,0},{0,-5},{4,0},{0,5},{-4,0}},2,hi);break;
    case D::Mines:ring(0,0,6.8f,2);ring(0,0,2.4f,0,hi);ray(8,7,11);break;
    case D::Reactor:
        ring(0,0,2.4f,0,hi);
        for(int i=0;i<3;++i){
            float a=i*(2*pi/3)+pi*.5f;
            auto d=[](float u){return XY{std::cos(u),std::sin(u)};};
            facet(d(a)*4,d(a-.6f)*11,d(a+.6f)*11);
        }break;
    default:break;
    }
}
void pips(Canvas& art,XY p,const ProtocolState& t,float step){
    for(int i=0;i<int(protocolThresholds.size());++i){
        RGB col=i<t.level()-t.points()?cyan:i<t.level()?gold:trim;
        const XY m=p+XY{step*i,0};
        art.triangle(m+XY{-5,0},m+XY{0,-6},m+XY{5,0},col);
        art.triangle(m+XY{-5,0},m+XY{0,6},m+XY{5,0},col,.78f);
    }
}
}
Rect App::protocolDock()const{return {15,h()-62,246,53};}
Rect App::protocolKey(int row)const{
    // The enlarged tactical map leaves less vertical room. Reserve the
    // largest possible rail for this faction so new powers cannot cover it.
    float railTop=lesson?std::max(239.f,tutorialPanel().bottom()+92):239.f;
    float room=protocolDock().y-railTop-60;
    float step=std::min(64.f,room/3);
    int rows=std::max(1,int(room/step+.0001f));
    return {15+(row/rows)*step,railTop+(row%rows)*step,step-6,step-6};
}
bool App::overProtocol(XY p)const{
    if(spectator||sim().drill)return false;
    if(protocolDock().contains(p))return true;
    int n=0;
    for(int i=0;i<protocolsPerSide;++i){
        auto id=protocolAt(force(0),i);
        if(protocolSpec(id).active()&&sim().hasProtocol(0,id)&&protocolKey(n++).contains(p))return true;
    }
    return false;
}
void App::aimProtocol(D id){
    if(!validProtocol(id)||spectator||sim().drill)return;
    if(mode==Mode::Protocol&&supportId==id){cancelMode();return;}
    auto issue=sim().protocolIssue(0,id);
    if(!issue.empty()){
        message(std::wstring(protocolSpec(id).name)+L"    "+issue,2);
        sound(Cue::Reject,.56f);return;
    }
    cancelMode();mode=Mode::Protocol;supportId=id;
    sound(Cue::Order,.46f);
}
void App::drawProtocolRail(){
    const auto& g=sim();if(g.drill||spectator)return;
    auto& tree=g.protocols[0];
    auto dock=protocolDock();
    int left=tree.points();
    RGB rank=left?gold:cyan;
    bool over=dock.contains(mouse);
    art.fill(dock,ink,.96f,5);
    art.gradient(dock.inset(1),left?0x885633:0x276284,ink,over?.87f:.36f,.15f,true);
    art.stroke(dock,over?paper:rank,over?1.8f:1.15f,left?.83f+.15f*std::sin(wall*3):.61f,5);
    emblem(art,{dock.x+23,dock.y+23},15,force(0),rank);
    art.text(L"战地协议",{dock.x+46,dock.y+2,82,25},16,paper,true);
    pips(art,{dock.x+52,dock.y+35},tree,15);
    art.text(left?L"可用 "+num(left):tree.progress()<1?L"积累中":L"已满级",{dock.x+123,dock.y+2,64,42},14,rank,true,Align::Center);
    Rect f9{dock.right()-49,dock.y+11,38,25};
    art.fill(f9,rank,left?.96f:.16f,3);art.text(L"F9",f9,14,left?ink:rank,true,Align::Center);
    art.fill({dock.x+7,dock.bottom()-6,dock.w-14,2.8f},trim);
    if(tree.progress()>0)art.fill({dock.x+7,dock.bottom()-6,(dock.w-14)*tree.progress(),2.8f},rank);
    zone(dock,Op::Protocols,0,0,L"战地协议    F9\n战斗中逐渐积累经验。被敌方击毁的部队会加速升级。\n打开协议树时战斗暂停。");
    int n=0;
    for(int i=0;i<int(std::size(supportKeys));++i){
        auto id=supportKey(force(0),i);
        if(!g.hasProtocol(0,id))continue;
        auto tile=protocolKey(n++);auto& d=protocolSpec(id);
        bool focus=mode==Mode::Protocol&&supportId==id;
        bool hover=tile.contains(mouse);
        int rest=tree.remaining(id,g.frame);
        float charge=bound(1-rest*timeStep/d.cooldown,0.f,1.f);
        auto issue=g.protocolIssue(0,id);
        RGB col=focus?gold:issue.empty()?metal(id):subtle;
        art.fill(tile,ink,.98f,4);
        art.gradient(tile.inset(1),col,ink,focus?.6f:hover?.48f:.23f,.12f);
        art.stroke(tile,hover?paper:col,focus?2:1.2f,rest?.52f:.9f,4);
        float r=tile.w*.27f;
        symbol(art,tile.center()+XY{0,-7},r,id,col,rest>0);
        if(rest){
            art.fill({tile.x+1,tile.y+1,tile.w-2,(tile.h-2)*(1-charge)},ink,.6f);
            XY at=tile.center()+XY{0,-7};
            for(int j=0;j<26&&j<26*charge;++j){
                auto arm=[&](int a){return at+XY{std::sin(2*pi*a/26),-std::cos(2*pi*a/26)}*(r+3);};
                art.line(arm(j),arm(j+1),metal(id),2);
            }
        }
        art.text(binding(i),{tile.x,tile.bottom()-19,tile.w,16},12.5f,hover?paper:col,true,Align::Center);
        if(charge>0)art.fill({tile.x+3,tile.bottom()-3,(tile.w-6)*charge,2},metal(id));
        zone(tile,Op::ProtocolAim,int(id),0,std::wstring(d.name)+L"    "+binding(i)+L"\n"+d.detail+L"\n"+
             (issue.empty()?L"左键施放    右键取消":issue));
    }
}
// Observer-only. This panel reads the state at the current replay frame,
// so seeking cannot change orders, freeze a cast or lose a cooldown.
void App::drawProtocolComparison(XY origin){
    const auto& g=sim();
    for(int s:{0,1}){
        const auto& t=g.protocols[s];
        float x=origin.x+s*125,y=origin.y;
        RGB team=s?danger:cyan;
        art.text(s?L"红方":L"蓝方",{x,y,45,24},14,team,true);
        art.text(L"余 "+num(t.points())+L" 点",{x+40,y,78,24},13,t.points()?gold:subtle,true,Align::Right);
        art.fill({x,y+25,118,3},trim);
        if(t.progress()>0)art.fill({x,y+25,118*t.progress(),3},team);
        int row=0;
        auto slot=[&](){return Rect{x,y+36+row*43.f,118,38};};
        for(int n=0;n<protocolsPerSide;++n){
            D id=protocolAt(g.factions[s],n);
            if(!t.has(id))continue;
            auto& d=protocolSpec(id);
            auto rect=slot();
            const float wait=t.remaining(id,g.frame)*timeStep;
            const bool ready=wait==0;
            RGB tint=metal(id);
            art.fill(rect,0x112838,1,4);
            art.fill({x,rect.y+6,2,rect.h-12},tint);
            symbol(art,{x+18,rect.center().y},11.8f,id,tint,!ready);
            art.text(d.name,{x+34,rect.y,83,rect.h},14,ready?paper:subtle,true);
            if(d.active()){
                auto charge=bound(1-wait/d.cooldown,0.f,1.f);
                art.fill({x+5,rect.bottom()-4,108,2.6f},trim);
                if(charge>0)art.fill({x+5,rect.bottom()-4,108*charge,2.6f},tint);
            }
            ++row;
        }
        for(;row<int(protocolThresholds.size());++row){
            auto rect=slot();
            bool free=row<t.level();
            art.stroke(rect,free?gold:trim,1,.53f,4);
            art.text(free?L"等待选择":L"未解锁",rect,13,free?gold:subtle,false,Align::Center);
        }
    }
}
void App::drawProtocolTree(){
    const auto& g=sim();const auto f=force(0);
    const auto& t=g.protocols[0];const int points=t.points();
    float width=std::min(w()-94,1152.f);
    Rect b{(w()-width)/2,(h()-756.f)/2,width,756};
    RGB theme=f==Faction::Seawall?cyan:0xff906c;
    art.fill(b,0x081722,1,9);art.stroke(b,0x496874,1.3f,.9f,9);
    art.gradient({b.x+2,b.y+2,width-4,111},f==Faction::Seawall?0x18425b:0x5a2c32,ink,.89f,.1f,true);
    art.fill({b.x+30,b.y,b.w-60,2.5f},theme);
    const float x=b.x+30,y=b.y+14;
    emblem(art,{x+26,y+36},27,f,theme);
    art.text(L"战地协议",{x+70,y,170,41},29,paper,true);
    art.text(factionName(f),{x+210,y+6,180,36},17,theme,true);
    art.text(fullProtocols?L"协议演习已暂停    /    双方开局各有五点，分配后即可实战":L"战斗已暂停    /    经验随时间增长，遭受战损时加快升级",{x+70,y+43,534,25},15,subtle);
    float stat=b.right()-433;
    art.text(L"可用协议点  "+num(points),{stat,y+3,160,32},18,points?gold:paper,true);
    pips(art,{stat+161,y+19},t,19);
    art.fill({stat,y+45,242,4},trim);
    if(t.progress()>0)art.fill({stat,y+45,t.progress()*242,4},t.level()==5?gold:cyan);
    art.text(t.progress()==1?L"本局已满级":L"下一级",{stat,y+51,240,21},12.7f,subtle,false,Align::Right);
    button({b.right()-163,y+13,133,42},L"返回战场   F9",Op::Back);
    const float gap=19,span=(width-60-2*gap)/3;
    for(int col=0;col<3;++col){
        int branch=int(f)*3+col;
        const float left=x+(span+gap)*col,mid=left+.5f*span;
        const RGB tone=branchInk[branch];
        art.line({left,b.y+127},{mid-63,b.y+127},tone,1.1f,.39f);
        art.line({mid+63,b.y+127},{left+span,b.y+127},tone,1.1f,.39f);
        art.text(protocolBranches[branch],{left,b.y+105,span,43},19,tone,true,Align::Center);
        for(int row=0;row<3;++row){
            int slot=col*3+row;D id=protocolAt(f,slot);
            const auto d=protocolView(id,g.blitz);
            Rect box{left,b.y+157+row*129,span,101};
            bool owned=t.has(id),locked=!t.parent(id),focus=protocolSelection==slot,hot=box.contains(mouse);
            RGB edge=focus?gold:owned?tone:hot?paper:locked?0x2b4352:0x49616d;
            RGB swatch=locked?0x7892a1:tone;
            if(row){
                auto c=locked?trim:tone;
                art.line({mid,box.y-28},{mid,box.y-10},c,2,locked?.75f:1);
                art.triangle({mid-5,box.y-12},{mid+5,box.y-12},{mid,box.y-5},c);
            }
            art.fill(box,hot?0x203b4b:locked?0x0d202d:0x122b3a,1,6);
            if(owned||focus)art.gradient(box.inset(2),focus?gold:tone,ink,focus?.15f:.23f,.08f,true);
            art.stroke(box,edge,focus?2.f:1.15f,1,6);
            if(owned||focus)art.fill({box.x+2,box.y+14,3,box.h-28},edge);
            XY m{box.x+49,box.center().y};
            art.circle(m,31,31,0x03111f,0,.79f);art.circle(m,30,30,swatch,1.15f,.51f);
            symbol(art,m,21,id,swatch,locked);
            float nameAt=box.x+93;
            art.text(d.name,{nameAt,box.y+11,span-108,29},18.5f,locked?subtle:paper,true);
            art.text(d.summary,{nameAt,box.y+40,span-102,24},15,locked?0x829ba9:0xc9dce2);
            art.text(d.active()?L"指令   "+binding(activeIndex(id)):L"常驻效果",{nameAt,box.y+66,136,24},13,swatch,true);
            auto state=owned?L"已学习":locked?L"需前置":points?L"可学习":L"待升级";
            art.text(state,{box.right()-88,box.y+65,70,25},13,owned?good:locked?0x7892a1:points?gold:subtle,true,Align::Right);
            if(owned){
                float a=box.right()-27,b0=box.y+23;
                art.circle({a,b0},10,10,tone);
                art.line({a-5,b0},{a-1,b0+4},ink,2.3f);art.line({a-1,b0+4},{a+6,b0-4},ink,2.3f);
            }
            zone(box,Op::ProtocolPick,slot);
        }
    }
    auto id=protocolAt(f,protocolSelection);const auto d=protocolView(id,g.blitz);
    bool ready=t.parent(id)&&!t.has(id)&&points;
    Rect details{x,b.y+544,b.w-60,143};
    art.fill(details,0x102738,1,5);art.stroke(details,trim,1,.92f,5);
    art.fill({details.x,details.y+12,3,details.h-24},metal(id));
    art.text(d.name,{x+22,details.y+14,200,37},21,paper,true);
    art.text(d.active()?d.blind?L"主动指令    /    可穿透迷雾":L"主动指令    /    需要己方视野":L"常驻效果    /    本局生效",
        {x+180,details.y+18,392,32},14.5f,metal(id),true);
    art.text(d.detail,{x+23,details.y+47,details.w-342,74},16.4f,0xd3e1e3,false,Align::Left,1,true);
    Rect learn{details.right()-266,details.y+47,240,50};
    if(ready)button(learn,L"学习协议    Enter",Op::ProtocolLearn,0,true,{},17);
    else{
        art.fill(learn,ink,.84f,4);
        auto why=t.has(id)?std::wstring(L"已学习"):!t.parent(id)?L"先学习  "+std::wstring(protocolSpec(D(int(id)-1)).name):
            t.level()==5?L"本局已分配完毕":L"等待新的协议点";
        art.text(why,learn,16,t.has(id)?good:subtle,true,Align::Center);
    }
    art.text(L"方向键选择    /    回车学习    /    Esc 返回",{x,b.y+699,435,36},14,subtle);
    art.text(L"每项消耗一点，可跨列学习。沿同一列逐级解锁，本局无法重置。",{x+430,b.y+699,b.w-490,36},14,subtle,false,Align::Right);
}
}
