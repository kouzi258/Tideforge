#include "app.hpp"

namespace forge {
namespace {
struct Brief {const wchar_t* title;const wchar_t* action;const wchar_t* note;};
using enum Lesson;
constexpr Brief fieldGuide[]={
    {L"展开指挥部",L"左键点金圈里的基地车，再按 F 展开。\n也可点右下角的「展开基地」。",
        L"滚轮缩放，中键拖动。H 回基地，Ctrl + H 选中基地。\n练习中没有敌军主动出击，可以慢慢操作。"},
    {L"建立第一条矿线",L"按 B 打开建筑栏，按 W 预制精炼厂。\n再按 W，左键点金矿或配套的金色地基。",
        L"开局有 4,000。精炼厂花费 2,500，附送一辆矿车。\n每个矿位只能有一辆矿车作业，留出中间的通道。"},
    {L"给基地供电",L"依次按 B、Q 预制发电站，再按 Enter。\n点金圈附近的空地。按住 Alt 可以吸附空位。",
        L"右侧电力显示用电和发电。缺电会拖慢生产，炮塔也会停火。\n靠近基地建造，让建筑之间留出通道。"},
    {L"收取第一车矿石",L"观察矿车装矿、返回精炼厂并交矿。\n若它停下了，选中矿车再右键点金矿。",
        L"每车矿石收入 250，标准往返约 10 秒。\n点上方的「常速」可加快演习，空格可以暂停。"},
    {L"建设兵营",L"按 B、E 预制兵营，再按 Enter 选址。\n绿色表示能放下，靠近已有建筑可以扩建。",
        L"主建筑和防御可以同时预制，Shift + B 打开防御栏。\n右键撤单可退款，Ctrl + 退格撤回最新一笔订单。"},
    {L"训练两名步兵",L"按 I 打开步兵栏，按两次 Q 训练步兵。\n等待他们出营，试着用左键拖框选兵。",
        L"Shift + 左键批量生产，Shift + 右键批量撤单。\n选中兵营，右键地面设集结点，X 撤销。"},
    {L"招募工程师",L"按 I，按住 Ctrl 再按 A，训练一名工程师。\n也可以直接点步兵栏里的工程师。",
        L"按住 Ctrl 可以查看后排卡片的快捷键。\n工程师可以接管设施、抢修受损建筑，还能游泳。"},
    {L"夺取补给站",L"点「定位」选中工程师，右键金圈里的补给站。\n等他抵达并接管。作业期间别给他新命令。",
        L"接管消耗一名工程师。首次占领奖励 500，之后每 5 秒收入 30。\n占领医院可治疗步兵，汽修厂能修复车辆。"},
    {L"学习战地协议",L"按 F9 打开战地协议，选首行任意一项。\n按 Enter 或点「学习协议」，Esc 返回。",
        L"时间和战损都会增加点数，每局最多学五项。\n同一列从上往下学习，主动技能在左侧施放。"},
    {L"编成一支突击队",L"按 F2 选中作战部队，再按 Ctrl + 1 编队。\n也可框选至少两人，点下方空队标保存。",
        L"按数字召回，连按两次定位。Shift 加选，Tab 切换兵种。\n编队会保留，切换生产栏也不会清空选兵。"},
    {L"沿途接敌",L"按队号召回部队，按 A，左键点金圈。\n可直接点右上角小地图的金圈，等部队抵达。",
        L"右键空地是移动。攻击移动会沿途主动接敌。\nShift 可连点路标，退格撤回最后一步，X 停止。"},
    {L"摧毁东岸据点",L"按 F2，再按 A，左键点小地图的红圈。\n发现敌方指挥部后，右键集火，摧毁它。",
        L"单位接近后驱散迷雾。正式建筑、防御塔和基地车都要清除。\n围墙、野战堡、矿车和中立设施不影响胜负。"}
};
static_assert(std::size(fieldGuide)==int(Complete));

K lessonKind(Lesson step){
    switch(step){
    case Deploy:return K::MCV;
    case Mine:return K::Refinery;
    case Power:return K::Plant;
    case Income:return K::Hauler;
    case Barracks:return K::Barracks;
    case Infantry:return K::Rifle;
    case Capture:case Engineer:return K::Engineer;
    default:return K::None;
    }
}
const Entity* owned(const Game& g,K kind){
    for(const auto& e:g.entities)if(!e.side&&e.alive&&e.kind==kind)return &e;
    return nullptr;
}
bool ownsSupply(const Game& g){
    for(auto& site:g.relays)if(site.alive&&!site.side&&site.supply())return true;
    return false;
}
const Work* jobInProgress(const Game& g,K kind){
    for(const auto& e:g.entities)if(e.alive&&!e.side)
        for(const auto& w:e.queue)if(w.kind==kind)return &w;
    return nullptr;
}
P availableSite(const Game& g,K kind){
    auto* base=owned(g,K::Base);
    P origin=base?base->p:g.arena.bases[0];
    if(kind==K::Refinery){
        for(const auto& m:g.arena.mines)if(g.site(0,kind,m.pad,0,true).empty())return m.pad;
    }else{
        for(auto offset:{P{-9,0},P{0,9},P{-9,8},P{11,8},P{0,-10},P{14,0}})
            if(g.site(0,kind,origin+offset,0,true).empty())return origin+offset;
        for(int z=-14;z<=14;z+=2)for(int x=-14;x<=14;x+=2){
            P point=origin+P{float(x),float(z)};
            if(g.site(0,kind,point,0,true).empty())return point;
        }
    }
    return origin;
}
}
int Tutorial::trained(const Game& g)const{
    return int(std::count_if(g.entities.begin(),g.entities.end(),[&](const auto& e){
        return !e.side&&e.kind==K::Rifle&&e.id>roster;
    }));
}
bool Tutorial::done(const Game& g){
    switch(step){
    case Deploy:return g.built(0,K::Base);
    case Mine:return g.built(0,K::Refinery);
    case Power:return g.built(0,K::Plant);
    case Income:return g.sides[0].earned>g.sides[0].seaIncome;
    case Barracks:return g.built(0,K::Barracks);
    case Infantry:return trained(g)>=2;
    case Engineer:return g.count(0,K::Engineer)>0||ownsSupply(g);
    case Capture:return ownsSupply(g);
    case Protocol:return g.protocols[0].learned!=0;
    case Lesson::Group:
        for(int slot=1;slot<=squadCount;++slot){
            int n=0;
            for(const auto& e:g.entities)if(e.alive&&!e.side&&militaryUnit(e.kind)&&(e.groups&squadBit(slot)))++n;
            if(n>=2){squad=slot;return true;}
        }
        return false;
    case Advance:
        if(!advanced)return false;
        for(const auto& e:g.entities)if(!e.side&&e.alive&&militaryUnit(e.kind)&&
            (close(e.p,assembly,8.f)||close(e.p,g.arena.bases[1],16.f)))return true;
        return false;
    case Assault:return g.winner==0;
    default:return false;
    }
}
P Tutorial::objective(const Game& g)const{
    K kind=lessonKind(step);
    if(step==Capture){
        if(auto* site=g.find(relay);site&&site->side!=0)return site->p;
        for(auto& s:g.relays)if(s.alive&&s.supply()&&s.side!=0)return s.p;
    }
    if(step==Assault)return g.arena.bases[1];
    if(step==Advance)return assembly;
    if(step==Lesson::Group||step==Protocol)return World::invalid;
    if(step==Infantry&&owned(g,K::Barracks))return owned(g,K::Barracks)->p;
    if(auto* e=owned(g,kind))return e->p;
    if(kind==K::Plant||kind==K::Refinery||kind==K::Barracks)return availableSite(g,kind);
    if(kind==K::Rifle||kind==K::Engineer)if(auto* b=owned(g,K::Barracks))return b->p;
    if(auto* b=owned(g,K::Base))return b->p;
    return g.arena.bases[0];
}
void App::startTutorial(){
    closeDuel();resetCampaign();matchError.clear();editFunds(false);
    game=std::make_unique<Game>(-1,true,false,false,false,false,false,Faction::Seawall,Faction::Gale);
    auto& g=sim();
    // A small fixed garrison replaces the normal opponent. Keep contiguous
    // entity IDs and let normal mining, training, capture and victory rules run.
    while(!g.entities.empty()&&g.entities.back().side==1)g.entities.pop_back();
    lesson=std::make_unique<Tutorial>();
    auto& t=*lesson;
    t.enemyBase=g.spawn(1,K::Base,g.arena.bases[1]);
    for(auto offset:{P{-6,1},P{-6,4}})g.spawn(1,K::Rifle,g.arena.bases[1]+offset);
    for(auto& post:g.relays)if(post.supply()&&!post.seaborne){t.relay=post.id;break;}
    t.roster=int(g.entities.size());t.arrived=wall;
    g.refresh();g.visibility();g.begin();resetMatchScreen();
    t.checkpoint=std::make_unique<Game>(g);
    sound(Cue::Ready);
}
void App::updateTutorial(){
    auto& t=*lesson;auto& g=sim();
    if(g.winner>=0)return;
    while(t.step!=Assault&&t.done(g)){
        t.step=Lesson(int(t.step)+1);t.arrived=wall;t.extra=false;t.folded=false;
        t.checkpoint=std::make_unique<Game>(g);buttons.clear();sound(Cue::Ready,.66f);
        if(t.step==Capture)focusLesson();
    }
    if(t.step==Assault&&!t.spotted&&mode==Mode::Normal&&drag==Drag::None){
        if(auto* target=g.find(t.enemyBase);target&&g.shown(*target)){
            t.spotted=true;
            if(!view.area.inset(115).contains(view.project(target->p)))setView(target->p+P{-6,0},20);
            message(L"发现敌方指挥部，选中部队后右键集火",1);
        }
    }
}
void App::retryLesson(){
    auto& t=*lesson;
    if(!t.checkpoint)return;
    game=std::make_unique<Game>(*t.checkpoint);
    resetMatchScreen();t.arrived=wall;t.extra=false;t.folded=false;t.advanced=t.spotted=false;
    focusLesson();message(L"已返回本步起点",1);
}
void App::focusLesson(){
    auto& t=*lesson;auto& g=sim();
    P goal=t.objective(g);
    if(t.step==Protocol){dialog(Overlay::Protocols);return;}
    if(t.step==Capture){
        if(auto* e=g.first(0,K::Engineer)){
            auto p=e->p;choose({e->id});view.elevation=.97f;
            setView((goal+p)*.5f,std::min({22.f,view.area.w/(std::abs(goal.x-p.x)+24),view.area.h/(std::abs(goal.z-p.z)+31)}));
        }else{home();production=1;infantryTab=true;message(L"按 Ctrl + A 补充工程师，或在暂停菜单重练本步",2);}
    }else if(t.step==Lesson::Group||t.step==Advance||t.step==Assault){
        if(t.step==Lesson::Group||!current()||current()->side||building(current()->kind))choose(g.military(0));
        if(t.step==Lesson::Group){if(!selected.empty())frameGroup(selected);else home();}
        else setView(goal,19);
    }else{
        if(t.step==Deploy||t.step==Income)if(auto* e=g.first(0,lessonKind(t.step)))choose({e->id});
        if(t.step==Engineer||t.step==Infantry){production=1;infantryTab=true;}
        if(goal!=World::invalid)setView(goal,21);else home();
    }
}
Rect App::tutorialPanel()const{
    return {15,75,lesson&&lesson->folded?248.f:393.f,lesson&&lesson->folded?42.f:153.f};
}

void App::drawTutorial(){
    auto& t=*lesson;auto& g=sim();const auto& text=fieldGuide[int(t.step)];
    const auto box=tutorialPanel();
    auto step=t.step;
    auto kind=lessonKind(step);
    auto* work=jobInProgress(g,kind);
    const auto pulse=.7f+.28f*std::sin(wall*4);
    auto goal=t.objective(g);
    if(work)for(auto& pin:sites)if(pin.receipt==work->receipt)goal=pin.point;
    auto color=step==Assault?danger:gold;
    if(goal!=World::invalid){
        XY at=view.project(goal),small=miniPoint(goal);
        float radius=step==Capture||step==Deploy||step==Assault?3.9f:step==Advance?5.5f:2.7f;
        if(battlefieldAt(at)&&drag==Drag::None&&!(mode==Mode::Site&&close(goal,buildPoint(view.world(mouse)),2.5f))){
            float d=bound(view.zoom*radius,18.f,105.f);
            art.circle(at,d,d*std::sin(view.elevation),ink,4,.68f);
            art.circle(at,d,d*std::sin(view.elevation),color,2.3f,pulse);
            if(at.y-d>view.area.y+18){
                XY p{at.x,at.y-d-3+3*std::sin(wall*4)};
                art.triangle(p+XY{-8,-10},p+XY{8,-10},p,color);
            }
        }
        art.circle(small,9,9,ink,4,.91f);art.circle(small,9,9,color,2.4f,pulse);
    }
    for(const auto& b:buttons){
        bool target=false;
        if(step==Deploy)target=b.op==Op::Activate&&current()&&current()->kind==K::MCV;
        else if(step==Protocol)target=b.op==Op::Protocols;
        else if(step==Lesson::Group)target=b.op==Op::Recall&&b.a==1;
        else if(step==Advance||step==Assault)target=b.op==Op::Advance;
        else if(step==Income||step==Capture)continue;
        else if(work&&building(kind))target=b.op==Op::Cancel&&b.b==work->receipt&&!pinned(work->receipt);
        else if(step==Infantry||step==Engineer)
            target=production==1&&infantryTab?b.op==Op::Buy&&b.a==ix(kind):b.op==Op::TrainTab&&b.a==4;
        else target=production==0?b.op==Op::Buy&&b.a==ix(kind):b.op==Op::BuildTab&&b.rect.x>=view.area.right();
        if(target&&mode==Mode::Normal)art.stroke(b.rect.inset(-1),gold,2,pulse,5);
    }
    art.fill(box,0x0a202b,.975f,6);art.stroke(box,0x426675,1,.93f,6);
    art.fill({box.x,box.y+9,3,24},gold);
    float x=box.x+15,y=box.y;
    auto n=int(step)+1;
    art.text((n<10?L"0":std::wstring{})+num(n)+L" / "+num(int(Complete)),{x,y+3,65,34},14,gold,true);
    art.text(text.title,{x+64,y+3,166,34},t.folded?15.f:18.f,paper,true);
    if(t.folded){art.text(L"＋",{box.right()-36,y+3,32,35},19,cyan,true,Align::Center);zone(box,Op::LessonFold);return;}
    zone(box,Op::Null);
    button({box.right()-63,y+7,54,26},L"收起",Op::LessonFold,0,false,{},12.5f);
    constexpr int total=int(Complete);
    float tick=(box.w-30)/total;
    for(int i=0;i<total;++i)art.fill({x+i*tick,y+41,tick-3,3},i<n-1?good:i==n-1?gold:trim);
    std::wstring copy=t.extra?text.note:text.action;
    if(!t.extra){
        if(step==Deploy&&owned(g,K::MCV)&&owned(g,K::MCV)->transform>0)copy=L"基地车正在展开，约需 3 秒。\n指挥部能预制建筑。保护好它，也可以按 F 迁址。";
        if(step==Mine||step==Power||step==Barracks){
            auto* base=owned(g,K::Base);
            if(!base)copy=L"先按 Ctrl + H 找到基地车，按 F 重新展开。\n遇到困难可按空格，再按 F2 重练本步。";
            else if(!work&&!owned(g,kind)){
                if(base->lane(kind)>=0)copy=L"主建筑栏已占用。右键下方的主建筑订单撤单。\n同一指挥部可以同时预制一座主建筑和一座防御建筑。";
                else if(g.sides[0].cash<rule(kind).cost)copy=L"资金不足。右键多余的订单可以退款。\n没有收入时按空格，再按 F2 重练本步。";
            }
        }
        if(work&&building(kind))copy=pinned(work->receipt)?L"已标记位置，完工后会自动部署。\n点下方订单可改址，右键撤单可全额退款。":
            work->fraction>=1?L"预制已完成。按 Enter 后，左键点金圈附近。\n位置被占时换一块空地，或按住 Alt 吸附。":L"预制中。现在按 Enter，左键点金圈附近。\n先标记位置，完工后会自动部署。";
        if(mode==Mode::Site&&placement==kind)copy=kind==K::Refinery?L"左键点金矿或配套地基，绿色预览表示可以部署。\n矿车会自动运行，记得给它留出通道。":L"左键点金圈附近，绿色预览表示可以部署。\n按住 Alt 吸附空位，右键退出选址并保留订单。";
        if(kind!=K::None&&building(kind)&&owned(g,kind)&&!owned(g,kind)->ready())
            copy=L"建筑正在展开，稍等片刻就能运转。\n点「教官提示」可以了解这个设施的用途。";
        if(step==Infantry||step==Engineer){
            int queued=g.count(0,kind,true)-g.count(0,kind);
            if(!owned(g,K::Barracks))copy=L"先按 B、E 重建兵营，再回到步兵栏。\n也可以按空格，再按 F2 重练本步。";
            else if(queued>0&&(step==Engineer||queued+t.trained(g)>=2))
                copy=L"训练订单已足够，等待新兵走出兵营。\n左键点下方订单能定位兵营，右键可以撤单。";
            else if(step==Infantry&&queued+t.trained(g)==1)copy=L"再训练一名步兵。按 I 回到步兵栏，按 Q 下单。\n有两人出营后即可继续。";
            else if(g.sides[0].cash<rule(kind).cost)copy=L"等待下一车矿石，或右键撤回其他订单。\n遇到困难可按空格，再按 F2 重练本步。";
        }
        if(step==Capture){
            if(auto* e=owned(g,K::Engineer)){
                if(e->order.type==Act::Engineer)copy=L"工程师正在执行任务，接近后需连续作业 4 秒。\n首次占领补给站奖励 500，此后每 5 秒收入 30。";
            }else copy=L"先按 I，再按 Ctrl + A 补充工程师。\n也可以按空格，在暂停菜单中重练本步。";
        }
        if(step==Advance)copy=t.advanced?L"部队正在沿途接敌，等待他们抵达金圈。\n中途停下时再按 A，左键点小地图的金圈。":
            L"按 "+num(t.squad%10)+L" 召回突击队。按 A，左键点金圈。\n可以点小地图上的金圈。目标是带部队抵达东岸。";
        if(step==Assault&&g.find(t.enemyBase)&&g.shown(*g.find(t.enemyBase)))copy=L"发现指挥部！框选部队，右键点敌方指挥部集火。\n胜利需要清除全部正式建筑、防御塔和基地车。";
    }
    art.text(copy,{x,y+46,box.w-26,59},t.extra?13.3f:14.4f,paper,false,Align::Left,1,true);
    std::wstring status=L"跟随金色标记";
    if(work)status=L"生产进度  "+num(int(work->fraction*100))+L"%";
    if(step==Infantry)status=L"新兵出营  "+num(t.trained(g))+L" / 2";
    if(step==Protocol)status=L"可用点数  "+num(g.protocols[0].points());
    if(step==Lesson::Group)status=L"已选择  "+num(int(selected.size()))+L" 个单位";
    if(step==Assault)status=L"敌方据点  "+num(g.holdingCount(1));
    if(step==Capture)if(auto* e=owned(g,K::Engineer);e&&e->work>0)status=L"接管进度  "+num(int(e->work*25))+L"%";
    art.text(status,{x,y+108,142,32},13.2f,wall-t.arrived<1.5f?good:cyan,true);
    button({x+149,y+108,97,32},t.extra?L"查看任务":L"教官提示",Op::LessonTips,0,t.extra,{},13.5f);
    button({x+253,y+108,109,32},step==Protocol?L"打开协议":L"定位",Op::LessonFocus,0,true,{},14);
}
void App::drawTutorialEnd(){
    const bool won=sim().winner==0;
    Rect box{(w()-542)*.5f,(h()-362)*.5f,542,362};
    art.fill(box,0x0a202b,.99f,9);art.stroke(box,trim,1.4f,1,9);
    const float x=box.x+32,y=box.y;
    art.text(L"断潮湾   /   新手教程",{x,y+22,470,35},16,gold,true);
    art.text(won?L"东岸据点已清除":L"基地失守",{x,y+66,474,52},30,won?good:danger,true);
    art.text(won?L"清除对方所有正式建筑、防御塔和基地车即可获胜。\n进入遭遇战，选「简单」就能练习独立指挥。":
        L"正式建筑和基地车都被摧毁了。\n可从本步起点继续，或重新练习开局。",{x,y+124,480,66},16,paper,false,Align::Left,1,true);
    art.text(L"训练用时  "+num(sim().frame/1200)+L" 分 "+num((sim().frame/20)%60)+L" 秒      累计收入  $"+num(sim().sides[0].earned),
             {x,y+195,475,34},15,subtle);
    button({x,y+240,478,48},won?L"进入遭遇战设置    Enter":L"重练本步    Enter",won?Op::PracticeBattle:Op::LessonUndo,0,true);
    button({x,y+300,231,39},L"重玩教程",Op::Tutorial);
    button({x+247,y+300,231,39},L"返回主菜单    Esc",Op::Confirm,1);
}
}
