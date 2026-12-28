#pragma once
#include "audio.hpp"
#include "render.hpp"
#include "save.hpp"
#include "arena/live.hpp"
#include "tutorial.hpp"
#include "campaign.hpp"
#include "pvp/client.hpp"
#include <SDL3/SDL.h>
#include <array>
#include <vector>
namespace forge {
enum class Page { Menu,Match,Models };
enum class FrontPanel { Root,Difficulty,Setup,Load,Online,Campaign };
// The player's five menu slots and the persistent replay / CLI policy IDs
// are separate. In particular, Helm keeps its original command ID of 9.
struct DuelChoice { int id; const wchar_t* name; const wchar_t* style; };
inline constexpr std::array<DuelChoice,5> duelChoices{{
    {0,L"简单",L"出兵较慢，留出时间练习建造和调兵。"},
    {1,L"中等",L"边扩张边进攻，逐步争夺外围矿区。"},
    {2,L"困难",L"抢占资源，提前施压，持续补兵。"},
    {3,L"不可能",L"快速反击，针对兵种布阵。大幅领先后会放缓攻势。"},
    {3+int(arena::Rival::Helm),L"终极 Bot · 领航",L"侦察后调整打法，争夺视野和矿区，全程争胜。"}
}};
inline const wchar_t* duelTitle(arena::Rival mode,int level){
    if(mode==arena::Rival::Helm)return duelChoices.back().name;
    if(mode==arena::Rival::Native&&level>=0&&level<4)return duelChoices[level].name;
    return arena::rivalTitle(mode,level);
}
// Only a local launch option may select one of these installed test profiles.
// Save data, multiplayer messages and replay headers cannot supply a path.
struct HelmStudy { const wchar_t* key; const wchar_t* title; const wchar_t* description; };
inline constexpr std::array<HelmStudy,6> helmStudies{{
    {L"full",L"领航 · 原版",L"续训前的完整策略，开启主策略与全部辅助模型。"},
    {L"off",L"领航 · 全关",L"关闭所有模型，同时停用依赖模型的路线复核。"},
    {L"ppo",L"领航 · 仅主策略",L"只开 PPO，作战、侦察和海运意向由主策略选取。"},
    {L"aux",L"领航 · 仅辅助",L"保留辅助模型与路线复核，主策略使用规则。"},
    {L"linear",L"领航 · 线性",L"保留基地车路线复核和海运线性评分，关闭神经网络。"},
    {L"trial",L"领航 · 入选版",L"本轮复赛选出的唯一候选，可与续训前的完整策略比较。"}
}};
enum class Overlay { None,Pause,Help,Settings,End,Restart,Return,Tech,Save,ReplaceSave,Protocols };
enum class Mode { Normal,Ground,Advance,Patrol,Crush,Salvo,Landing,Engineering,Site,Protocol,Repair,Sell,Airdrop };
enum class Drag { None,Wall,Select,Pan,Mini,Spin };
enum class Op {
    Null,Begin,Coast,Drill,Front,Arsenal,Infantry,Heroes,SetFaction,SetFunds,ViewFaction,FindHero,SwitchMap,Tech,Inspect,Research,Aim,ShowStrike,ChooseArm,SelectLanding,ShowArm,ShowMine,ShowRelay,Port,Level,Fog,Archive,Guide,HelpTab,Back,Sound,Settings,Restart,Exit,Menu,Resume,Confirm,Pause,
    Speed,Home,All,Fit,Angle,MapSize,ShowContact,Radio,RadioLook,BuildTab,DefenseTab,TrainTab,Ground,Buy,PlaceNext,UndoBuy,QueuePage,Cancel,Activate,Repair,Sell,Advance,Patrol,Crush,Hold,Stop,
    Narrow,Recall,ShowModel,Paint,Pose,Music,Fx,Fullscreen,Edges,ShowHelp,MusicToggle,EffectsToggle,
    ChooseDifficulty,Setup,LoadList,SaveList,ChooseSlot,ConfirmWrite,Manual,Spectate,OpenReplay,Blitz,ToggleSupply,ToggleRecord,WatchPlayer,PlayerReview,PlayerFolder,ProtocolSkirmish,Protocols,ProtocolPick,ProtocolLearn,ProtocolAim,
    Tutorial,LessonFocus,LessonUndo,LessonFold,LessonTips,PracticeBattle,DirectBuild,ShowKeys,
    MissionHub,ChapterPick,LaunchMission,FocusMission,MissionFold,CallFlight,RetryMission,NextMission,MissionModel,NorthLevel,SkipIntro,NorthPoint,NorthOrder,
    Online,NetField,NetFaction,NetMap,NetCash,NetHost,NetCreate,NetJoin,NetCopy,NetNextIP,
    NetReady,NetLeave,NetSend,NetChat,NetMute,NetYield,NetConfirm,NetLobby,NetPaste,NetQuick
};
inline constexpr Op mainActions[]={Op::ChooseDifficulty,Op::Setup,Op::LoadList,Op::OpenReplay,Op::Exit,Op::Tutorial,Op::Online,Op::MissionHub};
struct Button {
    Rect rect;Op op;int a=0,b=0;
};
struct Marker {
    P pos;RGB color;float when;
};
// Coordinates and edges share a space: either the scaled SDL client
// rectangle or the desktop rectangle of the window's monitor.
P edgeDirection(XY cursor,Rect rect,float margin);
inline constexpr SDL_Keycode productionKeys[]={SDLK_Q,SDLK_W,SDLK_E,SDLK_A,SDLK_S,SDLK_D,SDLK_Z,SDLK_X,SDLK_C,SDLK_T};
inline constexpr SDL_Keycode supportKeys[]={SDLK_Q,SDLK_W,SDLK_E,SDLK_R,SDLK_T};
inline ProtocolId supportKey(Faction f,int index){
    for(int n=0;n<protocolsPerSide;++n){
        auto id=protocolAt(f,n);
        if(protocolSpec(id).active()&&index--==0)return id;
    }
    return ProtocolId::Count;
}
static_assert(std::size(productionKeys)>=std::size(projects)&&std::size(productionKeys)>=std::size(defenses));
inline std::wstring productionKey(int slot){
    return (slot<3?L"":std::wstring(L"Ctrl "))+wchar_t(L'A'+productionKeys[slot]-SDLK_A);
}
struct RadarAlert {
    P point;
    K victim;
    float elapsed;
    float progress=-1; // Only active takeover attempts against a player's own sites.
    bool takeover()const{return progress>=0;}
};
struct MapPick {P point;Id unit=0;int ore=-1;};
struct SquadInfo {
    Group members,carriers;
    int passengers=0,hp=0,maximum=0,sources=0;
    bool underFire=false;
    K icon=K::None;
    int size()const{return int(members.size())+passengers;}
};
struct App {
    Renderer& display;
    Canvas& art;
    SDL_Window* window;
    std::unique_ptr<Audio> audio;
    Music* recording=nullptr; // Offline capture uses the same cues and battle state.
    std::unique_ptr<Game> game;
    std::unique_ptr<Tutorial> lesson;
    int chapterIndex=0,northLevel=-1;
    bool northTrack=false;
    std::unique_ptr<Campaign> campaign;
    void campaignHub();
    void startCampaign(Chapter);
    void resetCampaign();
    void saveCampaign();
    void retryCampaign();
    void focusMission();
    void callFlight();
    Rect missionPanel()const;
    void drawBriefing();
    bool cinematic()const{return page==Page::Match&&campaign&&campaign->cinematic();}
    void northCamera();
    void assumeCommand();
    void drawNorthIntro();
    void drawNorthChart(Rect r);
    void drawNorthMission();
    void drawNorthMap(bool radar);
    void drawNorthRadio();
    void northPoint(int index);
    void northOrder();
    void drawMission();
    void drawMissionEnd();
    void drawFlightZones(bool radar);
    void collectCampaign();
    int missionModel=-1;
    void previewMission(int index);
    void drawMissionModels();
    float missionModelFocus()const;
    void resetMatchScreen();
    void startTutorial();
    void updateTutorial();
    void focusLesson();
    void retryLesson();
    Rect tutorialPanel()const;
    void drawTutorial();
    void drawTutorialEnd();
    std::unique_ptr<pvp::Online> online;
    std::wstring playerName=L"指挥官",lastAddress;
    void enterOnline();
    void leaveOnline(bool toRoot);
    void updateOnline(float dt);
    void onlinePacket(const pvp::Bytes&);
    void onlineAction(Op op,int index=0);
    bool onlineKey(SDL_Keycode k,bool down,bool repeat);
    void editOnline(pvp::Field);
    void onlineText(std::string_view,bool paste=false);
    void drawOnline();
    void drawOnlineOverlay();
    void drawChat();
    void drawConversation(Rect rect);
    bool chatting()const{return online&&online->chatOpen;}
    bool east()const{return online&&online->room.seat==1;}
    P enemyStart()const{return sim().arena.bases[east()?0:1];}
    void battleSounds();
    std::unique_ptr<arena::LiveMatch> duel;
    arena::Rival rivalMode=arena::Rival::Native;
    const HelmStudy* study=nullptr;
    const wchar_t* rivalName(arena::Rival opponent,int level)const{
        return study&&opponent==arena::Rival::Helm?study->title:duelTitle(opponent,level);
    }
    bool autoRecord=true,liveTesting=false;
    std::wstring matchError;
    pvp::PlayerOrders inputs(){return pvp::PlayerOrders(*this);}
    int rivalIndex()const{return rivalMode==arena::Rival::Native?difficulty:3+int(rivalMode);}
    int rivalCursor()const{
        for(int i=0;i<int(duelChoices.size());++i)if(duelChoices[i].id==rivalIndex())return i;
        return 3; // Switching from a legacy save or command-line opponent.
    }
    std::filesystem::path playerFolder()const;
    bool launchDuel(const std::filesystem::path& fromSave={},std::string_view botState={});
    void closeDuel();
    void openPlayerFolder();
    void openReview(bool current);
    void watchPlayer(bool current);
    Page page=Page::Menu,priorPage=Page::Menu;
    FrontPanel front=FrontPanel::Root,backPanel=FrontPanel::Root;
    int menuCursor=1,saveIndex=0;
    int startFunds=minOpeningCash;
    std::wstring fundDigits;
    bool editingFunds=false;
    void editFunds(bool accept=true);
    std::filesystem::path saveRoot;
    std::array<SaveSummary,3> slots{};
    std::wstring saveNotice;
    bool slotProblem=false;
    void refreshSlots();
    void showSlot(int slot);
    void storeMatch(bool replace);
    void drawSaveList(float x,float y,float span,bool writing);
    void drawSaveDialog();
    void openManual();
    std::filesystem::path slotPath(int index)const;
    Overlay overlay=Overlay::None,priorOverlay=Overlay::None;
    Mode mode=Mode::Normal;
    Drag drag=Drag::None;
    Game* spectator=nullptr; // Read-only for rendering. Playback owns the simulation.
    bool watchRequested=false;
    std::filesystem::path watchLog;
    Game& sim(){return spectator?*spectator:*game;}
    const Game& sim()const{return spectator?*spectator:*game;}
    bool quit=false,focused=true,full=false,edges=true,mist=true;
    bool largeMap=true,mouseOutside=false,largeRadar=false;
    P panIntent{};
    bool infantryTab=false,fullProtocols=false;
    Faction player=Faction::Seawall,enemy=Faction::Gale,archiveFaction=Faction::Seawall;
    Faction force(int side)const{
        if(page==Page::Models)return archiveFaction;
        if(page==Page::Match)return sim().factions[side];
        return side?enemy:player;
    }
    int livery(int side)const{return side+2*int(force(side));}
    const Rule& profile(K k,int side=0)const{return rule(k,force(side));}
    static constexpr int pageOrders=8;
    int queuePage=0;
    int production=0; // 0 infrastructure, 1 army, 2 navy, 3 air, 4 defenses
    K lastTrained=K::None;
    bool directBuild=false,showKeys=false;
    void readControls();
    void saveControls()const;
    void cycleFactory(K kind);
    P wallOrigin=World::invalid;
    P suggestedDock=World::invalid;
    bool commandHelp=false,chaining=false,shift=false,alt=false,ctrl=false,testing=false,quiet=false;
    unsigned heldModifiers=0;
    void resetInput();
    bool arrows[4]{};
    int difficulty=1,speed=1;
    float masterMusic=.38f,masterSfx=.52f,lastMusic=.38f,lastSfx=.52f;
    float wall=0,accum=0,timeOfDay=0,rate=0;
    float fps=0;
    View view{};
    std::optional<View> siteReturn;
    XY mouse{-20,-20},anchor{};
    P panAt{};
    bool adding=false,dragMoved=false,doubleClick=false;
    Id under=0,constructor=0;
    bool siteTool()const{return mode==Mode::Sell||mode==Mode::Repair;}
    std::wstring siteIssue(const Entity* site)const;
    void workOnSite(Id site);
    void drawSiteCursor();
    std::vector<RadarAlert> radarAlerts()const;
    void drawQueue();
    void drawEconomy(float top);
    void drawSelection(float x,float top);
    Rect commandStrip()const{return {protocolDock().right()+13,h()-110,view.area.right()-protocolDock().right()-25,46};}
    int lastTeam=0;float lastRecall=-1;
    int contactIndex=0;float lastContact=-10;
    void showContact();
    bool radioVisible=true;
    void drawRadio(float y);
    void seeRadio(int index);
    K placement=K::None,focusKind=K::None,model=K::Tank;
    int paint=0;
    bool pose=false;
    float spin=-.68f,pitch=.48f,modelZoom=1,modelTurn=0;
    std::vector<Button> buttons;
    std::vector<Marker> markers;
    std::vector<Instance> figures;
    Particles particles;
    bool crowdedBattle=false;
    struct BattleCaption {Rect box;std::wstring text;RGB tint;float progress=-1;};
    std::vector<BattleCaption> battleCaptions;
    Group selected;
    SquadInfo squadInfo(int slot)const;
    void commandSquad(int slot,bool right=false,bool twice=false,bool clicked=false);
    Rect squadBox(int slot,const SquadInfo* info=nullptr)const;
    bool battlefieldAt(XY p)const;
    void drawSquads();
    void drawRoute(bool radar);
    void frameGroup(const Group& members);
    std::wstring hint,toast;
    float toastUntil=0;
    int toastTone=0;
    App(Renderer&,SDL_Window*,bool silent=false);
    void startProtocolSkirmish();
    void start(bool training=false,bool combined=false,bool advanced=false,bool field=false,bool heroes=false,bool coast=false,bool blitz=false,bool protocols=false);
    void layout();
    void event(const SDL_Event&);
    void update(float dt);
    P edgeMotion()const;
    void render();
    void drawMenu();
    void drawAside();
    void drawTech();
    void drawStrategy();
    int protocolSelection=0;
    ProtocolId supportId=ProtocolId::Count;
    Rect protocolDock()const;
    Rect protocolKey(int row)const;
    bool overProtocol(XY p)const;
    void drawProtocolRail();
    void drawProtocolTree();
    void drawProtocolComparison(XY origin);
    void collectProtocolEffects();
    void collectProtocolFields();
    float tween()const{return spectator||popup()?0.f:bound(accum/timeStep,0.f,1.f);}
    void protocolOnMap();
    void aimProtocol(ProtocolId id);
    void collectStrategicEffects();
    void collectOperations();
    void collectSkillEffects();
    void collectBattleEffects();
    void collectUnitEffects();
    P miniWorld(XY at)const;
    void aimGlobal(K k);
    void drawDrill(float x);
    void drawBar();
    void drawMap();
    void drawMini();
    void drawOverlay();
    void drawModels();
    void drawTooltip();
    void collect();
    void addObject(K k,int side,P where,float yaw=0,float gunAngle=0,int poseID=0,Mat mat=Mat::Solid,
                   float flash=0,float scale=1,float height=1,float baseY=0,int skin=-1);
    void logo(XY p,float h);
    void zone(Rect,Op,int a=0,int b=0,std::wstring tip={});
    void button(Rect,std::wstring_view,Op,int a=0,bool active=false,std::wstring tip={},float size=15);
    void dialog(Overlay);
    bool popup()const{return overlay!=Overlay::None;}
    float w()const{return art.width;}
    float h()const{return art.height;}
    Rect miniMap()const{
        if(spectator)return {w()-263,h()-274,242,168};
        if(sim().drill){
            if(!largeRadar)return {20,h()-184,236,150};
            const float span=std::min(view.area.w*.43f,508.f);
            const float depth=span*sim().arena.spanZ()/sim().arena.spanX();
            return {20,h()-34-depth,span,depth};
        }
        if(sim().arena.north){
            float length=largeRadar?std::min(h()-212.f,710.f):222.f;
            float span=length*sim().arena.spanX()/sim().arena.spanZ();
            return {largeRadar?w()-354-span:w()-322,74,span,length};
        }
        // Preserve the map aspect ratio. L grows into the battlefield.
        float span=largeRadar?std::min(512.f,494.f+(h()-900)*.25f):306.f;
        return {w()-16-span,74,span,span*sim().arena.spanZ()/sim().arena.spanX()};
    }
    XY miniPoint(P p)const;
    MapPick pickMini(XY at);
    void mapInput(bool left);
    void drawRadarTools();
    void apply(const Button&,bool right);
    void cancelMode();
    void changeFocus();
    void key(SDL_Keycode,bool down,bool repeating);
    void click(int button,bool twice);
    void release(int button);
    void move(XY);
    void zoom(float step);
    void setView(P,float);
    void home();
    void selectWing(int category,bool locate);
    void fit();
    void minimapMove();
    void issueTarget(P p,Id target,int mine=-1);
    bool pointerCommand(P p,Id target,Act action,int mine=-1);
    Id hitAt(XY)const;
    int oreAt(XY)const;
    void choose(Group ids,bool add=false);
    void order(Act);
    void ability();
    std::span<const K> productionItems()const;
    bool quickBuy(SDL_Keycode k);
    void undoPurchase(K filter=K::None);
    struct SitePin {Id yard;int receipt;K kind;P point;};
    std::vector<SitePin> sites;
    struct CampaignSnapshot {
        Game simulation;
        Campaign script;
        View camera;
        Group selection;
        std::vector<SitePin> pins;
    };
    std::unique_ptr<CampaignSnapshot> campaignSave;
    int siteReceipt=0;
    const Work* siteOrder()const;
    bool pinned(int receipt)const;
    void openSite(int lane);
    std::wstring placementIssue(K kind,P where)const;
    P buildPoint(P cursor)const;
    void placeAt(P cursor);
    void placeReserved();
    void stageKit(Entity& hq,bool returnToBattle,K kind=K::None);
    void purchase(K,bool right=false);
    Id preferredFactory(K);
    Entity* orderedKit(K);
    Entity* current();
    Entity* casterAt(P at,Id aimed);
    Entity* finished(K kind=K::None);
    void sound(Cue,float level=1);
    void message(std::wstring,int tone=0);
    void screenMusic();
    void showcase(K);
    bool variantAvailable()const{
        return infantry(model)||(Art::head(model)&&!turntable(model)&&!flying(model))||model==K::Hauler||transport(model);
    }
    void capture(const std::filesystem::path&);
    void demo(const std::filesystem::path&,bool coastOnly=false,bool doctrineOnly=false,bool protocolOnly=false);
};
void spectate(App& app,const std::filesystem::path& path,bool check=false,bool blitz=false);
inline constexpr RGB ink=0x081720,panel=0x133340,trim=0x2f4b59,paper=0xeaf2f4,subtle=0xa4bdc9,
    gold=0xffc664,cyan=0x56d7d5,good=0x71edbd,danger=0xf97662;
inline constexpr float speeds[]={.5f,1.f,2.f};
inline constexpr const wchar_t* branchNames[]={L"建筑",L"陆军",L"海军",L"空军",L"防御"};
inline RGB ownerColor(int side){return side<0?gold:side?danger:cyan;}
inline std::wstring num(int n){return std::to_wstring(n);}
void rankStar(Canvas& art,XY centre,float radius,RGB color);
}
