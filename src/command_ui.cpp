#include "app.hpp"

namespace forge {
Rect App::squadBox(int slot,const SquadInfo* info)const{
    float x=commandStrip().x;
    const float step=std::min(81.f,(view.area.w-x-12)/squadCount);
    Rect cell{x+(slot-1)*step,h()-58,step-4,49};
    if(ctrl)return cell;
    if(!info){auto live=squadInfo(slot);return squadBox(slot,&live);}
    if(info->size()||info->sources)return cell;
    return {cell.center().x-13,cell.bottom()-26,26,24};
}
bool App::battlefieldAt(XY p)const{
    if(lesson&&tutorialPanel().contains(p))return false;
    if(campaign&&missionPanel().contains(p))return false;
    auto map=miniMap();
    const Rect exclusion=sim().drill?Rect{map.x-7,map.y-40,map.w+14,map.h+72}:map.inset(-6);
    if(!view.area.contains(p)||overProtocol(p)||exclusion.contains(p))return false;
    if(!sim().drill){
        if(Rect{15,h()-105,246,36}.contains(p))return false;
        if(p.y<h()-58&&std::any_of(buttons.begin(),buttons.end(),[&](const auto& b){
            return b.rect.contains(p)&&b.op!=Op::Null;
        }))return false;
    }
    if(!sim().drill&&p.y>=h()-58)for(int i=1;i<=squadCount;++i)
        if(squadBox(i).contains(p))return false;
    return true;
}
void App::drawSquads(){
    for(int i=1;i<=squadCount;++i){
        auto info=squadInfo(i);
        Rect box=squadBox(i,&info);
        bool over=box.contains(mouse);
        bool live=info.size()>0;
        if(!live&&!info.sources&&!ctrl){
            art.fill(box,over?0x183746:ink,over?.97f:.69f,4);
            if(over)art.stroke(box,cyan,1,1,4);
            art.text(num(i%10),box,13,over?cyan:subtle,true,Align::Center);
            zone(box,Op::Recall,i,0,L"单击保存当前选择，或按 Ctrl + 数字键编队。");
            continue;
        }
        auto title=num(i%10);
        bool selectedAll=!info.members.empty()&&std::all_of(info.members.begin(),info.members.end(),[&](Id id){
            return std::find(selected.begin(),selected.end(),id)!=selected.end();
        });
        auto edge=info.underFire?danger:selectedAll?gold:over?cyan:trim;
        art.fill(box,selectedAll?0x393627:over?0x183746:ink,live||over?.96f:.63f,4);
        art.stroke(box,edge,selectedAll||info.underFire?1.7f:1.f,live||over?1.f:.75f,4);
        art.text(title,{box.x+2,box.y+2,19,20},15,selectedAll?gold:live?cyan:paper,true,Align::Center);
        std::wstring tip=title+L" 队";
        if(live){
            art.portrait(info.icon,livery(0),{box.x+18,box.y+2,box.w-20,36});
            art.text(info.underFire?L"!":info.passengers?L"舱":L"",{box.x+1,box.y+21,24,18},12.7f,info.underFire?danger:paper,true,Align::Center);
            float ratio=float(info.hp)/info.maximum;
            art.fill({box.x+5,box.bottom()-7,box.w-10,3},trim);
            art.fill({box.x+5,box.bottom()-7,(box.w-10)*ratio,3},ratio>.52f?good:ratio>.25f?gold:danger);
            tip+=L"    "+std::wstring(profile(info.icon).shortName)+(info.size()>1?L"编队":L"")+ (ratio>.72f?L"    状态良好":ratio>.3f?L"    已受损":L"    急需支援");
            if(info.passengers)tip+=L"    部队已登乘";
            tip+=L"\n单击召回，双击定位。Shift 加选，Alt 只定位。";
        }else{
            art.text(L"+",box,21,over?cyan:subtle,true,Align::Center);
            tip+=info.sources?L"    等待增援":L"    单击保存当前选择";
        }
        if(info.sources){
            art.fill({box.right()-16,box.y+2,14,14},0x116a5b,1,3);
            art.text(L"+",{box.right()-16,box.y,14,16},14,paper,true,Align::Center);
            tip+=L"\n产线已绑定    新兵自动入队";
        }
        tip+=L"\nCtrl 保存，右键追加，Ctrl + Alt 清空。";
        if(auto* unit=current();unit&&!unit->side&&productionSite(unit->kind)&&unit->kind!=K::Refinery)
            tip+=unit->reinforce==i?L"\n右键解除此建筑的自动入队":L"\n右键让此建筑生产的部队自动入队";
        zone(box,Op::Recall,i,0,tip);
    }
}

namespace {
void serviceGlyph(Canvas& a,XY p,bool sell,RGB color,RGB back){
    if(sell){
        // Stacked coins. A short diagonal cut separates the rim from the face.
        for(float z:{4.f,0.f,-4.f}){
            a.fill({p.x-9,p.y+z-2,18,5},color,1,2);
            a.line(p+XY{-6,z+2},p+XY{6,z+2},back,1.4f);
        }
        a.circle({p.x,p.y-5},9,3.5f,color);
        a.circle({p.x,p.y-5},5,1.5f,back,1.2f);
    }else{
        a.line(p+XY{-6,6},p+XY{4,-4},color,4.5f);
        a.circle(p+XY{-6,6},3.5f,3.5f,color);
        a.circle(p+XY{-6,6},1.4f,1.4f,back);
        a.circle(p+XY{4.5f,-4.5f},5.6f,5.6f,color);
        a.line(p+XY{4,-4},p+XY{10,-10},back,5);
    }
}
}
void App::drawSiteCursor(){
    if(!siteTool()||!battlefieldAt(mouse)||popup()||drag!=Drag::None)return;
    auto& g=sim();
    const auto* e=g.find(hitAt(mouse));
    const bool sell=mode==Mode::Sell;
    const auto issue=siteIssue(e);
    const bool last=sell&&issue.empty()&&keepsInPlay(e->kind)&&g.holdingCount(0)==1;
    RGB tint=last||(!issue.empty()&&e)?0xff675b:sell?gold:good;
    std::wstring text=sell?L"出售":L"维修";
    if(e){
        if(!issue.empty())text=issue;
        else if(last)text=L"出售最后据点将战败";
        else if(sell)text=std::wstring(g.blitz?L"拆除 ":L"出售 ")+e->spec().shortName+
            (g.blitz?L" · 无返款":L"  +$"+num(e->saleValue()));
        else text=std::wstring(e->repair?L"停止维修 ":L"维修 ")+e->spec().shortName;
        auto c=view.project(e->p);
        float x=view.zoom*e->spec().width*.5f,y=view.zoom*e->spec().depth*.5f*std::sin(view.elevation);
        Rect foot{c.x-x,c.y-y,x*2,y*2};
        art.stroke(foot.inset(-2),ink,4,.95f,2);art.stroke(foot.inset(-2),tint,2,1,2);
    }
    const float width=54+15.f*text.size();
    Rect cue{bound(mouse.x+17,6.f,view.area.right()-width-6),bound(mouse.y+16,69.f,h()-42),width,33};
    art.fill(cue,last?0x6b1822:ink,.97f,4);art.stroke(cue,tint,1.6f,1,4);
    serviceGlyph(art,{cue.x+17,cue.center().y},sell,tint,last?0x6b1822:ink);
    art.text(text,{cue.x+33,cue.y,width-36,cue.h},14,last?paper:tint,true,Align::Center);
}
void App::drawRadarTools(){
    auto& g=sim();auto r=miniMap();
    auto* lead=current();
    auto alerts=radarAlerts();
    if(!g.drill){
        float x=w()-322,y=(g.arena.north?296.f:r.bottom())+7;
        if(g.arena.north)drawNorthRadio();
        for(int i:{0,1}){
            const bool sell=i==1,on=mode==(sell?Mode::Sell:Mode::Repair);
            Rect cell{x+i*71.f,y,67,35};
            const bool hot=cell.contains(mouse);
            RGB tint=sell?gold:good,back=on?tint:hot?0x2a4751:0x132f3d,glyph=on?ink:tint;
            art.fill(cell,back,1,4);art.stroke(cell,hot||on?tint:trim,1.2f,1,4);
            serviceGlyph(art,{cell.x+16,cell.center().y},sell,glyph,back);
            art.text(sell?L"出售":L"维修",{cell.x+28,cell.y,35,cell.h},13.8f,on?ink:paper,true,Align::Center);
            auto tip=sell?L"出售    Del    再点己方建筑立即执行。\n出售最后一个据点将战败。":L"维修    R    再点建筑开始或停止维修。\n修满自动停止，决战模式免费。";
            zone(cell,sell?Op::Sell:Op::Repair,0,0,std::wstring(tip)+L"\n按住 Shift 连续操作，右键或 Esc 取消。");
        }
        const bool fresh=!alerts.empty(),capture=fresh&&alerts.front().takeover();
        const bool urgent=fresh&&(capture||alerts.front().elapsed<8);
        Rect alert{x+142,y,102,35};
        art.fill(alert,urgent?0x7d1726:alert.contains(mouse)?0x334c57:0x102833,1,4);
        art.stroke(alert,urgent?0xff5549:trim,1.4f,1,4);
        art.circle({alert.x+10,alert.center().y},3.4f,3.4f,urgent?0xff6358:fresh?gold:good);
        art.text(capture?L"占领中":urgent?L"遇袭":fresh?L"近期":L"平稳",{alert.x+16,y,47,35},13.4f,urgent?paper:subtle,true,Align::Center);
        art.text(L"F5",{alert.x+66,y,31,35},13.7f,urgent?gold:cyan,true,Align::Center);
        zone(alert,Op::ShowContact,0,0,L"F5 优先定位正在被占领的建筑。\n连按轮换各处警报，保留选兵。");
        button({x+248,y,58,35},largeRadar?L"缩小 L":L"放大 L",Op::MapSize,0,largeRadar,
            L"L 切换大小。左键拖动镜头，右键下令。\n按住 Alt 右键忽略目标，Shift 追加指令。",12.7f);
    }else button({r.right()-112,r.y-40,117,32},largeRadar?L"缩小 L":L"战术地图 L",Op::MapSize,0,largeRadar);
    for(auto& mark:markers){
        float f=bound(wall-mark.when,0.f,1.f);
        auto p=miniPoint(mark.pos);art.circle(p,4+8*f,4+8*f,mark.color,2,1-f);
    }
    if(lead&&!lead->side&&lead->hasRally){
        XY p=miniPoint(lead->rally);RGB flag=lead->attackRally?gold:cyan;
        art.line(miniPoint(lead->p),p,flag,1.6f);
        art.line(p,p+XY{0,-11},paper,1.5f);art.triangle(p+XY{0,-11},p+XY{8,-8},p+XY{0,-5},flag);
    }
    protocolOnMap();
    // Draw over camera, orders and effects. Never paint over the centre
    // of an impact, so the player can still see which units are there.
    for(auto it=alerts.rbegin();it!=alerts.rend();++it){
        const auto& a=*it;
        if(!a.takeover()&&a.elapsed>=8.f)continue;
        const float pulse=.5f+.5f*std::cos(wall*(a.takeover()?10.f:6.6f));
        const float alpha=a.takeover()?1.f:bound((8-a.elapsed)*.52f,.15f,1.f);
        const float radius=(largeRadar?1.23f:1.f)*(a.takeover()?14.f:10.f)+pulse*1.8f;
        auto at=miniPoint(a.point);
        Rect box{bound(at.x-radius,r.x+2,r.right()-radius*2-2),
                 bound(at.y-radius,r.y+2,r.bottom()-radius*2-2),radius*2,radius*2};
        auto edge=pulse>.55f?0xff5144:0xff202f;
        art.stroke(box,0x390710,5,alpha*.93f,1);
        art.stroke(box,edge,2.7f,alpha,1);
        for(float sx:{box.x,box.right()})for(float sy:{box.y,box.bottom()}){
            art.line({sx,sy},{sx+(sx==box.x?5:-5),sy},0xffc3a5,1.1f,alpha);
        }
        if(a.takeover()){
            art.stroke(box.inset(4),0xff3b3e,1.5f,1,1);
            float tagY=box.y-16<r.y?box.bottom()+2:box.y-16;
            Rect bar{bound(box.center().x-19,r.x,r.right()-38),tagY,38,14};
            art.fill(bar,0x9f1124,.98f,2);art.text(L"占领",bar,11.4f,paper,true,Align::Center);
            art.fill({box.x-1,box.bottom()-2,box.w+2,5},ink);
            art.fill({box.x,box.bottom()-1,box.w*a.progress,3},0xffce60);
        }
    }
    if(!r.contains(mouse)||popup()||drag!=Drag::None)return;
    auto pick=pickMini(mouse);
    auto* target=g.find(pick.unit);
    auto p=miniPoint(pick.point);
    RGB color=alt?good:target&&target->side?danger:pick.ore>=0?gold:cyan;
    std::wstring action;
    if(mode==Mode::Airdrop&&campaign){
        action=campaign->dropIssue(g,pick.point);
        color=action.empty()?cyan:danger;
        if(action.empty())action=L"左键确认空投";
    }else if(mode==Mode::Protocol){
        action=g.protocolIssue(0,supportId,pick.point);
        color=action.empty()?gold:danger;
        if(action.empty())action=protocolSpec(supportId).name;
    }else if(siteTool())action=L"左键定位，回战场点建筑";
    else if(mode==Mode::Site)action=L"左键定位，再到战场放置";
    else if(mode==Mode::Ground||ctrl)action=L"强制攻击地面";
    else if(mode==Mode::Salvo&&lead)action=lead->spec().action;
    else if(mode==Mode::Landing)action=L"左键选择卸载地";
    else if(mode==Mode::Engineering)action=L"左键指定建筑";
    else if(mode==Mode::Patrol)action=shift?L"追加巡逻点":L"左键循环巡逻";
    else if(mode==Mode::Crush)action=L"左键碾压";
    else if(mode==Mode::Advance)action=lead&&building(lead->kind)?L"左键攻移集结":target?L"左键集火":L"左键攻移";
    else if(!g.blitz&&pick.ore>=0){
        auto* b=g.refineryAt(pick.ore);
        if(b&&b->commandGroup==Detachment::South)action=L"海堤友军矿区  ·  独立运营";
        else if(!b||b->side||!b->ready())action=L"金矿  ·  需在金色地基建厂";
        else if(g.minerAt(pick.ore))action=L"金矿  ·  已有矿车";
        else action=lead&&lead->kind==K::Hauler&&!lead->side?L"右键接替采矿":L"金矿  ·  矿车空缺";
    }
    else if(!lead||lead->side)action=L"左键拖动镜头";
    else if(building(lead->kind))action=productionSite(lead->kind)?L"右键设置集结点":L"左键拖动镜头";
    else if(alt)action=L"右键强制移动";
    else if(target&&(target->kind==K::Station||target->portHQ())&&lead->kind==K::Engineer)action=std::wstring(L"右键接管")+target->spec().shortName;
    else if(target&&target->drum())action=L"右键引爆 · 注意友军";
    else if(target&&target->garrisonable()&&infantry(lead->kind)&&target->side!=1)action=L"右键驻扎";
    else if(target)action=L"右键  ·  "+std::wstring(target->spec().name);
    else action=shift?L"右键追加路线":L"右键移动";
    art.circle(p,7,7,ink,3.f,.95f);art.circle(p,7,7,color,1.5f);
    float width=std::min(r.w-6,22+14.f*action.size());
    Rect tip{bound(p.x-width*.5f,r.x+3,r.right()-width-3),p.y<r.y+43?p.y+13:p.y-38,width,23};
    art.fill(tip,ink,.96f,4);art.text(action,tip,12.7f,color,true,Align::Center);
}

void App::drawRoute(bool radar){
    auto* unit=current();
    if(!unit||unit->side||building(unit->kind))return;
    auto& g=sim();
    Rect area=radar?miniMap():view.area;
    bool pointing=!popup()&&drag==Drag::None&&
        (mode==Mode::Patrol||mode==Mode::Advance||mode==Mode::Crush||(shift&&mode==Mode::Normal))&&
        (radar?area.contains(mouse):battlefieldAt(mouse));
    if(!radar&&!pointing&&unit->orders.empty()&&unit->order.type!=Act::Patrol&&unit->order.type!=Act::Ground&&unit->order.type!=Act::Garrison&&unit->order.type!=Act::Engineer)return;
    auto screen=[&](P p){return radar?miniPoint(p):view.project(p);};
    // Draw only the focused member's waypoints. Actual paths can detour
    // around terrain. An unseen target keeps its last known position.
    XY previous=screen(unit->p),tail=previous;
    int number=0;
    auto segment=[&](XY to,RGB color,bool preview){
        auto d=to-previous;
        float length=norm({d.x,d.y});
        if(length<1)return;
        auto dir=d*(1.f/length);
        float alpha=preview?.62f:.94f;
        float step=radar?(largeRadar?9.f:6.f):13.f;
        // Skip long offscreen dashes when the camera is close to the ground.
        auto visible=area.inset(-step);
        for(float i=0;i<length;i+=step){
            XY a=previous+dir*i;
            if(!visible.contains(a))continue;
            XY b=a+dir*std::min(length-i,step*(preview?.38f:.65f));
            art.line(a,b,ink,radar?2.8f:3.7f,alpha);
            art.line(a,b,color,radar?1.3f:1.9f,alpha);
        }
        float scale=radar?(largeRadar?4.8f:3.4f):7.5f;
        if(length>scale*4.6f){
            XY middle=previous+d*.54f,side={-dir.y,dir.x};
            art.triangle(middle+dir*scale,middle-dir*scale+side*(scale*.72f),middle-dir*scale-side*(scale*.72f),ink,alpha);
            art.triangle(middle+dir*(scale*.9f),middle-dir*(scale*.77f)+side*(scale*.54f),middle-dir*(scale*.77f)-side*(scale*.54f),color,alpha);
        }
    };
    auto goal=[&](const Order& o){
        if(o.type==Act::Idle||o.type==Act::Hold)return;
        P p=o.dest;
        if(o.type==Act::Mine&&o.mine>=0&&o.mine<int(g.arena.mines.size())){
            p=g.arena.mines[o.mine].p;
            if(auto* b=g.find(o.refinery);unit->cargo&&b&&!b->side)p=b->p;
        }
        if(auto* t=g.find(o.target);t&&g.shown(*t))p=t->p;
        if(!g.arena.inside(p))return;
        auto to=screen(p);
        RGB color=o.type==Act::Attack||o.type==Act::Ground||o.type==Act::Crush?danger:
                  o.type==Act::Patrol?cyan:o.type==Act::Advance||o.type==Act::Mine?gold:good;
        segment(to,color,false);
        bool home=o.leg==Leg::PatrolHome;
        if(!home)++number;
        float radius=radar?(largeRadar?7.f:3.f):10.f;
        if(area.inset(radius).contains(to)){
            art.circle(to,radius,radius,ink,0,.95f);
            art.circle(to,radius,radius,color,radar?1.1f:1.6f);
            if(!radar||largeRadar)art.text(home?L"回":num(number),
                {to.x-radius-2,to.y-radius-1,radius*2+4,radius*2+2},radar?10.2f:12.5f,color,true,Align::Center);
        }
        previous=to;
        if(!home||mode!=Mode::Patrol)tail=to;
    };
    if(!pointing||shift){
        goal(unit->order);
        for(const auto& o:unit->orders)goal(o);
    }
    if(pointing){
        previous=tail;
        RGB color=mode==Mode::Advance?gold:mode==Mode::Patrol?cyan:mode==Mode::Crush?danger:good;
        segment(mouse,color,true);
        if(!radar){
            art.circle(mouse,8,8,ink,3);art.circle(mouse,8,8,color,1.6f);
            art.line(mouse-XY{4,0},mouse+XY{4,0},color,1.5f);
            art.line(mouse-XY{0,4},mouse+XY{0,4},color,1.5f);
        }
    }
}

void App::drawRadio(float y){
    auto& g=sim();auto& expert=g.expert;
    if(expert.radio.empty())return;
    int total=int(expert.radio.size());
    int first=std::max(0,total-5);
    bool lineup=expert.showing()&&expert.parades>0;
    Rect feed{view.area.right()-248,y,233,37.f+(total-first)*31+(lineup?39:0)};
    const bool hot=g.clock-expert.radio.back().when<6;
    art.fill(feed,0x091c29,.94f,5);art.stroke(feed,hot?0xbc7764:trim,1.2f,.95f,5);
    zone(feed,Op::Null);
    art.fill({feed.x+9,y+12,7,7},hot?gold:danger,1,2);
    art.text(L"公屏",{feed.x+24,y+1,55,30},14.5f,paper,true);
    art.text(std::wstring(factionName(g.factions[1]))+L"  AI",{feed.x+67,y+1,109,30},13.6f,0xff947d,true);
    art.text(L"收起 O",{feed.right()-64,y+1,55,30},12.5f,subtle,true,Align::Right);
    zone({feed.x,y,feed.w,31},Op::Radio,0,0,L"收起公屏，按 O 恢复。");
    art.line({feed.x+8,y+31},{feed.right()-8,y+31},trim);
    y+=33;
    for(int i=first;i<total;i++,y+=31){
        auto& line=expert.radio[i];
        Rect row{feed.x+5,y,feed.w-10,30};
        bool link=line.point!=World::invalid;
        if(link&&row.contains(mouse))art.fill(row,0x255469,.83f,3);
        else if(i==total-1&&hot)art.fill(row,0x624128,.56f,3);
        art.text(g.clock-line.when<6?L"刚刚":L"早前",{row.x+4,row.y,48,row.h},12.3f,subtle);
        art.text(line.text,{row.x+55,row.y,147,row.h},line.text.size()<=4?16.8f:13.4f,i==total-1?gold:paper,true);
        if(link){
            art.text(L"›",{row.right()-21,row.y-1,18,row.h},20,cyan,true,Align::Center);
            zone(row,Op::RadioLook,i+1,0,L"定位这条消息的战场位置，保留当前选择。");
        }
    }
    if(lineup)button({feed.x+6,y+1,feed.w-12,34},L"定位步兵列阵",Op::RadioLook,0,false,
            L"查看敌军步兵的实际站位。对方列阵时仍然可以攻击。",14.2f);
}

void App::seeRadio(int index){
    auto& a=sim().expert;
    if(index<0||index>int(a.radio.size()))return;
    P p=index?a.radio[index-1].point:a.square;
    if(p==World::invalid)return;
    cancelMode();
    largeRadar=false;buttons.clear();
    if(!index){
        setView(p,std::min({41.f,view.area.w/32,view.area.h/20}));
    }else{
        setView(p,close(p,a.square,1)?35.f:24.f);
        markers.push_back({p,gold,wall});
    }
}
}
