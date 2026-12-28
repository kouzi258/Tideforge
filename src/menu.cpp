#include "app.hpp"
#include <windows.h>
#include <shellapi.h>
#include <chrono>
#include <ctime>
#include <format>

namespace forge {
namespace fs=std::filesystem;

fs::path App::slotPath(int index)const{
    return saveRoot.empty()?fs::path{}:saveRoot/(L"skirmish-"+num(index+1)+L".tfs");
}
void App::refreshSlots(){
    for(int i=0;i<int(slots.size());++i)slots[i]=readSummary(slotPath(i));
    saveNotice.clear();slotProblem=false;
    if(saveRoot.empty()){saveNotice=L"无法访问用户存档目录";slotProblem=true;}
}
void App::storeMatch(bool replace){
    if(lesson||campaign||page!=Page::Match||(overlay!=Overlay::Save&&overlay!=Overlay::ReplaceSave))return;
    if(saveIndex<0||saveIndex>=int(slots.size())||saveRoot.empty())return;
    BookMark b{view.center,view.zoom,view.elevation,speed,production,largeRadar,infantryTab,radioVisible,selected,fullProtocols};
    b.rival=int(rivalMode);b.record=autoRecord;
    if(duel&&duel->hasBot()){
        try{b.botState=duel->botState();}
        catch(...){slotProblem=true;saveNotice=L"无法保存脚本对手的进度，已保留原存档";sound(Cue::Reject);return;}
    }
    if(writeSave(slotPath(saveIndex),sim(),b,replace)){
        refreshSlots();saveNotice=L"战局已保存";sound(Cue::Ready);
        if(duel&&autoRecord&&!duel->checkpoint(slotPath(saveIndex))){
            saveNotice=L"已保存战局，续局录像未能写入";slotProblem=true;
        }
    }else{
        refreshSlots();slotProblem=true;saveNotice=L"保存失败，请检查磁盘空间和目录权限";sound(Cue::Reject);
    }
    overlay=Overlay::Save;priorOverlay=Overlay::Pause;buttons.clear();
}
void App::showSlot(int slot){
    if(slot<0||slot>=int(slots.size())||saveRoot.empty())return;
    if(overlay==Overlay::Save){
        saveIndex=slot;
        if(slots[slot].state==SlotState::Empty)storeMatch(false);
        else dialog(Overlay::ReplaceSave);
        return;
    }
    if(page!=Page::Menu||front!=FrontPanel::Load||slots[slot].state!=SlotState::Ready)return;
    auto loaded=readSave(slotPath(slot));
    if(!loaded.game){
        refreshSlots();slotProblem=true;saveNotice=L"无法读取该战局，文件可能已损坏或版本不匹配";sound(Cue::Reject);return;
    }
    closeDuel();matchError.clear();game=std::move(loaded.game);
    auto& g=sim();auto& b=loaded.book;
    sites.clear();siteReturn.reset();cancelMode();markers.clear();buttons.clear();toast.clear();lastTrained=K::None;
    rivalMode=arena::Rival(b.rival);autoRecord=b.record;
    difficulty=bound(g.difficulty,0,3);mist=g.mist;largeMap=g.arena.large;
    if(!g.joint&&!g.drill)startFunds=g.openingCash;
    player=g.factions[0];enemy=g.factions[1];
    page=Page::Match;front=FrontPanel::Root;menuCursor=1;
    overlay=priorOverlay=Overlay::None;lastRecall=-1;contactIndex=0;lastContact=-10;
    speed=b.speed;accum=0;timeOfDay=g.clock;queuePage=0;radioVisible=b.radioVisible;
    largeRadar=b.largeRadar;fullProtocols=b.fullProtocols;protocolSelection=0;suggestedDock=World::invalid;
    view={};view.center=b.centre;view.zoom=b.zoom;view.elevation=b.elevation;layout();
    std::erase_if(b.selected,[&](Id id){return !g.find(id);});
    choose(std::move(b.selected));
    production=b.production;infantryTab=b.infantryTab;
    std::fill_n(arrows,4,false);
    if(!launchDuel(slotPath(slot),b.botState))return;
    sound(Cue::Ready);if(matchError.empty())message(L"已恢复战局",1);
}
void App::openManual(){
    if(testing)return;
    auto* raw=SDL_GetBasePath();
    if(!raw)return;
    auto root=fs::path(reinterpret_cast<const char8_t*>(raw));
    bool primer=online&&page==Page::Menu&&front==FrontPanel::Online;
    for(auto& base:{root,root.parent_path().parent_path(),fs::current_path()}){
        auto manual=base/L"docs"/(primer?L"新手与联机.html":L"指挥官手册.html");
        std::error_code ec;
        if(!fs::is_regular_file(manual,ec))continue;
        auto result=ShellExecuteW(nullptr,L"open",manual.c_str(),nullptr,nullptr,SW_SHOWNORMAL);
        if(reinterpret_cast<INT_PTR>(result)>32)return;
    }
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR,"铸潮",primer?"请从游戏目录打开 docs / 新手与联机.html":
        "请从游戏目录打开 docs / 指挥官手册.html",window);
}
void App::drawSaveList(float x,float y,float span,bool writing){
    constexpr const wchar_t* letters[]={L"A",L"B",L"C"};
    for(int i=0;i<int(slots.size());++i){
        auto& s=slots[i];Rect tile{x,y+float(i)*109,span,96};
        bool ready=s.state==SlotState::Ready;
        bool active=writing||ready;
        bool hot=active&&tile.contains(mouse);
        RGB hue=s.state==SlotState::Invalid?danger:hot?gold:ready?cyan:subtle;
        art.fill(tile,hot?0x193947:0x0e2531,.99f,6);
        art.stroke(tile,hot?hue:trim,1,1,6);
        art.fill({tile.x,tile.y+15,3,66},hue);
        art.text(letters[i],{tile.x+10,tile.y+8,52,76},24,hue,true,Align::Center);
        std::wstring name=L"空存档",detail=writing?L"点击保存当前战局":L"暂停战局后可保存";
        if(ready){
            name=s.blitz?L"巅峰决战":s.large?L"双岬海峡":L"断潮湾";
            name+=L"   /   "+std::wstring(factionName(s.player))+L"   ·   "+(s.rival==0&&s.difficulty<0?L"演练":rivalName(arena::Rival(s.rival),s.difficulty));
            std::time_t date=s.savedAt;std::tm local{};
            localtime_s(&local,&date);
            detail=std::format(L"{:04}-{:02}-{:02}    {:02}:{:02}     对手  {}",
                    local.tm_year+1900,local.tm_mon+1,local.tm_mday,local.tm_hour,local.tm_min,factionName(s.enemy));
        }else if(s.state==SlotState::Invalid){
            name=L"无法读取";detail=L"文件损坏，或由其他版本保存";
        }
        art.text(name,{x+68,tile.y+12,span-131,36},18,ready?paper:hue,true);
        art.text(detail,{x+68,tile.y+48,span-112,33},14.5f,subtle);
        if(active){
            art.text(writing?(s.state==SlotState::Empty?L"保存":L"覆盖"):L"进入",
                     {tile.right()-69,tile.y+28,50,40},15,hue,true,Align::Right);
            zone(tile,Op::ChooseSlot,i);
        }
    }
    art.text(saveNotice,{x,y+326,span,32},15,slotProblem?danger:good,true);
}
void App::drawSaveDialog(){
    bool confirm=overlay==Overlay::ReplaceSave;
    float height=confirm?283.f:552.f;
    Rect box{(w()-590)*.5f,(h()-height)*.5f,590,height};
    art.fill(box,0x0c202e,1,9);art.stroke(box,trim,1.4f,1,9);
    float x=box.x+36,y=box.y+28;
    art.fill({x,y,49,4},gold);
    art.text(confirm?L"覆盖已有战局？":L"保存战局",{x,y+12,500,48},28,paper,true);
    if(confirm){
        art.text(L"原存档将被当前战局替换，无法撤销。",{x,y+78,518,42},17,subtle);
        button({x,box.bottom()-86,249,50},L"保留原存档",Op::Back,0,true);
        button({x+266,box.bottom()-86,249,50},L"确认覆盖",Op::ConfirmWrite);
    }else{
        drawSaveList(x,y+78,518,true);
        button({x,box.bottom()-74,249,46},L"返回暂停菜单",Op::Back);
        button({x+266,box.bottom()-74,249,46},L"继续战斗",Op::Resume,0,true);
    }
}

