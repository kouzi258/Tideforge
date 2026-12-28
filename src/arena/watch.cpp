#include "arena.hpp"
#include "app.hpp"
#include <windows.h>
#include <commdlg.h>
#include <shellapi.h>
#include <chrono>
#include <format>
#include <fstream>
#include <stdexcept>

namespace forge {
namespace {
namespace fs=std::filesystem;
using arena::Playback;
using std::wstring;
using std::chrono::steady_clock;
using std::chrono::duration;

fs::path arenaFolder(){
    if(auto exe=SDL_GetBasePath()){
        fs::path path(reinterpret_cast<const char8_t*>(exe));
        if(!path.has_filename())path=path.parent_path();
        for(auto base:{path,path.parent_path(),path.parent_path().parent_path()}){
            std::error_code ec;
            if(fs::is_regular_file(base/L"arena/replays/showmatch.tfr",ec))return base/L"arena";
        }
    }
    return fs::current_path()/L"arena";
}
fs::path latestReplay(){
    fs::path latest;
    auto stamp=fs::file_time_type::min();
    auto visit=[&](const fs::path& p){
        if(p.empty())return;
        std::error_code ec;
        for(fs::directory_iterator it(p,ec),end;!ec&&it!=end;it.increment(ec)){
            if(it->path().extension()!=L".tfr"||!it->is_regular_file(ec))continue;
            auto time=it->last_write_time(ec);
            if(!ec&&time>stamp){stamp=time;latest=it->path();}
        }
    };
    visit(arena::replayRoot());
    std::error_code folderError;
    for(fs::directory_iterator it(arena::replayRoot(),folderError),end;!folderError&&it!=end;it.increment(folderError))
        if(it->path().filename().wstring().starts_with(L"Match-")&&it->is_directory(folderError))visit(it->path());
    auto runs=arenaFolder()/L"runs";
    std::error_code ec;
    for(fs::directory_iterator it(runs,ec),end;!ec&&it!=end;it.increment(ec))
        if(it->is_directory(ec))visit(it->path());
    return latest;
}
fs::path chooseFile(SDL_Window* win,const fs::path& dir,bool script=false){
    wchar_t path[32768]{};
    OPENFILENAMEW d{sizeof(d)};
    d.hwndOwner=static_cast<HWND>(SDL_GetPointerProperty(SDL_GetWindowProperties(win),SDL_PROP_WINDOW_WIN32_HWND_POINTER,nullptr));
    d.lpstrFilter=script?L"Python 脚本 (*.py)\0*.py\0\0":L"完整回放日志 (*.tfr, *.jsonl)\0*.tfr;*.jsonl\0指令回放 (*.tfr)\0*.tfr\0全局数据回放 (*.jsonl)\0*.jsonl\0\0";
    d.lpstrInitialDir=dir.c_str();
    d.lpstrFile=path;d.nMaxFile=DWORD(std::size(path));d.lpstrTitle=script?L"选择信任的 Python 脚本":L"打开对局回放日志";
    d.Flags=OFN_FILEMUSTEXIST|OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST|OFN_EXPLORER;
    return GetOpenFileNameW(&d)?fs::path(path):fs::path{};
}
wstring clockText(int ticks){
    return std::format(L"{:02}:{:02}",ticks/1200,ticks/20%60);
}
wstring frameTime(int ticks){
    return std::format(L"{}.{:02}",clockText(ticks),ticks%20*5);
}
wstring shortName(wstring name){
    if(name==L"Helm")return L"领航";
    if(name==L"Phoenix")return L"归潮";
    if(name==L"Breaker")return L"破阵";
    if(name==L"Breaker-preview")return L"破阵·对照";
    if(name==L"rush")return L"疾潮";
    if(name==L"harbor")return L"远港";
    if(name==L"student")return L"学徒";
    if(name==L"starter")return L"新兵";
    if(name==L"Roller")return L"铁辙";
    if(name==L"Nomad")return L"远帆";
    if(name==L"Drifter")return L"游弋";
    if(name==L"guard114")return L"反冲测试";
    if(name.size()>13){
        name.resize(12);
        if(name.back()>=0xd800&&name.back()<=0xdbff)name.pop_back();
        name+=L"…";
    }
    return name;
}
#include "lobby.inl"
enum class Control { Arrange,Pause,Slower,Faster,Auto,Overview,Home,Away,Open,Latest,Demo,Exit,Restart,Audio,Step,Seek,Protocols };
struct HitBox {Rect box; Control id;};
struct Highlight {int frame,side;wstring text;P point;};

// Renderer and simulation share one world only during drawing. It is restored
// before advancing even one frame, including when the window is resized.
struct Omniscient {
    Game& game;
    ByteMap& all;
    bool mist;
    Omniscient(Game& g,ByteMap& visible):game(g),all(visible),mist(g.mist){
        g.fog.swap(all);g.mist=false;g.observerDraw=true;
    }
    ~Omniscient(){game.fog.swap(all);game.mist=mist;game.observerDraw=false;}
};

struct Spectator {
    Lobby lobby;
    App& parent;
    App app;
    Canvas& art;
    std::unique_ptr<Playback> film;
    fs::path current;
    ByteMap all{World::cells};
    bool protocolPanel=false;
    std::array<ProtocolState,2> observed{};
    std::vector<std::pair<Rect,P>> feedTargets;
    bool paused=false,automatic=true,leaving=false,muted=false,active=true,dragging=false,radar=false,invalid=false;
    bool scrubbing=false;
    int preview=0,speed=2,seek=-1,follow=-1,lastFocus=-100,latestLoss[2]{},lastTech[2]{1,1},lastLaunch[2]{};
    float elapsed=0,wall=0,retry=0,toastUntil=0;
    P dragStart{},aim{};
    float zoomGoal=16;
    wstring toast,caption;
    std::vector<HitBox> hit;
    std::deque<Highlight> feed;
    std::vector<Highlight> history;
    int newsThrough=0;
    static constexpr float tempos[]={.25f,.5f,1,2,4,8,16};
    wstring tempoLabel()const{return std::format(L"×{:g}",tempos[speed]);}
    static constexpr float rail=284,head=78,foot=80;
    static constexpr RGB dark=0x07151e,mutedInk=0x102531,lineColor=0x264351;
    explicit Spectator(App& source,bool testing):parent(source),app(source.display,source.window,true),art(source.art){
        app.page=Page::Match;app.testing=testing;app.game.reset();all.fill(2);
    }
    Game& g(){return film->game();}
    wstring combatant(int side){
        auto name=film->label(side);
        // MCP only stores the baseline name. The replay configuration
        // distinguishes a full-strength match from the exhibition variant.
        if(side==1&&g().noExhibition&&name==L"不可能")return L"不可能·全力";
        if(name==L"Challenger")return L"挑战者";
        return shortName(name);
    }
    float w()const{return art.width;}
    float h()const{return art.height;}
    Rect track()const{return {18,h()-foot+1,w()-36,24};}
    int trackTick(float x)const{
        Rect t=track();
        return int(std::lround(double(bound((x-t.x)/t.w,0.f,1.f))*film->duration()));
    }
    void layout(){
        app.view.area={0,head,w()-rail,h()-head-foot};
        app.setView(app.view.center,app.view.zoom);
    }
    void notice(wstring t){toast=std::move(t);toastUntil=wall+3;}
    void open(const fs::path& file){
        auto next=std::make_unique<Playback>(file);
        next->enableSeeking();current=file;film=std::move(next);
        app.spectator=&g();app.view={};app.view.elevation=.963f;
        app.largeMap=g().arena.large;app.wall=app.timeOfDay=0;
        observed={};feedTargets.clear();
        feed.clear();paused=invalid=dragging=radar=scrubbing=false;
        app.particles={};
        elapsed=0;retry=0;seek=-1;lastFocus=-100;automatic=true;follow=-1;
        for(int side=0;side<2;++side){
            observed[side]=g().protocols[side];
            lastTech[side]=g().technology(side);
        }
        latestLoss[0]=latestLoss[1]=lastLaunch[0]=lastLaunch[1]=0;
        layout();focusBase(0);automatic=true;follow=-1;
        aim=app.view.center;zoomGoal=app.view.zoom;caption=L"开局部署";
        toast.clear();hit.clear();
        feed.push_front({0,-1,g().blitz?L"双方三军已就位":L"双方基地车就位",g().arena.bases[0]});
        history={feed.front()};newsThrough=0;
    }
    struct Selection {const wchar_t* file;const wchar_t* title;};
    static constexpr Selection featured[]={
        {L"showmatch",L"收车反击 · 失去指挥仍能防守"},
        {L"铁辙反冲",L"铁辙反冲 · 岚翼对海堤"},
        {L"双基地接力",L"第二座基地 · 海岛转场"},
        {L"无指挥部坚守",L"无指挥部坚守 · 破阵早期策略对照"},
        {L"不可能挑战",L"海堤内战 · 不可能全力"},
        {L"强攻换家",L"两线交战 · 不可能强攻"},
        {L"外海追捕",L"沿岸搜捕 · 游弋对破阵"},
        {L"岚翼反攻",L"岚翼反攻 · 首攻失败后的空档"},
        {L"收车对照",L"收车对照 · 双岬海峡的反冲锋"},
        {L"巅峰突袭",L"七十秒突袭 · 破阵对不可能"},
        {L"巅峰对拆",L"海空对拆 · 破阵对远港"},
        {L"巅峰逆转",L"落后三座 · 破阵对疾潮"},
        {L"巅峰反推",L"超武反推 · 不可能对破阵"}
    };
    static constexpr int blitzFirst=int(std::size(featured))-4;
    int selection()const{
        const auto name=current.stem().wstring();
        for(int i=0;i<int(std::size(featured));++i)if(name==featured[i].file)return i;
        return -1;
    }
    void playSelection(int i){
        const auto& item=featured[i];
        open(arenaFolder()/L"replays"/(wstring(item.file)+L".tfr"));
        if(lobby.blitz&&i>=blitzFirst)notice(std::format(L"巅峰 {}/4   {}   ·   N 下一场",i-blitzFirst+1,item.title));
        else notice(std::format(L"精选 {}/{}   {}   ·   N 下一场",i+1,std::size(featured),item.title));
    }
    void focusBase(int side){
        auto* e=g().homeSite(side);
        auto p=e?e->p:g().arena.bases[side];
        app.setView(p+P{3,-2}*(side?-1.f:1.f),bound(app.view.area.w/59.f,13.f,24.f));
        automatic=false;follow=side;
        caption=side?L"红方基地":L"蓝方基地";
    }
    void manual(){automatic=false;follow=-1;caption=L"自由视角";}
    void resetSeek(int frame){
        int goal=bound(frame,0,film->duration());
        bool wasPaused=paused;
        if(invalid)open(current);
        else if(film->prepareSeek(goal)){
            app.spectator=&g();app.particles={};app.timeOfDay=g().clock;
            feed.clear();feedTargets.clear();retry=0;
            for(int s=0;s<2;++s){
                observed[s]=g().protocols[s];lastTech[s]=g().technology(s);
                latestLoss[s]=g().sides[s].losses;lastLaunch[s]=g().launches[s];
            }
            auto end=std::upper_bound(history.begin(),history.end(),g().frame,
                [](int t,const Highlight& h){return t<h.frame;});
            while(end!=history.begin()&&feed.size()<7)feed.push_back(*--end);
            goal=bound(goal,0,film->duration());
        }
        if(film->finished()){seek=-1;return;}
        paused=wasPaused;
        seek=goal;elapsed=0;lastFocus=-100;
    }
    void news(int side,wstring text,P where){
        feed.push_front({g().frame,side,std::move(text),where});
        if(g().frame>newsThrough)history.push_back(feed.front());
        if(feed.size()>7)feed.pop_back();
    }
    void events(){
        auto& game=g();
        for(int s=0;s<2;++s){
            auto& tree=game.protocols[s];auto& known=observed[s];
            if(tree.learned!=known.learned||tree.casts!=known.casts){
                for(int i=0;i<protocolsPerSide;++i){
                    auto id=protocolAt(game.factions[s],i);
                    const auto& d=protocolSpec(id);
                    if(tree.has(id)&&!known.has(id))news(s,L"学习 "+wstring(d.name),game.arena.bases[s]);
                    if(tree.readyAt[i]>known.readyAt[i]){
                        P target=game.arena.bases[s];
                        for(auto& a:game.protocolFields)if(a.id==id&&a.side==s)target=a.p;
                        if(id==ProtocolId::Frenzy)for(auto& fx:game.effects)
                            if(fx.side==s&&fx.kind==Fx::Overload&&fx.radius==d.radius)target=fx.a;
                        news(s,L"发动 "+wstring(d.name),target);
                    }
                }
                known=tree;
            }
            if(game.technology(s)>lastTech[s])news(s,L"科技升级至 T"+num(game.technology(s)),game.arena.bases[s]);
            lastTech[s]=game.technology(s);
            if(game.launches[s]>lastLaunch[s])news(s,L"发动战略打击",game.missions.empty()?game.arena.bases[1-s]:game.missions.back().p);
            lastLaunch[s]=game.launches[s];
            if(game.sides[s].losses>latestLoss[s]){
                auto e=std::find_if(game.entities.rbegin(),game.entities.rend(),[&](const Entity& v){
                    return v.side==s&&!v.alive&&!v.carrier&&std::abs(v.lastHit-game.clock)<.06f;
                });
                if(e!=game.entities.rend()){
                    if(building(e->kind)||e->kind==K::Hauler||e->kind==K::Hero||latestLoss[s]==0||
                       feed.empty()||game.frame-feed.front().frame>70)news(s,wstring(e->spec().shortName)+L" 被摧毁",e->p);
                }
                latestLoss[s]=game.sides[s].losses;
            }
        }
    }
    void chooseFocus(){
        auto& game=g();
        const Entity* subject=nullptr;
        float best=-1;
        for(auto& e:game.entities)if(e.alive&&(game.clock-e.lastHit<2.4f||game.clock-e.lastFire<1.3f)){
            float score=(command(e.kind)?220.f:e.kind==K::Hauler?53.f:building(e.kind)?50.f:10.f)
                +std::max(0.f,2-(game.clock-e.lastHit))*3;
            if(close(aim,e.p,14))score+=19;
            if(e.committing())score+=62;
            if(best<score){best=score;subject=&e;}
        }
        auto activeField=std::find_if(game.protocolFields.rbegin(),game.protocolFields.rend(),[](const auto& a){
            return a.id==ProtocolId::Run||a.id==ProtocolId::Drop||a.id==ProtocolId::EMP;
        });
        if(!game.missions.empty()){
            aim=game.missions.front().p;caption=L"战略打击";zoomGoal=std::min(18.f,app.view.area.w/57.f);
        }else if(activeField!=game.protocolFields.rend()){
            aim=activeField->p;caption=protocolSpec(activeField->id).name;
            zoomGoal=bound(app.view.area.w/41.f,14.f,28.f);
        }else if(subject){
            P center{};int n=0;
            for(auto& e:game.entities)if(e.alive&&close(e.p,subject->p,18.f)&&(game.clock-e.lastHit<2||game.clock-e.lastFire<2)){
                center+=e.p;++n;
            }
            aim=n?center/float(n):subject->p;
            caption=command(subject->kind)?L"基地告急":subject->kind==K::Hauler?L"矿线遇袭":L"交战前线";
            zoomGoal=bound(app.view.area.w/(n>17?56.f:45.f),14.f,25.f);
        }else{
            auto side=(game.frame/260)%2;
            P target=game.arena.bases[side];float lead=0;
            for(auto& e:game.entities)if(e.side==side&&e.ready()&&militaryUnit(e.kind)&&e.moving){
                float d=dist(game.arena.bases[side],e.p);
                if(d>lead){lead=d;target=e.p;}
            }
            aim=target;caption=lead>12?L"部队推进":side?L"红方部署":L"蓝方部署";
            zoomGoal=bound(app.view.area.w/57.f,13.f,24.f);
        }
        lastFocus=game.frame;
    }
    void update(float dt){
        wall+=dt;
        pollMatch();
        if(lobby.active){
            if(parent.audio)parent.audio->control(Mood::Build,parent.quiet?0:parent.masterMusic*.55f,0);
            return;
        }
        app.wall=wall;app.timeOfDay=g().clock;
        if(!scrubbing&&!invalid&&!film->finished()&&wall>=retry&&(!paused||seek>=0)){
            bool jumping=seek>=0;
            if(!jumping)elapsed+=dt*tempos[speed];
            int frames=jumping?std::min(240,seek-g().frame):std::min(44,int(elapsed/timeStep));
            try{
                const auto until=steady_clock::now()+std::chrono::milliseconds(16);
                for(int i=0;i<frames;++i){
                    if(jumping&&i&&!app.testing&&steady_clock::now()>=until)break;
                    if(!film->tick()){
                        if(film->waiting())retry=wall+.12f;
                        if(film->finished()){
                            paused=true;
                            if(automatic&&g().winner>=0&&!feed.empty()&&feed.front().point!=World::invalid)aim=feed.front().point;
                        }
                        elapsed=0;seek=-1;break;
                    }
                    events();newsThrough=std::max(newsThrough,g().frame);
                    if(!jumping)elapsed-=timeStep;
                    if(film->finished()){
                        paused=true;elapsed=0;seek=-1;
                        if(automatic&&g().winner>=0&&!feed.empty()&&feed.front().point!=World::invalid)aim=feed.front().point;
                    }
                    if(!jumping&&active&&!muted&&parent.audio&&tempos[speed]<=4){
                        for(auto& s:g().sounds){
                            if(s.id==Cue::Order||s.id==Cue::Select||s.id==Cue::Reject||s.id==Cue::Credit)continue;
                            float dx=(s.p.x-app.view.center.x)*app.view.zoom/app.view.area.w;
                            float volume=bound(1.2f-dist(s.p,app.view.center)*.026f,0.f,1.f);
                            if(volume>.08f)parent.audio->play(s.id,bound(dx*1.5f,-1.f,1.f),s.volume*volume/std::sqrt(std::max(1.f,tempos[speed])));
                        }
                    }
                }
            }catch(const std::exception&){
                invalid=paused=true;seek=-1;
                if(app.testing)throw;
            }
            if(seek>=0&&g().frame>=seek)seek=-1;
        }
        app.timeOfDay=g().clock;
        if(automatic){
            if(g().frame-lastFocus>=14||lastFocus<0)chooseFocus();
            float distCam=dist(aim,app.view.center);
            float k=distCam>61.f?1.f:bound(1-std::exp(-dt*4.5f),0.f,1.f);
            app.setView(app.view.center+(aim-app.view.center)*k,app.view.zoom+(zoomGoal-app.view.zoom)*k);
        }
        if(!app.testing&&active){
            auto* keys=SDL_GetKeyboardState(nullptr);
            P pan{float(keys[SDL_SCANCODE_L]-keys[SDL_SCANCODE_J]),float(keys[SDL_SCANCODE_K]-keys[SDL_SCANCODE_I])};
            if(norm2(pan)>0){manual();app.setView(app.view.center+unit(pan)*(dt*720/app.view.zoom),app.view.zoom);}
            else if(follow>=0)focusBase(follow);
        }
        if(parent.audio){
            float amplitude=active&&!muted?paused?.25f:1.f:0;
            auto mood=film->finished()?Mood::Build:g().tension.mood;
            parent.audio->control(mood,parent.quiet?0:parent.masterMusic*amplitude,parent.masterSfx*amplitude);
        }
    }
    void text(const wstring& value,Rect r,float size,RGB color=paper,bool bold=false,Align align=Align::Left){
        art.text(value,r,size,color,bold,align);
    }
    void button(Control id,float x,float y,float width,const wstring& label,bool accent=false,float height=36){
        Rect r{x,y,width,height};
        bool hover=r.contains(app.mouse);
        art.fill(r,accent?(hover?0x8be9ff:cyan):hover?0x284659:mutedInk,1,5);
        art.stroke(r,accent?cyan:hover?cyan:lineColor,1,1,5);
        text(label,r,14,accent?dark:paper,true,Align::Center);
        hit.push_back({r,id});
    }
    void header(){
        float width=w()-rail,center=width*.5f;
        art.fill({0,0,width,head},dark);
        for(int i=0;i<2;++i){
            RGB color=ownerColor(i);
            float x=i?center+108:24.f;
            float span=center-132;
            auto align=i?Align::Right:Align::Left;
            float hp=0,maxHp=0;
            for(auto& e:g().entities)if(e.alive&&e.side==i&&command(e.kind)){
                hp+=e.hp;maxHp+=e.maxHealth();
            }
            art.gradient({x-20,0,span+40,head},color,color,i?0:.12f,i?.12f:0,true);
            text(combatant(i),{x,7,span,34},23,color,true,align);
            auto label=wstring(factionName(g().factions[i]))+L"    /    T"+num(g().technology(i));
            text(label,{x,37,span,23},14,paper,false,align);
            float health=maxHp?hp/maxHp:0.f;
            art.fill({x,65,span,3},lineColor);
            if(health>0)art.fill({x+(i?span*(1-health):0),65,span*health,3},color);
            hit.push_back({{x,0,span,head},i?Control::Away:Control::Home});
        }
        text(clockText(g().frame),{center-91,3,182,43},29,paper,true,Align::Center);
        wstring sub=film->waiting()?L"等待下一回合":film->finished()?L"已结束":paused?L"暂停  ·  第 "+num(g().frame)+L" 帧":L"回放   "+tempoLabel();
        text(sub,{center-98,43,196,24},14,film->waiting()?gold:subtle,true,Align::Center);
        art.fill({0,head-1,width,1},lineColor);
    }
    void sidebar(){
        float x=w()-rail;
        art.fill({x,0,rail,h()-foot},0x091923);
        art.fill({x,0,1,h()-foot},lineColor);
        art.fill({x+20,25,4,25},gold);
        text(g().blitz?L"巅峰决战":L"AI 竞技场",{x+34,14,146,45},23,paper,true);
        text(L"E V E",{x+175,18,86,39},17,gold,true,Align::Right);
        art.fill({x,head-1,rail,1},lineColor);
        float y=94;
        text(protocolPanel?L"战地协议":L"战场对比",{x+20,y,122,24},16,paper,true);
        button(Control::Protocols,x+144,y-5,120,protocolPanel?L"战场对比   F9":L"战地协议   F9",false,31);
        y+=34;
        if(protocolPanel){app.drawProtocolComparison({x+20,y});y+=252;}
        else metrics(x,y);
        y+=6;
        art.fill({x+20,y,244,1},lineColor);y+=16;
        text(L"战况",{x+20,y,78,24},16,paper,true);
        text(g().difficulty>=0?L"内置陪练":L"双脚本",{x+130,y,134,24},14,gold,false,Align::Right);
        y+=38;
        float mapY=app.miniMap().y;
        feedTargets.clear();
        for(auto& item:feed){
            if(y+27>mapY-51)break;
            Rect cell{x+14,y-2,257,29};
            if(cell.contains(app.mouse))art.fill(cell,mutedInk,1,3);
            feedTargets.emplace_back(cell,item.point);
            text(clockText(item.frame),{x+20,y,58,25},13,subtle);
            auto color=ownerColor(item.side);
            art.circle({x+82,y+12.5f},3.4f,3.4f,color);
            text(item.text,{x+96,y,166,25},14,color,true);y+=31;
        }
        text(g().arena.large?L"双岬海峡":L"断潮湾",{x+20,mapY-42,136,25},16,paper,true);
        text(L"点击定位",{x+143,mapY-42,120,25},13,subtle,false,Align::Right);
        app.drawMini();
    }
    void metrics(float x,float& y){
        const auto& a=g().sides[0];const auto& b=g().sides[1];
        auto metric=[&](const wchar_t* title,int left,int right){
            text(num(left),{x+20,y,71,22},16,cyan,true);
            text(title,{x+86,y,112,22},14,subtle,false,Align::Center);
            text(num(right),{x+192,y,72,22},16,danger,true,Align::Right);
            float percent=float(std::max(0,left))/float(std::max(1,std::max(0,left)+std::max(0,right)));
            if(left<=0&&right<=0)percent=.5f;
            float gap=bound(percent,.01f,.99f)*244;
            art.fill({x+20,y+26,gap-1,2.6f},cyan,.82f);
            art.fill({x+20+gap+1,y+26,243-gap,2.6f},danger,.82f);y+=36;
        };
        if(g().blitz){
            metric(L"超武发射",g().launches[0],g().launches[1]);
            metric(L"协议施放",g().protocols[0].casts,g().protocols[1].casts);
        }else{
            metric(L"现有资金",a.cash,b.cash);
            metric(L"累计收入",a.earned,b.earned);
        }
        metric(L"部队人口",a.pop,b.pop);
        metric(L"有效据点",g().holdingCount(0),g().holdingCount(1));
        if(g().blitz)metric(L"训练中",a.reserved,b.reserved);
        else metric(L"电力余量",a.power-a.used,b.power-b.used);
        metric(L"击杀",a.kills,b.kills);
        metric(L"损失",a.losses,b.losses);
    }
    void controls(){
        float y=h()-foot;
        art.fill({0,y,w(),foot},dark);
        Rect time=track();
        float length=std::max(1.f,float(film->duration()));
        bool touching=scrubbing||time.contains(app.mouse);
        int cursor=scrubbing?preview:seek>=0?seek:g().frame;
        float slider=time.x+time.w*bound(cursor/length,0.f,1.f);
        float mid=time.y+time.h*.5f;
        art.fill({time.x,mid-2,time.w,4},lineColor);
        art.fill({time.x,mid-2,slider-time.x,4},scrubbing?gold:cyan);
        art.circle({slider,mid},touching?8.f:6.f,touching?8.f:6.f,paper);
        if(touching){
            float px=bound(app.mouse.x,99.f,w()-99);
            int goal=scrubbing?preview:trackTick(app.mouse.x);
            art.fill({px-91,y-50,182,46},dark,.97f,5);
            art.stroke({px-91,y-50,182,46},scrubbing?gold:lineColor,1,.93f,5);
            text(frameTime(goal)+L" / "+clockText(film->duration()),{px-89,y-48,178,22},15,scrubbing?gold:paper,true,Align::Center);
            text(L"第 "+num(goal)+L" 帧",{px-89,y-27,178,20},13,subtle,true,Align::Center);
        }
        y+=30;
        button(Control::Pause,18,y,88,film->finished()?L"重播":paused?L"继续播放":L"暂停",true);
        button(Control::Slower,114,y,34,L"−");
        text(tempoLabel(),{148,y,51,36},speed==0?14.f:16.f,paper,true,Align::Center);
        button(Control::Faster,199,y,34,L"+");
        button(Control::Auto,249,y,93,L"自动跟拍",automatic);
        button(Control::Overview,350,y,64,L"全图");
        button(Control::Home,422,y,66,L"蓝方",follow==0);
        button(Control::Away,496,y,66,L"红方",follow==1);
        button(Control::Audio,570,y,64,muted?L"静音":L"声音");
        button(Control::Arrange,w()-554,y,100,L"组局   F2",true);
        button(Control::Demo,w()-444,y,102,selection()<0?L"精选对局":L"下一场精选");
        button(Control::Latest,w()-334,y,106,L"最近录像");
        button(Control::Open,w()-220,y,108,L"打开回放");
        button(Control::Exit,w()-104,y,86,L"退出");
        if(w()>1340)text(clockText(g().frame)+L"  /  "+clockText(film->duration()),{640,y,w()-1200,36},14,subtle,true,Align::Center);
    }
    void banner(){
        auto area=app.view.area;
        auto x=area.center().x;
        if(!invalid){
            Rect tag{18,head+16,145,33};
            art.fill(tag,dark,.88f,5);
            art.circle({30,tag.center().y},3.4f,3.4f,automatic?good:gold);
            text(caption,{42,tag.y,112,tag.h},14,paper,true);
        }
        if(film->finished()||invalid){
            float by=area.center().y-46;
            Rect panelBox{x-211,by,422,103};
            art.fill(panelBox,dark,.94f,9);
            auto winner=g().winner;
            auto winnerText=invalid?L"录像校验失败":winner==Game::simultaneousDraw?L"同时失守   平局":winner>=0?combatant(winner)+L"   获胜":
                            film->interrupted()?wstring(L"中途结束"):wstring(L"超时平局");
            auto color=invalid?danger:winner==Game::simultaneousDraw?paper:ownerColor(winner);
            art.stroke(panelBox,color,1.45f,.92f,9);
            text(winnerText,{x-202,by+11,404,46},25,color,true,Align::Center);
            text(invalid?L"文件损坏或引擎版本不一致，请选择其他录像":L"复演校验一致    /    空格重播    ·    O 打开回放",
                 {x-204,by+58,408,27},14,paper,false,Align::Center);
        }
        if(scrubbing||track().contains(app.mouse))return;
        auto help=seek>=0?L"定位中    "+clockText(seek):toastUntil>wall&&!toast.empty()?toast:
                  L"空格 暂停    ·    拖动进度条    ·    − / + 变速    ·    ← → 跳转    ·    , / . 逐帧";
        float span=std::min(536.f,area.w-60);
        art.fill({x-span*.5f,area.bottom()-42,span,30},dark,.76f,5);
        text(help,{x-span*.5f,area.bottom()-42,span,30},13.5f,paper,false,Align::Center);
    }
    void render(){
        Omniscient viewOnly(g(),all);
        layout();hit.clear();app.hint.clear();app.buttons.clear();app.collect();
        app.display.scene(app.view,&g(),app.figures,app.timeOfDay,true,0,&app.particles);
        app.display.beginUI();
        app.drawMap();
        header();sidebar();controls();banner();
        if(lobby.active)lobby.draw(app);
        app.display.endUI();
    }
    void action(Control key){
        switch(key){
        case Control::Arrange:lobby.active=true;dragging=radar=false;lobby.error.clear();break;
        case Control::Pause:
            if(invalid||film->finished())open(current);
            else paused=!paused;
            break;
        case Control::Slower:speed=std::max(0,speed-1);break;
        case Control::Faster:speed=std::min(int(std::size(tempos))-1,speed+1);break;
        case Control::Auto:automatic=true;follow=-1;lastFocus=-100;break;
        case Control::Overview:manual();app.fit();caption=L"全图";break;
        case Control::Home:focusBase(0);break;
        case Control::Away:focusBase(1);break;
        case Control::Audio:muted=!muted;break;
        case Control::Exit:leaving=true;break;
        case Control::Restart:open(current);break;
        case Control::Demo:{
            int next=(selection()+1)%int(std::size(featured));
            if(lobby.blitz&&next<blitzFirst)next=blitzFirst;
            playSelection(next);break;
        }
        case Control::Latest:
            if(auto file=latestReplay();!file.empty())open(file);
            else notice(L"尚无本机录像，可用“打开回放”选择完整日志");
            break;
        case Control::Open:
            if(auto file=chooseFile(app.window,current.parent_path());!file.empty())open(file);
            break;
        case Control::Step:paused=true;if(!film->finished())resetSeek(g().frame+1);break;
        case Control::Protocols:protocolPanel=!protocolPanel;break;
        case Control::Seek:break;
        }
    }
    void shortcut(SDL_Keycode key){
        if(lobby.active){
            if(lobby.enterFunds(key))return;
            if(key==SDLK_ESCAPE||key==SDLK_F2)lobbyAction(Lobby::Back);
            if(key==SDLK_RETURN||key==SDLK_KP_ENTER)lobbyAction(Lobby::Begin);
            return;
        }
        switch(key){
        case SDLK_F2:action(Control::Arrange);break;
        case SDLK_ESCAPE:action(Control::Exit);break;
        case SDLK_SPACE:action(Control::Pause);break;
        case SDLK_PERIOD:action(Control::Step);break;
        case SDLK_COMMA:paused=true;resetSeek(g().frame-1);break;
        case SDLK_HOME:resetSeek(0);break;
        case SDLK_END:resetSeek(film->duration());break;
        case SDLK_1:action(Control::Home);break;
        case SDLK_2:action(Control::Away);break;
        case SDLK_A:action(Control::Auto);break;
        case SDLK_T:action(Control::Overview);break;
        case SDLK_O:action(Control::Open);break;
        case SDLK_N:action(Control::Demo);break;
        case SDLK_M:action(Control::Audio);break;
        case SDLK_R:action(Control::Restart);break;
        case SDLK_F5:action(Control::Latest);break;
        case SDLK_F9:action(Control::Protocols);break;
        case SDLK_LEFT:resetSeek(g().frame-300);break;
        case SDLK_RIGHT:resetSeek(g().frame+300);break;
        case SDLK_MINUS:case SDLK_KP_MINUS:action(Control::Slower);break;
        case SDLK_EQUALS:case SDLK_KP_PLUS:action(Control::Faster);break;
        case SDLK_F11:parent.apply({{},Op::Fullscreen},false);break;
        }
    }
    void move(XY p){
        app.mouse=p;
        if(scrubbing){preview=trackTick(p.x);return;}
        if(radar){
            manual();app.setView(g().arena.confine(app.miniWorld(p)),app.view.zoom);
        }else if(dragging){
            manual();app.setView(app.view.center+dragStart-app.view.world(p),app.view.zoom);
        }
    }
    void press(XY p){
        move(p);
        if(lobby.active){
            for(auto b:lobby.keys)if(b.box.contains(p)){lobbyAction(b.action);break;}
            return;
        }
        for(auto b:hit)if(b.box.contains(p)){action(b.id);return;}
        for(auto& [cell,where]:feedTargets)if(cell.contains(p)){
            manual();app.setView(where,std::max(19.f,app.view.zoom));caption=L"战况定位";return;
        }
        auto r=track();
        if(r.contains(p)){
            dragging=radar=false;scrubbing=true;preview=trackTick(p.x);return;
        }
        if(app.miniMap().contains(p)){radar=true;move(p);return;}
        if(app.view.area.contains(p)){dragging=true;dragStart=app.view.world(p);}
    }
    void release(XY p){
        dragging=radar=false;
        if(scrubbing){
            move(p);scrubbing=false;resetSeek(preview);
        }
    }
    void event(const SDL_Event& e){
        auto pos=[&](float x,float y){
            int mw=1,mh=1;SDL_GetWindowSize(app.window,&mw,&mh);
            return XY{x*w()/std::max(1,mw),y*h()/std::max(1,mh)};
        };
        switch(e.type){
        case SDL_EVENT_QUIT:case SDL_EVENT_WINDOW_CLOSE_REQUESTED:leaving=true;parent.quit=true;break;
        case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:app.display.resize(e.window.data1,e.window.data2);layout();break;
        case SDL_EVENT_WINDOW_FOCUS_LOST:scrubbing=dragging=radar=active=false;break;
        case SDL_EVENT_WINDOW_FOCUS_GAINED:active=true;break;
        case SDL_EVENT_KEY_DOWN:
            if(!e.key.repeat)shortcut(e.key.key);
            break;
        case SDL_EVENT_MOUSE_MOTION:move(pos(e.motion.x,e.motion.y));break;
        case SDL_EVENT_MOUSE_BUTTON_DOWN:press(pos(e.button.x,e.button.y));break;
        case SDL_EVENT_MOUSE_BUTTON_UP:release(pos(e.button.x,e.button.y));break;
        case SDL_EVENT_MOUSE_WHEEL:
            if(!lobby.active&&app.view.area.contains(app.mouse)){
                manual();
                auto before=app.view.world(app.mouse);
                auto delta=e.wheel.direction==SDL_MOUSEWHEEL_FLIPPED?-e.wheel.y:e.wheel.y;
                app.setView(app.view.center,app.view.zoom*std::pow(1.14f,delta));
                app.setView(app.view.center+(before-app.view.world(app.mouse)),app.view.zoom);
            }
            break;
        case SDL_EVENT_DROP_FILE:
            if(e.drop.data&&!lobby.runner.waiting){
                auto path=fs::path(reinterpret_cast<const char8_t*>(e.drop.data));
                auto ext=path.extension().wstring();
                if(!_wcsicmp(ext.c_str(),L".tfr")||!_wcsicmp(ext.c_str(),L".jsonl")){open(path);lobby.active=false;}
            }
            break;
        }
    }
    void lobbyAction(Lobby::Key id){
        if(lobby.runner.waiting&&id!=Lobby::Exit)return;
        lobby.error.clear();
        if(lobby.editing&&id!=Lobby::EditCash)lobby.finishFunds(id!=Lobby::Back);
        switch(id){
        case Lobby::LeftBot:lobby.rotate(0);break;
        case Lobby::RightBot:lobby.rotate(1);break;
        case Lobby::LeftForce:lobby.gale[0]=!lobby.gale[0];break;
        case Lobby::RightForce:lobby.gale[1]=!lobby.gale[1];break;
        case Lobby::Native:lobby.external=false;break;
        case Lobby::External:lobby.external=true;break;
        case Lobby::MapSmall:lobby.large=false;break;
        case Lobby::MapLarge:lobby.large=true;break;
        case Lobby::Funds:{
            auto it=std::upper_bound(std::begin(Lobby::funds),std::end(Lobby::funds),lobby.opening);
            lobby.opening=it==std::end(Lobby::funds)?minOpeningCash:*it;
            break;
        }
        case Lobby::EditCash:
            if(lobby.editing)lobby.finishFunds();else if(!lobby.blitz)lobby.editing=true;
            break;
        case Lobby::Time:lobby.limit=(lobby.limit+1)%int(std::size(Lobby::seconds));break;
        case Lobby::Blitz:
            lobby.blitz=!lobby.blitz;
            if(lobby.blitz){
                if(lobby.left>=3&&lobby.left<Lobby::blitzFirstScript)lobby.left=0;
                if(lobby.right>=3&&lobby.right<Lobby::blitzFirstScript)lobby.right=2;
            }
            break;
        case Lobby::Dataset:lobby.dataset=!lobby.dataset;break;
        case Lobby::LeftFile:lobby.file(app.window,0);break;
        case Lobby::RightFile:lobby.file(app.window,1);break;
        case Lobby::Begin:lobby.submit(app.testing);break;
        case Lobby::Exit:leaving=true;break;
        case Lobby::Back:lobby.active=false;break;
        case Lobby::Demo:playSelection(lobby.blitz?blitzFirst:0);lobby.active=false;break;
        case Lobby::Guide:case Lobby::Report:case Lobby::HelmReview:case Lobby::Recordings:{
            if(app.testing)break;
            auto item=id==Lobby::HelmReview?arenaFolder()/L"helm/index.html":id==Lobby::Guide?arenaFolder()/L"start.html":id==Lobby::Report?arenaFolder()/(lobby.blitz?L"blitz/index.html":L"challenge.html"):arena::replayRoot();
            std::error_code ec;
            if(id==Lobby::Recordings&&!item.empty())fs::create_directories(item,ec);
            if(ec||!fs::exists(item,ec)||reinterpret_cast<INT_PTR>(ShellExecuteW(nullptr,L"open",item.c_str(),nullptr,nullptr,SW_SHOWNORMAL))<=32)
                lobby.error=L"无法打开所选文件或目录，请检查游戏包是否完整。";
            break;
        }
        case Lobby::Latest:
            if(auto latest=latestReplay();!latest.empty()){open(latest);lobby.active=false;}
            else lobby.error=L"没有找到本机录像，可先看精选对局。";
            break;
        case Lobby::Open:
            if(auto file=chooseFile(app.window,current.parent_path());!file.empty()){
                try{open(file);lobby.active=false;}
                catch(const std::exception&){lobby.error=L"无法读取该录像，请检查文件及版本。";}
            }
            break;
        }
    }
    void pollMatch(){
        auto& runner=lobby.runner;
        if(!runner.waiting&&!runner.process)return;
        bool running=runner.running();
        if(!running&&runner.result){
            runner.waiting=false;
            lobby.error=L"联赛程序退出。请检查脚本、Python 3.10+ 和本局 league.log。";
            lobby.active=true;
            return;
        }
        if(runner.waiting){
            auto path=runner.recording();
            if(!path.empty()){
                try{
                    open(path);lobby.active=false;runner.waiting=false;
                    notice(L"比赛已启动     /     自动录制");
                    return;
                }catch(const std::exception&){if(running)return;}
            }
            if(!running){
                runner.waiting=false;
                lobby.error=L"未找到本局录像，请检查联赛日志。";
            }
        }
    }
    void probe(){
        fs::create_directories("captures");
        auto capture=[&](const char* label){
            render();
            app.display.capture(fs::path("captures")/(std::string(label)+".png"));
            app.display.present(false);
            if(!g().mist||g().observerDraw)throw std::runtime_error("fog guard");
        };
        if(g().blitz&&(lastTech[0]!=3||lastTech[1]!=3))throw std::runtime_error("blitz initial technology");
        if(g().noExhibition&&combatant(1)==L"不可能")throw std::runtime_error("missing full-strength badge");
        capture("arena-open");
        if(!lobby.active)shortcut(SDLK_F2);
        capture("arena-lobby");
        if(!lobby.blitz){
            lobbyAction(Lobby::EditCash);
            for(auto k:{SDLK_1,SDLK_2,SDLK_8,SDLK_3,SDLK_KP_7,SDLK_RETURN})shortcut(k);
            if(lobby.opening!=12837||lobby.editing||lobby.busy())throw std::runtime_error("cash input");
            shortcut(SDLK_9);shortcut(SDLK_ESCAPE);
            if(lobby.opening!=12837||!lobby.active||lobby.editing)throw std::runtime_error("cash revert");
            lobbyAction(Lobby::Funds);
            if(lobby.opening!=15000)throw std::runtime_error("cash preset");
            for(int i=0;i<5;++i)shortcut(SDLK_KP_9);
            shortcut(SDLK_KP_ENTER);
            if(lobby.opening!=maxOpeningCash)throw std::runtime_error("cash ceiling");
            shortcut(SDLK_2);shortcut(SDLK_RETURN);
            if(lobby.opening!=minOpeningCash)throw std::runtime_error("cash floor");
        }
        lobbyAction(Lobby::External);lobbyAction(Lobby::MapLarge);lobbyAction(Lobby::Dataset);
        if(!lobby.active||!lobby.external||!lobby.large||!lobby.dataset)throw std::runtime_error("lobby");
        shortcut(SDLK_ESCAPE);
        action(Control::Pause);
        update(.1f);
        if(g().frame!=0)throw std::runtime_error("pause");
        shortcut(SDLK_PERIOD);update(.01f);
        if(g().frame!=1)throw std::runtime_error("frame step");
        if(tempos[speed]!=1.f)throw std::runtime_error("default speed");
        shortcut(SDLK_MINUS);shortcut(SDLK_MINUS);paused=false;update(.1f);update(.1f);
        if(tempos[speed]!=.25f||g().frame!=2)throw std::runtime_error("quarter speed");
        shortcut(SDLK_EQUALS);update(.1f);
        if(tempos[speed]!=.5f||g().frame!=3)throw std::runtime_error("half speed");
        shortcut(SDLK_EQUALS);shortcut(SDLK_EQUALS);update(.1f);
        if(g().frame!=7)throw std::runtime_error("double speed");
        shortcut(SDLK_MINUS);paused=true;
        int dest=std::min(780,film->duration()/2);
        auto jump=[&](int target){
            resetSeek(target);
            for(int i=0;i<400&&seek>=0;++i)update(.1f);
            if(g().frame!=target)throw std::runtime_error("seek");
        };
        jump(dest);action(Control::Auto);
        for(int i=0;i<15;i++)update(.1f);
        capture("arena-fight");
        shortcut(SDLK_MINUS);shortcut(SDLK_MINUS);
        XY dragPoint=track().center();
        press(dragPoint);dragPoint.x=track().x+.633f*track().w;move(dragPoint);
        capture("arena-scrub");
        if(!scrubbing||g().frame!=dest)throw std::runtime_error("scrub must hold timeline");
        release(dragPoint);jump(dest);
        move({-1,-1});shortcut(SDLK_EQUALS);shortcut(SDLK_EQUALS);
        shortcut(SDLK_F9);
        if(!protocolPanel||!paused||g().frame!=dest)throw std::runtime_error("read-only protocols panel");
        capture("arena-protocols");
        const ProtocolState saved[]={g().protocols[0],g().protocols[1]};
        auto originalFeed=feed;
        jump(dest/2);jump(dest);
        if(feed.size()!=originalFeed.size())throw std::runtime_error("missing news after rewind");
        for(size_t i=0;i<feed.size();++i)if(feed[i].frame!=originalFeed[i].frame||feed[i].point!=originalFeed[i].point)
            throw std::runtime_error("news timeline drift");
        for(int s:{0,1}){
            auto& t=g().protocols[s];
            if(t.merit!=saved[s].merit||t.learned!=saved[s].learned||t.casts!=saved[s].casts||
               t.readyAt!=saved[s].readyAt||observed[s].learned!=t.learned||observed[s].casts!=t.casts)
                throw std::runtime_error("protocol rewind drift");
        }
        render();
        press({w()-rail+210,104});
        if(protocolPanel)throw std::runtime_error("protocol panel mouse toggle");
        if(feedTargets.empty())throw std::runtime_error("missing clickable event");
        press(feedTargets.front().first.center());
        if(automatic||caption!=L"战况定位")throw std::runtime_error("news click");
        jump(dest/2);action(Control::Overview);
        capture("arena-map");
        action(Control::Home);action(Control::Away);
        press(app.miniMap().center());radar=false;
        if(dist(app.view.center,{})>.1f)throw std::runtime_error("minimap");
        action(Control::Auto);action(Control::Faster);
        paused=true;
        auto scrub=[&](float fraction,int target){
            auto bar=track();auto p=bar.center();
            press(p);p.x=bar.x+bar.w*fraction;p.y-=55;move(p);update(.05f);
            if(!scrubbing||preview!=target)throw std::runtime_error("drag preview");
            release(p);
            for(int i=0;i<1000&&seek>=0;++i)update(.1f);
            if(g().frame!=target||!paused||scrubbing||invalid)throw std::runtime_error("drag to tick");
        };
        scrub(1.1f,film->duration());
        if(!film->finished())throw std::runtime_error("drag to sealed EOF");
        auto result=film->report();
        scrub(.5f,(film->duration()+1)/2);
        shortcut(SDLK_COMMA);for(int i=0;i<1000&&seek>=0;++i)update(.1f);
        if(g().frame!=(film->duration()+1)/2-1)throw std::runtime_error("step back");
        scrub(-.1f,0);scrub(1.f,film->duration());
        if(result!=film->report())throw std::runtime_error("seek result changed");
        if(!film->finished()||film->waiting()||invalid)throw std::runtime_error("incomplete replay");
        capture("arena-result");
        std::ofstream("watch-result.json")<<film->report();
        shortcut(SDLK_SPACE);
        if(g().frame||paused)throw std::runtime_error("restart");
        playSelection(0);
        for(int i=1;i<=int(std::size(featured));++i){
            shortcut(SDLK_N);
            if(selection()!=i%int(std::size(featured))||g().frame||invalid||film->duration()<=0)
                throw std::runtime_error("featured replay navigation");
        }
        shortcut(SDLK_F2);
        lobbyAction(Lobby::Blitz);
        capture("arena-blitz");
        lobbyAction(Lobby::Demo);
        if(!g().blitz||selection()!=blitzFirst||lobby.active)throw std::runtime_error("blitz showcase");
        for(int i=0;i<4;++i)shortcut(SDLK_N);
        if(!g().blitz||selection()!=blitzFirst)throw std::runtime_error("blitz loop");
        if(!LocalMatch::python(true).empty()){
            shortcut(SDLK_F2);shortcut(SDLK_RETURN);
            auto until=steady_clock::now()+std::chrono::seconds(35);
            while(lobby.busy()&&steady_clock::now()<until){pollMatch();SDL_Delay(10);}
            if(lobby.active||lobby.busy()||!g().blitz||!g().arena.large||g().difficulty!=-1){
                std::ofstream("lobby-diagnostic.txt")<<"arena="<<arenaFolder()<<" python="<<LocalMatch::python(true)<<" directory="<<lobby.runner.folder<<" exit="<<lobby.runner.result;
                throw std::runtime_error("league launch");
            }
            jump(400);paused=false;update(.1f);
            if(!film->finished()||!fs::is_regular_file(lobby.runner.folder/L"scores.csv"))throw std::runtime_error("league finish");
        }
    }
    void run(){
        auto last=steady_clock::now();
        while(!leaving){
            SDL_Event e{};
            while(SDL_PollEvent(&e)){
                try{event(e);}
                catch(const std::exception&){notice(L"无法读取录像，请检查文件和版本");}
            }
            if(leaving)break;
            auto now=steady_clock::now();float dt=duration<float>(now-last).count();last=now;
            if(SDL_GetWindowFlags(app.window)&SDL_WINDOW_MINIMIZED){
                if(parent.audio)parent.audio->control(Mood::Build,0,0);
                SDL_Delay(75);continue;
            }
            update(bound(dt,0.f,.16f));render();app.display.present(true);
            if(!active)SDL_Delay(30);
        }
    }
};
}
void spectate(App& app,const std::filesystem::path& path,bool check,bool blitz){
    Spectator watch(app,check);
    auto file=path.empty()||path==L":demo"?arenaFolder()/(blitz?L"replays/巅峰突袭.tfr":L"replays/showmatch.tfr"):path;
    if(path==L":open"){
        file=chooseFile(app.window,arenaFolder()/L"replays");
        if(file.empty())return;
    }
    try{watch.open(file);}
    catch(const std::exception&){
        if(check)throw;
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR,"铸潮 · 观战","请打开同版本的完整 .tfr 或全局 .jsonl 日志。单方训练样本缺少对手操作，无法播放。",app.window);
        return;
    }
    if(path.empty())watch.lobby.active=true;
    if(!check&&(blitz||watch.g().blitz))watch.lobbyAction(Lobby::Blitz);
    if(check)watch.probe();
    else watch.run();
    app.mouse={-30,-30};app.focused=SDL_GetKeyboardFocus()==app.window;
    app.buttons.clear();app.layout();
}
}