void App::drawMenu(){
    if(front==FrontPanel::Online&&online){drawOnline();return;}
    if(front==FrontPanel::Campaign){drawBriefing();return;}
    const float x=std::max(56.f,w()*.069f),top=(h()-900)*.5f;
    const bool setup=front==FrontPanel::Setup,root=front==FrontPanel::Root;
    float span=root?395.f:front==FrontPanel::Difficulty?522.f:setup?465.f:515.f;
    // Expose the live terrain on the right. The dark left margin keeps
    // prompts legible at both the compact window and ultrawide ratios.
    art.gradient({0,0,w(),h()},0x07151f,0x07151f,.94f,0,true);
    art.gradient({0,0,x+span+285,h()},0x05151f,0x071622,.97f,0,true);
    art.gradient({0,h()*.68f,w(),h()*.32f},ink,0x04131e,0,.83f);
    art.gradient({0,0,w(),146},ink,ink,.41f,0);
    float lip=top+(root?64.f:setup?42.f:108.f);
    logo({x,lip},42);
    art.text(L"T I D E F O R G E",{x+57,lip,304,43},23,paper,true);
    if(root){
        art.text(L"铸 潮",{x-4,lip+54,390,121},93,paper,true);
        art.fill({x+3,lip+193,55,3},gold);
        art.text(L"前  线  指  挥",{x+75,lip+174,302,40},18,gold,true);
        Rect entry{x,lip+239,span,65};
        const auto training=Rect{x,entry.y,(span-11)*.5f,entry.h};
        bool learn=training.contains(mouse)||(!entry.contains(mouse)&&menuCursor==5);
        art.fill(training,learn?0x245459:0x10363f,.99f,5);art.stroke(training,learn?gold:0x378185,1.3f,1,5);
        art.text(L"新手教程",{x+16,entry.y+5,133,31},18,learn?gold:good,true);
        art.text(L"断潮湾 · 实战教学",{x+16,entry.y+33,154,25},13.3f,paper);
        art.text(L"T",{training.right()-38,entry.y+6,26,27},15,cyan,true,Align::Center);
        zone(training,Op::Tutorial);
        const auto battle=Rect{training.right()+11,entry.y,training.w,entry.h};
        bool duelHot=battle.contains(mouse)||(!entry.contains(mouse)&&menuCursor==6);
        art.fill(battle,duelHot?0x344e68:0x162f46,.99f,5);art.stroke(battle,duelHot?gold:0x497fa7,1.3f,1,5);
        art.text(L"联机对战",{battle.x+16,entry.y+5,133,31},18,duelHot?gold:cyan,true);
        art.text(L"1 对 1 · 公网 / 局域网",{battle.x+16,entry.y+33,162,25},13.3f,paper);
        art.text(L"P",{battle.right()-38,entry.y+6,26,27},15,cyan,true,Align::Center);
        zone(battle,Op::Online);
        constexpr const wchar_t* titles[]={L"对手选择",L"遭遇战",L"读取存档",L"对局回放",L"退出游戏"};
        Rect story{x,lip+315,span,51};
        bool storyHot=story.contains(mouse)||menuCursor==7;
        art.fill(story,storyHot?0x574932:0x332e25,.99f,5);
        art.stroke(story,storyHot?gold:0x997645,1.25f,1,5);
        art.text(L"逆潮夺港",{x+16,story.y,117,story.h},19,gold,true);
        art.text(L"战役教学   /   2 个支线",{x+133,story.y,201,story.h},14,paper);
        art.text(L"C",{story.right()-38,story.y,26,story.h},15,gold,true,Align::Center);
        zone(story,Op::MissionHub);
        Rect stack{x,lip+377,span,5*58.f-9};
        for(int i=0;i<int(std::size(titles));++i){
            Rect r{x,stack.y+58*i,span,49};
            bool hot=r.contains(mouse)||(!entry.contains(mouse)&&!story.contains(mouse)&&!stack.contains(mouse)&&menuCursor==i);
            RGB color=hot?ink:paper;
            art.fill(r,hot?gold:0x0c2331,hot?1:.94f,4);
            art.stroke(r,hot?0xffdd91:0x38505c,1,.93f,4);
            art.fill({x,r.y+10,3,r.h-20},hot?paper:trim);
            art.text(titles[i],{x+28,r.y,220,r.h},hot?22.f:20.f,color,true);
            if(i==1)art.text(L"巅峰决战   V",{r.right()-196,r.y,141,r.h},15,hot?ink:cyan,true,Align::Right);
            if(i==0)art.text(rivalName(rivalMode,difficulty),{r.right()-195,r.y,135,r.h},16,hot?ink:gold,true,Align::Right);
            XY c{r.right()-30,r.y+r.h*.5f};
            if(mainActions[i]==Op::OpenReplay){
                art.text(L"TFR  /  JSONL",{r.right()-196,r.y,141,r.h},14,hot?ink:cyan,true,Align::Right);
                art.line(c+XY{-5,-7},c+XY{-5,7},color,2);
                art.line(c+XY{-5,-7},c+XY{6,0},color,2);
                art.line(c+XY{-5,7},c+XY{6,0},color,2);
            }else if(mainActions[i]==Op::Exit){
                art.line(c+XY{-5,-5},c+XY{5,5},color,1.8f,.75f);
                art.line(c+XY{-5,5},c+XY{5,-5},color,1.8f,.75f);
            }else{
                art.line(c+XY{-5,-7},c+XY{2,0},color,2);
                art.line(c+XY{2,0},c+XY{-5,7},color,2);
            }
            zone(r,mainActions[i]);
        }
        button({x,lip+674,135,42},L"最近实战   L",Op::WatchPlayer,0,false,L"播放最近一局已保存的个人实战。",15);
        button({x+143,lip+674,122,42},L"最近战报",Op::PlayerReview,0,false,L"浏览双方态势、经济与生产时间线。",15);
        button({x+273,lip+674,122,42},L"录像目录",Op::PlayerFolder,0,false,L"每场战斗生成一份可播放录像和一份数据摘要。",15);
        if(!matchError.empty())art.text(matchError,{x,lip+722,span+90,58},15,0xffb48e,true,Align::Left,1,true);
        return;
    }
    button({x+span-105,lip,105,40},L"返回   Esc",Op::Back);
    art.text(setup?L"遭遇战":front==FrontPanel::Load?L"读取存档":L"对手选择",
        {x,lip+62,span,71},43,paper,true);
    if(front==FrontPanel::Load){
        art.text(L"选择战局，回到保存时的视角。",{x,lip+154,span,38},17,subtle);
        drawSaveList(x,lip+227,span,false);
        return;
    }
    if(front==FrontPanel::Difficulty){
        const float first=lip+158;
        const Rect stack{x,first,span,5*100.f-10};
        for(int i=0;i<int(duelChoices.size());++i){
            const auto& choice=duelChoices[i];
            const bool helm=i+1==int(duelChoices.size());
            Rect r{x,first+100.f*i,span,90};
            bool pick=choice.id==rivalIndex(),hot=r.contains(mouse)||(!stack.contains(mouse)&&i==menuCursor);
            RGB accent=helm||pick?gold:cyan;
            art.fill(r,hot?0x1a3945:helm?0x252d30:0x0d2430,.97f,5);
            art.stroke(r,pick?gold:hot?accent:helm?0x836d49:trim,1,1,5);
            if(pick||hot)art.fill({x,r.y+16,3,r.h-32},accent);
            art.text(L"0"+num(i+1),{x+16,r.y,38,r.h},18,pick||hot||helm?accent:subtle,true,Align::Center);
            art.fill({x+67,r.y+20,1,50},pick?gold:trim,.8f);
            art.text(helm&&study?study->title:choice.name,{x+87,r.y+10,285,35},22,helm||pick?gold:paper,true);
            art.text(helm&&study?study->description:choice.style,{x+87,r.y+46,span-99,30},15,subtle);
            if(pick)art.text(L"已选择",{r.right()-114,r.y+13,93,28},14,gold,true,Align::Right);
            zone(r,Op::Level,choice.id);
        }
        art.text(L"↑ ↓   切换        Enter   选择",{x,stack.bottom()+18,span,31},15,subtle);
        return;
    }
    float half=(span-12)*.5f,y=lip+145;
    art.text(L"对战阵营",{x,y,150,31},16,subtle,true);
    art.text(L"点击切换    /    Q 己方    E 对手",{x+155,y,span-155,31},14,cyan,true,Align::Right);
    y+=39;
    for(int side=0;side<2;side++){
        Faction f=force(side);bool wing=f==Faction::Gale;
        Rect r{x+(half+12)*side,y,half,108};RGB hue=side?danger:cyan;
        art.fill(r,r.contains(mouse)?0x244252:0x122837,.99f,4);art.stroke(r,r.contains(mouse)?hue:trim,1,1,4);
        art.fill({r.x+1,r.y+12,3,83},hue);
        art.portrait(wing?K::Tank:K::Siege,livery(side),{r.right()-109,y+10,106,82});
        art.text(side?L"对手":L"我方",{r.x+18,y+8,115,23},13,hue,true);
        art.text(factionName(f),{r.x+17,y+31,132,36},21,paper,true);
        art.text(wing?L"先手突袭":L"后期重装",{r.x+18,y+70,121,25},15,subtle);
        zone(r,Op::SetFaction,side,0,wing?L"快速出兵，冒险突击。持久战中要保护易损的部队。":
            L"前期靠工事、掩护和侦察生存，后期用重装部队推进。");
    }
    y+=116;
    button({x,y,half,48},L"双岬海峡    远域",Op::SwitchMap,1,largeMap,L"矿区分散在大陆、离岛和外海，适合长期运营。",16);
    button({x+half+12,y,half,48},L"断潮湾    紧凑",Op::SwitchMap,0,!largeMap,L"矿区接近双方基地，早期接敌更快。",16);
    y+=60;
    button({x,y,half,45},std::wstring(L"对手   ")+rivalName(rivalMode,difficulty),Op::ChooseDifficulty);
    button({x+half+12,y,half,45},mist?L"战场迷雾    开":L"战场迷雾    关",Op::Fog);
    y+=53;
    button({x,y,half,41},autoRecord?L"自动录像    开":L"自动录像    关",Op::ToggleRecord,0,autoRecord,
           L"仅保存本机战局指令与复盘数据。正常退出、重开或结束时自动保存。",15);
    button({x+half+12,y,half,41},L"打开录像目录",Op::PlayerFolder,0,false,L"录像保存在本机 Players 目录。",15);
    y+=49;
    art.text(L"双方开局资金",{x+3,y,138,40},16,paper,true);
    const auto fundsLabel=editingFunds?(fundDigits.empty()?std::wstring(L"输入数字"):fundDigits+L"▏"):num(startFunds);
    button({x+140,y,54,40},L"−",Op::SetFunds,-500,false,L"减少 500。方向键左右可调，按住 Shift 每次调 5000。",21);
    button({x+201,y,span-262,40},fundsLabel,Op::SetFunds,0,editingFunds,
           L"基地车开局，双方等额。直接输入 4000 至 50000，回车确认，Esc 取消。",17);
    button({x+span-54,y,54,40},L"＋",Op::SetFunds,500,false,L"增加 500。也可以直接输入开局资金。",19);
    y+=50;
    button({x,y,span-184,61},L"基地车开局    Enter",Op::Begin,0,true,L"从基地车开始，展开指挥部、建立经济并消灭对手。",19);
    button({x+span-172,y,172,61},L"AI 竞技场   F12",Op::Spectate,0,false,L"选择对战脚本、挑战陪练或观看录像。",18);
    y+=81;
    button({x,y-11,half,41},L"巅峰决战  ·  无限资源   V",Op::Blitz,0,true,
           L"双方满科技，16 座建筑、43 个单位、三点协议。无限资金与供电，自动补兵。按数字 1–5 调兵。",15);
    button({x+half+12,y-11,half,41},L"协议演习    满点   P",Op::ProtocolSkirmish,0,false,
           L"从海空前线开始，双方各有五点。开局暂停配点，正常遭遇战仍从一点开始。",16);
    const wchar_t* shortStarts[]={L"海岸攻防   F8",L"双雄前线   F7",L"超武决战   F9",L"步兵前线   F6",L"海空前线   F5",L"碾压演练   F4"};
    constexpr Op quick[]={Op::Coast,Op::Heroes,Op::Arsenal,Op::Infantry,Op::Front,Op::Drill};
    float col=(span-16)/3;
    y+=36;
    for(int i=0;i<6;i++)button({x+(i%3)*(col+8),y+52.f*(i/3),col,43},shortStarts[i],quick[i]);
    y+=102;
    art.fill({x,y,span,1},trim);y+=11;
    button({x,y,half,43},L"操作指南   F1",Op::Guide);
    button({x+half+12,y,half,43},L"装备图鉴   F3",Op::Archive);
    y+=52;
    button({x,y,half,43},L"游戏外帮助与参数",Op::Manual);
    button({x+half+12,y,half,43},L"操作与视听",Op::Settings);
}
}
