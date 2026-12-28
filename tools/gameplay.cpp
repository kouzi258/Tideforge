#define SDL_MAIN_HANDLED
#include "app.hpp"
#include "../tests/driver.hpp"
#include "../tests/front_driver.hpp"
#include "../tests/siege_driver.hpp"
#include <windows.h>
#include <objbase.h>
#include <io.h>
#include <fcntl.h>
#include <cstdio>
#include <iostream>
#include <stdexcept>
#include <fstream>
using namespace forge;
namespace {
constexpr int fps=30,width=1600,height=900;
struct Capture {
    Renderer renderer;
    App app;
    Music mixer;
    std::ofstream sound;
    int frames=0;
    bool preview=false;
    std::filesystem::path previewDir="qa/front";
    std::wstring headline,caption,chapter;
    Capture(HWND hwnd,const char* path):renderer(hwnd,width,height),app(renderer,nullptr,true),sound(path,std::ios::binary){
        app.recording=&mixer;app.edges=false;app.masterMusic=.58f;app.masterSfx=.43f;
        if(!sound)throw std::runtime_error("Audio output error");
    }
    void frame(float fade=1.f){
        std::array<short,Music::rate*2/fps> stereo{};
        mixer.render(stereo);
        sound.write(reinterpret_cast<const char*>(stereo.data()),sizeof(stereo));
        if(!preview||frames%fps==0){
            app.render();
            if(fade<1||!headline.empty()){
                renderer.beginUI();
                if(guided)drawInstruction();
                else if(!headline.empty()){
                    auto& pen=app.art;
                    Rect base{281,app.page==Page::Match&&!app.sim().drill?742.f:832.f,668,47};
                    pen.fill(base,ink,.94f,5);pen.fill({base.x+1,base.y+6,3,35},gold);
                    pen.text(headline,{base.x+18,base.y,112,46},19,gold,true);
                    pen.fill({base.x+117,base.y+12,1,23},0x526775);
                    pen.text(caption,{base.x+136,base.y,517,46},17,paper,true);
                    if(!chapter.empty()){
                        Rect tag{958,base.y,214,47};
                        pen.fill(tag,ink,.94f,5);
                        pen.text(chapter,tag,16,0x83e6cc,true,Align::Center);
                    }
                }
                if(fade<1)app.art.fill({0,0,width,height},ink,1-fade);
                renderer.endUI();
            }
            if(preview)renderer.capture(previewDir/(std::to_string(frames/fps-(previewDir=="qa/front"?2:0))+".png"));
            else{
                auto pixels=renderer.readFrame();
                if(std::fwrite(pixels.data(),1,pixels.size(),stdout)!=pixels.size())throw std::runtime_error("Video pipe error");
            }
            renderer.present(false);
        }
        frames++;
    }
    #include "north_walkthrough.inl"
    #include "campaign_walkthrough.inl"
    #include "walkthrough.inl"
    #include "coast_walkthrough.inl"
    #include "industry_walkthrough.inl"
    #include "doctrine_walkthrough.inl"
    #include "protocol_walkthrough.inl"
    void runHeroes(bool proof){
        preview=proof;previewDir="qa/champions";
        if(preview)std::filesystem::create_directories(previewDir);
        auto verify=[](bool ok,const char* why){if(!ok)throw std::runtime_error(why);};
        auto cut=[&](int seconds,const wchar_t* tag,const wchar_t* title,const wchar_t* note,auto perform){
            chapter=tag;headline=title;caption=note;
            int n=fps*seconds;
            for(int j=0;j<n;j++){
                perform(j);app.update(1.f/fps);
                if(frames>=67*fps){
                    float gain=bound((68*fps-frames)/float(fps),0.f,1.f);
                    mixer.musicLevel*=gain;mixer.effectsLevel*=gain;
                }
                frame(bound(std::min(j+1,n-j)/6.f,0.f,1.f));
            }
            app.move({-1,-1});
        };
        auto setFaction=[&](Faction team){
            app.player=team;app.enemy=rival(team);
        };
        auto practice=[&](Faction team,P center,float zoom)->Game&{
            setFaction(team);
            app.largeMap=false;app.mist=false;app.difficulty=1;app.start();
            auto& g=app.sim();g.difficulty=-1;g.entities.clear();g.begin();
            g.spawn(0,K::Base,{-36,11});g.spawn(1,K::Base,{36,-11});
            g.spawn(0,K::Refinery,{-40,3});g.spawn(0,K::Barracks,{-30,17});
            g.spawn(0,K::Academy,{-45,10});g.spawn(0,K::Lab,{-44,18});
            g.spawn(0,K::Plant,{-31,3});
            g.refresh();g.visibility();
            app.choose({});app.production=1;app.infantryTab=true;
            app.setView(center,zoom);
            return g;
        };
        auto detail=[&](K k,Faction team,int seconds){
            app.showcase(k);app.apply({{},Op::ViewFaction,int(team)},false);
            app.spin=-.76f;app.modelTurn=app.wall;
            cut(seconds,L"",L"",L"",[&](int j){
                if(k==K::Hero&&j==fps*2)app.apply({{},Op::Pose},false);
            });
            app.apply({{},Op::Back},false);
        };
        app.move({-1,-1});app.mist=true;app.largeMap=true;setFaction(Faction::Seawall);
        cut(4,L"",L"",L"",[&](int j){
            if(j==50){app.apply({{},Op::SetFaction,0},false);app.apply({{},Op::SetFaction,1},false);}
        });
        detail(K::Siege,Faction::Seawall,3);
        detail(K::Siege,Faction::Gale,3);
        detail(K::Hero,Faction::Seawall,4);
        constexpr auto exercise=L"战术教学  ·  预设交战";
        {
            auto& g=practice(Faction::Seawall,{-11.5f,-6.f},48);
            Id hero=g.spawn(0,K::Hero,{-15,-6});
            Id friendId=g.spawn(0,K::Tank,{-16,-9.8f});
            Group team{hero,friendId,g.spawn(0,K::Rifle,{-15,-3.5f}),g.spawn(0,K::Rocket,{-18,-4})};
            Group hostile;
            for(int i=-1;i<=1;i++)hostile.push_back(g.spawn(1,i?K::Tank:K::Siege,{-8.f+i*.6f,-6.f+i*4.5f}));
            g.give(team,{Act::Hold});g.give(hostile,{Act::Hold});g.refresh();app.choose({hero});
            bool protectedAlly=false,slowed=false;
            cut(7,exercise,L"镇澜",L"F 震荡壁垒。震伤并减速敌人，为身边的步兵和车辆减伤 45%。",[&](int j){
                if(j==21)app.ability();
                if(auto* ally=g.find(friendId))protectedAlly|=ally->shield>0;
                for(Id id:hostile)if(auto* tank=g.find(id))slowed|=tank->slowed>0;
            });
            verify(protectedAlly&&slowed,"Shield or shock missing");
        }
        detail(K::Hero,Faction::Gale,4);
        {
            auto& g=practice(Faction::Gale,{-11,-6},49);
            Id hero=g.spawn(0,K::Hero,{-17,-6});
            Group enemies;
            for(int i=-1;i<=1;i++)enemies.push_back(g.spawn(1,K::Tank,{-11.f+i*3.6f,-6.f+i*1.6f}));
            g.give(enemies,{Act::Hold});g.give(Group{hero},{Act::Hold});
            g.refresh();app.choose({hero});
            P goal{-5.1f,-6};
            verify(g.dashIssue(*g.find(hero),goal).empty(),"Blocked demonstration dash");
            int marked=0;
            cut(6,exercise,L"流萤",L"F 后点击敌阵背后的空地。突袭命中后，标记目标 5 秒。",[&](int j){
                if(j==9){app.ability();app.move(app.view.project(goal));}
                if(j==50){
                    app.pointerCommand(goal,0,Act::Salvo);app.cancelMode();app.move({-1,-1});
                    for(Id id:enemies)if(g.find(id)&&g.find(id)->marked>0)++marked;
                }
            });
            verify(marked>=2,"Dash missed opposing vehicles");
        }
        {
            auto& g=practice(Faction::Gale,{-12,-6},49);
            Id hero=g.spawn(0,K::Hero,{-13,-6}),mcv=g.spawn(1,K::MCV,{-20,-6});
            g.give(Group{hero},{Act::Hold});g.refresh();app.choose({hero});
            cut(6,exercise,L"碾压 0 / 4",L"基地车碾压等级为 3。两位英雄的被碾压等级为 4，车辆会绕行。",[&](int j){
                if(j==8)g.give(Group{mcv},{Act::Move,{-4,-6}});
            });
            verify(g.find(hero)&&g.find(mcv)&&g.find(mcv)->p.x>-10&&!g.sides[1].crushed,"Hero avoidance failed");
        }
        {
            setFaction(Faction::Gale);app.mist=true;app.largeMap=true;
            app.start(false,true,false,true,true);app.sim().difficulty=-1;
            cut(5,L"F7  ·  双雄前线",L"定位英雄",L"按 Y 选中英雄。开局已有三级科技、轰炸机和运输机。",[&](int j){
                if(j==59)app.selectWing(3,true);
                if(j==102)app.apply({{},Op::FindHero},false);
            });
        }
        {
            auto& g=practice(Faction::Gale,{-12,-5},36);
            P pad=World::invalid,target{-6,-5};
            for(int r=0;r<10&&pad==World::invalid;r++)
                for(int z=-r;z<=r&&pad==World::invalid;z++)
                    for(int x=-r;x<=r;x++)if(std::max(std::abs(x),std::abs(z))==r){
                        P p{-33.f+x,-7.f+z};
                        if(g.site(0,K::Airfield,p).empty()){pad=p;break;}
                    }
            verify(pad!=World::invalid,"Missing valid airfield site");
            g.spawn(0,K::Airfield,pad);
            g.spawn(1,K::Plant,{46,-11});g.spawn(1,K::Refinery,{39,3});g.spawn(1,K::Factory,target);
            Id a=g.spawn(0,K::Bomber,{-15,-7.5f}),b=g.spawn(0,K::Bomber,{-16,0});
            g.refresh();g.visibility();app.production=3;app.infantryTab=false;app.choose({a,b});
            verify(g.sides[0].online(),"Airport unpowered");
            bool returned=false,queued=false,reloaded=false,released=false,landed=false;
            cut(18,exercise,L"夜枭轰炸机",L"F 后点击目标区域。每架投下三枚集束炸弹，随后自动返航。",[&](int j){
                if(j==8){app.ability();app.move(app.view.project(target));}
                if(j==32){
                    app.pointerCommand(target,0,Act::Salvo);app.cancelMode();app.move({-1,-1});
                }
                float x=bound((j-94)/66.f,0.f,1.f);x=x*x*(3-2*x);
                app.setView(P{-12,-5}+(pad-P{-12,-5})*x,36.f+4*x);
                if(j==108){headline=L"自动返航";caption=L"两机共用一座机场。先到的降落，另一架在附近盘旋。";}
                auto* lead=g.find(a);auto* wing=g.find(b);
                returned|=lead->flight==Flight::Return;
                queued|=lead->flight==Flight::Holding||wing->flight==Flight::Holding;
                if(!landed&&(lead->flight==Flight::Loading||wing->flight==Flight::Loading)){
                    landed=true;
                    if(wing->flight==Flight::Loading){std::swap(lead,wing);std::swap(a,b);}
                    app.choose({a});
                }
                if(j==215){headline=L"地面装填";caption=L"供电正常时装填 6 秒。缺电或机场受封锁时进度暂停。";}
                if(j==297){
                    app.pointerCommand(pad+P{10,3},0,Act::Move);
                    headline=L"预定航线";caption=L"装填时右键指定下个目的地，按 X 取消后续指令。";
                }
                reloaded|=landed&&lead->flight==Flight::Takeoff;
                released|=reloaded&&lead->flight==Flight::Ready&&lead->p.x>pad.x+3;
                if(j==420){app.choose({b});headline=L"轮换出击";caption=L"第一架满载起飞，等待中的第二架接着降落补弹。";}
            });
            verify(returned&&queued&&landed&&reloaded&&released,"Missing resupply sequence");
        }
        {
            setFaction(Faction::Seawall);
            app.largeMap=false;app.mist=false;app.difficulty=1;app.start(false,true,false,true,true);
            auto& g=app.sim();app.selectWing(1,false);app.pointerCommand(g.arena.bases[1],0,Act::Advance);
            for(int i=0;i<157;i++)g.tick();
            g.sounds.clear();app.timeOfDay=g.clock;
            cut(8,L"断潮湾  ·  标准 AI",L"混编推进",L"框选地面部队，按 A 再左键点选进攻地点。Y 可随时切回英雄。",[&](int j){
                float t=float(j)/(8*fps);
                app.setView({10+15*t,-2-6*t},26-3*t);
                if(j==91){
                    if(auto* h=g.first(0,K::Hero)){app.choose({h->id});app.ability();}
                }
                if(j==160)app.selectWing(1,false);
            });
        }
        verify(frames==68*fps,"Incorrect length of hero reel");
    }
    void runInfantry(bool proof){
        preview=proof;previewDir="qa/infantry";
        if(preview)std::filesystem::create_directories(previewDir);
        app.mist=true;app.largeMap=true;app.difficulty=1;app.move({-1,-1});
        auto verify=[](bool ok,const char* why){if(!ok)throw std::runtime_error(why);};
        auto cut=[&](int seconds,const wchar_t* title,const wchar_t* note,auto event){
            headline=title;caption=note;
            chapter=frames<7*fps?L"F6  ·  步兵开局":frames<13*fps?L"F4  ·  碾压演练":
                frames<47*fps?L"战术教学  ·  预设交战":frames<58*fps?L"F6  ·  操作演示":L"遭遇战  ·  标准 AI";
            int count=fps*seconds;
            for(int j=0;j<count;j++){
                event(j);app.update(1.f/fps);
                if(frames>=63*fps){
                    float gain=bound((64*fps-frames)/float(fps),0.f,1.f);
                    mixer.musicLevel*=gain;mixer.effectsLevel*=gain;
                }
                frame(bound(std::min(j+1,count-j)/6.f,0.f,1.f));
            }
            app.move({-1,-1});
        };
        auto still=[](int){};
        auto pick=[&](K k){
            auto* unit=app.sim().first(0,k);
            verify(unit!=nullptr,"Missing demonstration unit");
            app.choose({unit->id});
        };
        // Each vignette uses the live map and rules. Positions and orders
        // are staged so the same interaction can be seen at a normal speed.
        auto range=[&](P center,float zoom)->Game&{
            app.largeMap=false;app.mist=false;app.start();
            auto& g=app.sim();g.difficulty=-1;g.entities.clear();g.begin();
            g.spawn(0,K::Base,{-36,11});g.spawn(1,K::Base,{36,-11});
            g.spawn(0,K::Refinery,{-40,3});
            g.spawn(0,K::Barracks,{-30,17});
            g.spawn(0,K::Academy,{-45,10});g.spawn(0,K::Lab,{-44,18});
            g.spawn(0,K::Plant,{-31,3});
            g.refresh();g.visibility();
            app.choose({});app.production=1;app.infantryTab=true;
            app.setView(center,zoom);
            return g;
        };
        auto startWing=[&](){
            app.difficulty=1;app.largeMap=true;app.mist=true;app.start(false,true,false,true);
            app.sim().difficulty=-1;
        };
        cut(3,L"",L"",still);
        startWing();
        cut(4,L"步兵前线",L"主菜单按 F6 直接开局。Tab 切换技能组。",[&](int j){
            if(j==33||j==66||j==93)app.changeFocus();
        });
        app.start(true);pick(K::Hauler);
        cut(6,L"矿车碾压",L"F4 演练。矿车能压过步兵，遇到同级车辆绕行。",[&](int j){
            if(j==18)app.pointerCommand({-25,-3},0,Act::Move);
        });
        verify(app.sim().sides[0].crushed==1&&app.sim().first(1,K::Hauler),"Harvester drill failed");
        {
            auto& g=range({-38,-3},38);
            Id truck=g.spawn(0,K::Hauler,{-40,-4});
            g.give(Group{truck},{Act::Mine,{},0,0});
            for(int i=0;i<165&&!g.find(truck)->cargo;i++)g.tick();
            verify(g.find(truck)->cargo>0,"Harvester not loaded");
            Id target=g.spawn(1,K::Rifle,{-34,-6});
            g.give(Group{target},{Act::Hold});pick(K::Hauler);
            app.infantryTab=false;g.sounds.clear();
            cut(7,L"满载反击",L"满载时右键敌兵，碾压结束后矿车恢复交矿路线。",[&](int j){
                if(j==2)app.move(app.view.project(g.find(target)->p,.6f));
                if(j==19){
                    app.pointerCommand(g.find(target)->p,target,Act::Move);
                    app.move({-1,-1});
                }
            });
            verify(!g.find(target)&&g.sides[0].crushed==1&&g.sides[0].earned>0&&
                g.find(truck)->order.type==Act::Mine,"Loaded harvester did not return");
        }
        {
            auto& g=range({-11,-6},49);
            Id medic=g.spawn(0,K::Medic,{-16,-6});
            Group team,enemy;
            for(int i=-1;i<=1;i++){
                team.push_back(g.spawn(0,i==0?K::Rocket:K::Rifle,{-13.f,-6+i*2.3f}));
                enemy.push_back(g.spawn(1,K::Rifle,{-6.4f,-6+i*2.3f}));
                g.use(enemy.back());
            }
            g.give(team,{Act::Hold});pick(K::Medic);
            app.pointerCommand(g.find(team[1])->p,team[1],Act::Move);
            cut(4,L"白芷医疗兵",L"右键跟随友军。受压时按 F 群体急救并解除减速。",[&](int j){
                if(j==39)app.ability();
            });
            verify(g.find(medic)&&g.find(medic)->cooldown>0,"No emergency aid");
        }
        {
            auto& g=range({-11,-6},47);
            Id engineer=g.spawn(0,K::Engineer,{-15,-6});
            Id academy=g.spawn(1,K::Academy,{-6,-6});
            g.spawn(1,K::Plant,{1,-13});g.refresh();
            auto* old=g.first(0,K::Academy);g.sell(old->id);g.messages.clear();g.sounds.clear();
            pick(K::Engineer);
            cut(6,L"桥钉工程师",L"右键接管研究所。作业 4 秒后，科技和建造范围随之转移。",[&](int j){
                if(j==1)app.move(app.view.project(g.find(academy)->p,1.5f));
                if(j==17){app.pointerCommand(g.find(academy)->p,academy,Act::Move);app.move({-1,-1});}
            });
            verify(!g.find(engineer)&&g.find(academy)->side==0&&g.technology(0)==3,"Capture failed");
        }
        {
            auto& g=range({-10,-6},42);
            Id sapper=g.spawn(0,K::Sapper,{-9,-6}),arc=g.spawn(0,K::Warden,{-14,-6});
            g.spawn(0,K::Rocket,{-17,-8});g.spawn(0,K::Rocket,{-17,-4});
            Id a=g.spawn(1,K::Tank,{-.3f,-6}),b=g.spawn(1,K::Tank,{2.7f,-4}),c=g.spawn(1,K::Tank,{2.7f,-8});
            pick(K::Sapper);
            bool fired=false,locked=false;
            cut(7,L"伏砂与霆卫",L"磁雷减速，电弧连锁。过载能封锁武器，仍要避开碾压。",[&](int j){
                if(j==3)app.ability();
                if(j==17)app.pointerCommand({-15,-10},0,Act::Move);
                if(j==30){
                    for(Id tank:{a,b,c})g.give(Group{tank},{Act::Move,{-15,g.find(tank)->p.z}});
                    pick(K::Warden);
                }
                if(auto* guard=g.find(arc)){
                    fired|=guard->lastFire>0;
                    if(!locked&&g.find(a)&&close(guard->p,g.find(a)->p,overloadRadius)){
                        app.ability();locked=guard->cooldown>0;
                    }
                }
                if(j==160&&g.find(sapper))pick(K::Sapper);
            });
            verify(g.traps.empty()&&fired&&locked,"Ambush failed");
        }
        {
            auto& g=range({-8,-6},38);
            Id first=g.spawn(0,K::Skyguard,{-17,-8}),second=g.spawn(0,K::Skyguard,{-17,-4});
            g.spawn(0,K::Rifle,{-14,-6});
            Id bomber=g.spawn(1,K::Bomber,{6,-6});
            g.give(Group{bomber},{Act::Move,{-28,-6}});
            app.choose({first,second});
            cut(5,L"隼眼防空兵",L"架枪增加 4 格射程，双发导弹拦截重型轰炸机。",[&](int j){
                if(j==10)app.ability();
            });
            verify(!g.find(bomber),"Air defence failed");
        }
        {
            auto& g=range({-10,-6},40);
            Id tube=g.spawn(0,K::Mortar,{-18,-7});
            auto* soldier=g.find(g.spawn(0,K::Rifle,{-13,-5}));
            g.spawn(0,K::Rocket,{-14,-7});g.spawn(0,K::Rocket,{-13,-8});
            g.spawn(1,K::Turret,{-2,-6});g.refresh();pick(K::Mortar);
            bool covered=false;
            cut(5,L"山雀迫击炮",L"F 再点目标区。烟幕令双方的步兵、车辆直射承伤减半。",[&](int j){
                if(j==5){app.ability();app.move(app.view.project({-11,-6}));}
                if(j==30){
                    app.pointerCommand({-11,-6},0,Act::Salvo);
                    app.cancelMode();app.move({-1,-1});
                }
                if(j==35)g.give(Group{soldier->id},{Act::Advance,{-5,-6}});
                covered|=soldier->smoked;
            });
            verify(g.find(tube)&&covered,"Smoke round missed");
        }
        {
            startWing();auto& g=app.sim();
            app.production=0;app.choose({g.first(0,K::Base)->id});
            app.setView(g.arena.home(0,{-23,6}),12.8f);
            app.purchase(K::Plant);for(int i=0;i<112;i++)g.tick();
            g.sounds.clear();app.purchase(K::Plant);
            P at=World::invalid,origin=g.first(0,K::Academy)->p;
            int initialPlants=g.count(0,K::Plant);
            for(int x=15;x>=6&&at==World::invalid;--x)for(int z=-9;z<=9;++z){
                P p=snapped(origin+P{float(x),float(z)});
                if(!close(p,origin,extensionRadius)||close(p,g.arena.bases[0],buildRadius)||
                   !g.site(0,K::Plant,p).empty())continue;
                at=p;break;
            }
            verify(at!=World::invalid,"No expansion site");
            app.setView((at+g.arena.bases[0])*.5f,16.f);
            app.move(app.view.project(at));
            cut(6,L"扩建基地",L"陆地设施能向外延伸建造范围。选址时观察外沿和占地标记。",[&](int j){
                if(j==60){
                    app.click(SDL_BUTTON_LEFT,false);app.release(SDL_BUTTON_LEFT);app.move({-1,-1});
                }
                if(j==108)app.purchase(K::Turret);
                if(j==110){
                    for(int n=0;n<126;n++)g.tick();
                    app.purchase(K::Turret);app.move(app.view.project(at+P{10,1}));
                }
            });
            verify(g.count(0,K::Plant)==initialPlants+1,"New generator not deployed");
            app.cancelMode();app.setView(g.arena.bases[0],23.f);
            app.edges=true;
            cut(5,L"边缘卷屏",L"鼠标停在生产栏最右侧向东移动，停在最左侧返回。",[&](int j){
                if(j==6)app.move({app.w()-1,app.h()*.5f});
                if(j==72)app.move({1,app.h()*.5f});
                if(j==139)app.move({-1,-1});
            });
            app.edges=false;
        }
        {
            app.largeMap=false;app.mist=false;app.start(false,true,false,true);
            auto& g=app.sim();g.difficulty=1;
            app.pointerCommand(g.arena.bases[1],0,Act::Advance);
            for(int i=0;i<153;++i)g.tick();
            app.setView({15,-6},27.f);g.sounds.clear();app.timeOfDay=g.clock;
            cut(6,L"混编突击",L"框选部队，按 A 左键指定进攻区域。按 I 补充步兵。",[&](int j){
                float progress=float(j)/(6*fps);
                app.setView({11+progress*13,-1-progress*7},28-progress*4);
                if(j==56)for(auto& v:g.entities)if(!v.side&&v.alive&&braced(v.kind)&&v.target)g.use(v.id);
            });
        }
        verify(frames==64*fps,"Unexpected tour length");
    }
    void runDrill(){
        for(int trial=0;trial<3;trial++){
            app.start(true);
            if(trial==2)app.choose({2});
            int duration=(trial==0?7:trial==1?5:9)*fps;
            for(int i=0;i<duration;i++){
                if(i==3){
                    app.message(trial==0?L"普通移动    碾压 1  /  被碾压 3":trial==1?L"液压突进    碾压 2  /  被碾压 3":L"基地车    碾压 3  /  被碾压 4",1);
                }
                if(trial==1&&i==26)app.ability();
                if(i==42){
                    app.move(app.view.project({-25,trial==2?14.f:5.f}));
                    app.click(SDL_BUTTON_RIGHT,false);app.release(SDL_BUTTON_RIGHT);
                }
                app.update(1.f/fps);
                float fade=bound(std::min(i,duration-i)/6.f,0.f,1.f);
                if(trial==2){
                    float gain=bound((duration-i)/31.f,0.f,1.f);
                    mixer.musicLevel*=gain;mixer.effectsLevel*=gain;
                }
                frame(fade);
            }
            if(app.sim().sides[0].crushed!=(trial==1?2:1))throw std::runtime_error("Drill diverged");
        }
    }
    void runFront(bool proof){
        if(proof)std::filesystem::create_directories("qa/front");
        preview=proof;
        for(int j=0;j<2*fps;j++){
            app.update(1.f/fps);
            frame(bound(std::min(j,60-j)/9.f,0.f,1.f));
        }
        app.difficulty=1;app.mist=true;app.start(false,true);
        auto& g=app.sim();FrontPilot pilot;
        struct Cut{
            int at;P a,b;float fromZoom,toZoom;int tab;K focus;
            const wchar_t* name;const wchar_t* note;
        };
        // One continuous match. Only the spectator camera and on-screen labels
        // change between shots. No replay state is restored between views.
        const Cut scene[]={
            {0,{-49,10},{-53,4},20,22,2,K::None,L"联合出击",L"舰队先向北航行，登陆艇在西岸接应两辆战车。"},
            {4,{-64,-5},{-56,-23},29,24,2,K::None,L"绕过暗礁",L"防空艇展开近防，掩护工程师抢占北部补给站。"},
            {8,{-56,-9},{-54,-24},36,28,2,K::Lander,L"载车离岸",L"坦克与防空车同船，准备从北岸登陆。"},
            {12,{-33,3},{-19,-20},24,26,3,K::None,L"越过山脊",L"截击机、直升机、反潜机前往北站支援。"},
            {16,{-33,-33},{-25,-31},28,33,2,K::Lander,L"抢滩登陆",L"登陆艇留在水面，战车在岸上展开。"},
            {21,{1,-46},{4,-46},27,31,2,K::Frigate,L"争夺北站",L"主动声呐锁定敌舰，巡洋舰在后方提供火力。"},
            {26,{-15,-8},{-9,-13},26,30,3,K::Lift,L"机降增援",L"运输机飞越内陆山地，把四名步兵送到前线。"},
            {30,{4,-46},{1,-47},30,32,2,K::None,L"守住航道",L"消灭进犯的敌舰，恢复补给站的收入与维修。"},
            {37,{-20,-26},{5,-24},28,24,1,K::Tank,L"侧翼推进",L"登陆部队沿北岸向敌方基地推进。"},
            {43,{17,-16},{30,-12},22,26,3,K::None,L"压制防空",L"反潜机开启电磁封锁，让敌方防空塔短暂停火。"},
            {47,{29,-12},{34,-10},28,32,3,K::Bomber,L"集束投放",L"航空炸弹覆盖建筑，地面部队从北侧切入。"},
            {51,{34,-29},{34,-22},23,22,2,K::Cruiser,L"舰炮支援",L"巡洋舰抵达外海，向岸上基地开炮。"},
            {56,{33,-12},{35,-12},27,29,1,K::None,L"围攻据点",L"第一轮空袭结束，前线部队持续施压。"},
            {67,{34,-12},{36,-11},32,36,1,K::None,L"最后一击",L"突破防线，集中火力击毁指挥部。"}
        };
        int active=-1;
        constexpr int length=75*fps;
        for(int i=0;i<length;i++){
            int old=g.frame;app.update(1.f/fps);
            if(old!=g.frame)pilot.decide(g);
            int cut=active;
            if(cut+1<int(std::size(scene))&&i>=scene[cut+1].at*fps)++cut;
            auto& c=scene[cut];
            if(cut!=active){
                active=cut;Group picked;
                for(auto id:g.military(0)){
                    auto* e=g.find(id);
                    if(c.focus!=K::None?(c.focus==e->kind):(album(e->kind)==c.tab&&!transport(e->kind)))
                        picked.push_back(id);
                }
                app.choose(picked);app.production=c.tab;
            }
            int stop=active+1<int(std::size(scene))?scene[active+1].at*fps:length;
            float t=bound(float(i-c.at*fps)/(stop-c.at*fps),0.f,1.f);
            if(active==0||active==6||active>=9)t=t*t*(3-2*t);
            app.setView(c.a+(c.b-c.a)*t,c.fromZoom+(c.toZoom-c.fromZoom)*t);
            if(g.winner<0){headline=c.name;caption=c.note;}else{headline=L"";caption=L"";}
            float gain=bound(float(length-i)/43.f,0.f,1.f);
            mixer.musicLevel*=gain;mixer.effectsLevel*=gain;
            frame(bound(std::min((i+1)/8.f,(length-i)/18.f),0.f,1.f));
            if(proof&&i%30==0){
                std::cerr<<i/30<<" "<<g.clock<<" kills "<<g.sides[0].kills<<" fx "<<g.effects.size()
                    <<" active "<<pilot.emp<<"/"<<pilot.salvos<<" drop "<<g.lastLanding.size()<<"\n";
            }
        }
        if(g.winner!=0)throw std::runtime_error("Combined strategy failed");
        std::cerr<<"Joint win "<<g.clock<<"s. Naval income "<<g.sides[0].seaIncome
                 <<". Losses "<<g.sides[0].losses<<" / "<<g.sides[1].losses<<".\n";
    }
    void runArsenal(bool proof){
        preview=proof;previewDir="qa/arsenal";
        if(preview)std::filesystem::create_directories(previewDir);
        app.difficulty=0;app.mist=true;app.largeMap=true;app.move({-1,-1});
        auto show=[&](int seconds){
            for(int j=0;j<fps*seconds;j++){
                app.update(1.f/fps);
                frame(bound(std::min(j+1,fps*seconds-j)/6.f,0.f,1.f));
            }
        };
        show(2);
        app.dialog(Overlay::Tech);show(4);
        app.showcase(K::Siege);app.modelTurn=0;show(3);
        app.apply({{},Op::ShowModel,ix(K::Carrier)},false);app.modelTurn=0;show(3);
        app.start();app.fit();
        headline=L"双岬海峡";caption=L"把陆上和海上的矿区连起来，保护两翼的补给站。";
        show(3);
        auto& g=app.sim();Entrenched pilot;pilot.rush=true;
        if(!g.use(1))throw std::runtime_error("MCV deployment failed");
        // The same playthrough as the research-first regression. Every event
        // in the time cuts is simulated, including enemy orders under fog.
        struct Cut{
            int from,seconds;P a,b;float fromZoom,toZoom;int tab;K unit;
            const wchar_t* title;const wchar_t* note;
        };
        constexpr Cut scenes[]={
            {0,5,{-173,26},{-171,24},32,25,0,K::MCV,L"展开基地",L"练习难度，开启战争迷雾。基地车按 F 展开。"},
            {11,5,{-177,7},{-178,4},29,34,0,K::Refinery,L"启动经济",L"在矿床旁部署精炼厂，随厂矿车自动往返。"},
            {47,5,{-175,32},{-176,39},25,34,1,K::Academy,L"研究所",L"远望研究所建成，开放狙击手、维修车和自行火炮。"},
            {71,5,{-174,23},{-174,19},27,35,0,K::Lab,L"实验室",L"保留研究所，部署深蓝实验室，解锁战略装备。"},
            {102,5,{-181,35},{-185,41},25,32,0,K::Pulse,L"静海脉冲塔",L"超武需要保持电力，对手将看到它的位置。"},
            {143,5,{-176,29},{-168,35},26,31,0,K::Orbital,L"天穹轨道炮",L"保护能源设施。断电期间充能暂停。"},
            {199,4,{-156,16},{-158,14},32,34,1,K::Factory,L"骤雨火箭车",L"重工厂开始生产新式装备，火箭车承担远程火力支援。"},
            {204,3,{-185,41},{-185,40},31,34,0,K::Pulse,L"脉冲引导",L"按 C 瞄准敌方基地，注意防备对手反制。"},
            {207,5,{174,-26},{173,-26},20,23,0,K::Pulse,L"电磁封锁",L"暂时封锁敌方机械和建筑。"},
            {247,5,{-158,14},{-161,18},32,36,1,K::Siege,L"磐岳出厂",L"双炮超重坦克，可碾过重甲或展开护盾。"},
            {295,3,{-168,35},{-168,35},27,32,0,K::Orbital,L"轨道引导",L"按 Z 发射。失去电力或科技前置都会中断引导。"},
            {298,7,{174,-26},{174,-26},18,22,0,K::Orbital,L"轨道打击",L"瞄准敌方指挥部，伤害自中心向外衰减。"},
            {305,5,{-161,23},{-140,20},23,24,1,K::None,L"全军出发",L"装甲集群前往东岸，后续增援陆续出发。"},
            {344,6,{36,-10},{65,-14},22,23,1,K::None,L"东岸推进",L"维修车随队抢修，装甲部队逼近东岸。"},
            {394,9,{137,-33},{150,-28},25,25,1,K::None,L"突破防线",L"坦克吸引火力，远程火炮清理周边设施。"},
            {413,12,{155,-26},{173,-26},21,26,1,K::None,L"终局攻坚",L"摧毁指挥部，继续清除敌方据点。"}
        };
        int impacts=0,launches=0;
        auto advance=[&](int old){
            pilot.run(g,old);
            if(g.launches[0]>launches){
                launches=g.launches[0];
                if(proof)std::cerr<<"Launch "<<launches<<" at "<<g.clock<<"s\n";
            }
            for(const auto& fx:g.effects)if(!fx.side){
                if(fx.kind==Fx::Beam)impacts|=2;
                if(fx.kind==Fx::Shock)impacts|=1;
            }
        };
        for(auto& s:scenes){
            while(g.frame<s.from*20&&g.winner<0){
                int old=g.frame;g.tick();advance(old);g.sounds.clear();
            }
            app.accum=0;app.timeOfDay=g.clock;
            app.setView(s.a,s.fromZoom);
            auto pick=[&](){
                if(auto* u=g.first(0,s.unit))app.choose({u->id});
                else app.choose({});
                app.production=s.tab;
            };
            if(s.unit!=K::None)pick();
            else{
                auto selection=g.military(0);
                if(s.from>330)std::erase_if(selection,[&](Id id){return g.find(id)->p.x<20;});
                app.choose(selection);app.production=s.tab;
            }
            int length=s.seconds*fps;
            for(int j=0;j<length;j++){
                float f=float(j)/length;f=f*f*(3.f-2.f*f);
                app.setView(s.a+(s.b-s.a)*f,s.fromZoom+(s.toZoom-s.fromZoom)*f);
                int old=g.frame;
                app.update(1.f/fps);
                if(g.frame>old)advance(old);
                if(s.unit!=K::None&&!app.current()&&g.first(0,s.unit))pick();
                if(g.winner==-1){headline=s.title;caption=s.note;}else{headline.clear();caption.clear();}
                float fade=bound(std::min(j+1,length-j)/5.f,0.f,1.f);
                if(s.from==204||s.from==295)fade=bound((j+1)/5.f,0.f,1.f);
                if(s.from==207||s.from==298)fade=bound((length-j)/5.f,0.f,1.f);
                if(&s==&scenes[std::size(scenes)-1]){
                    float gain=bound((length-j)/49.f,0.f,1.f);
                    mixer.musicLevel*=gain;mixer.effectsLevel*=gain;
                    fade*=bound((length-j)/22.f,0.f,1.f);
                }
                frame(fade);
            }
        }
        std::cerr<<"Strait winner "<<g.winner<<" at "<<g.clock<<"s, "<<g.launches[0]<<" launches, income "
            <<g.sides[0].earned<<", losses "<<g.sides[0].losses<<" / "<<g.sides[1].losses<<"\n";
        if(g.winner!=0||impacts!=3||g.technology(0)!=3)throw std::runtime_error("Research-first match diverged");
    }
    void runMatch(){
        for(int j=0;j<fps*2;++j){app.update(1.f/fps);frame(bound(std::min(j,60-j)/8.f,0.f,1.f));}
        app.largeMap=false;app.difficulty=1;app.start();auto& g=app.sim();g.use(1);TestPilot pilot(1);
        // Start and duration in simulation seconds. Between edits all commands and
        // all simulation ticks are still processed, including unseen battles.
        struct Segment {int from,length;P a,b;float zoom,endZoom;};
        constexpr Segment cuts[]={
            {0,5,{-34,11},{-33,9},28,26},
            {11,6,{-36,3},{-37,2},23,24},
            {35,6,{-36,12},{-38,14},22,20},
            {81,10,{-31,10},{10,-4},20,20},
            {91,14,{10,-4},{15,-8},20,23},
            {155,6,{9,-9},{13,-10},25,27},
            {224,14,{26,-10},{31,-11},21,24}
        };
        for(auto seg:cuts){
            while(g.frame<seg.from*20&&g.winner<0){
                g.tick();g.sounds.clear();pilot.decide(g,g.frame-1);
            }
            app.accum=0;app.timeOfDay=g.clock;app.setView(seg.a,seg.zoom);
            app.production=seg.from>=35;
            if(seg.from>=35&&seg.from<81){
                if(auto* u=g.first(0,K::Factory))app.choose({u->id});else app.choose({1});
            }else if(seg.from>=91){
                auto list=g.military(0);
                std::erase_if(list,[&](Id id){return g.find(id)->p.x<-9;});
                app.choose(list);
            }
            int count=seg.length*fps;
            for(int j=0;j<count;j++){
                float t=float(j)/count;if(seg.from==81)t=bound((t-.32f)/.68f,0.f,1.f);
                t=t*t*(3-2*t);
                app.setView(seg.a+(seg.b-seg.a)*t,seg.zoom+(seg.endZoom-seg.zoom)*t);
                if(seg.from==81){
                    if(j==15){app.move(app.view.project({-34,4}));app.click(SDL_BUTTON_LEFT,false);}
                    if(j>15&&j<41){
                        auto p=P{-34,4}+P{18,14}*((j-15)/25.f);
                        app.move(app.view.project(p));
                    }
                    if(j==41){app.release(SDL_BUTTON_LEFT);app.move({-1,-1});}
                    if(j==68)app.apply({{},Op::All},false);
                }
                int old=g.frame;
                app.update(1.f/fps);
                if(old!=g.frame)pilot.decide(g,old);
                float fade=bound(std::min(j+1,count-j)/6.f,0.f,1.f);
                if(seg.from==81||seg.from==91)fade=1;
                if(seg.from==224){
                    float gain=bound((count-j)/42.f,0.f,1.f);
                    mixer.musicLevel*=gain;mixer.effectsLevel*=gain;
                    fade=bound(std::min((j+1)/6.f,(count-j)/17.f),0.f,1.f);
                }
                frame(fade);
            }
        }
        if(g.winner!=0){
            auto at=g.clock;
            if(preview)while(g.frame<12000&&g.winner<0){g.tick();g.sounds.clear();pilot.decide(g,g.frame-1);}
            std::cerr<<"End of recording at "<<at<<", battle winner "<<g.winner<<" at "<<g.clock<<"\n";
            throw std::runtime_error("Standard match diverged");
        }
        std::cerr<<"Victory after "<<g.clock<<" simulation seconds. Mined "<<g.sides[0].earned<<", losses "<<g.sides[0].losses<<".\n";
    }
};
}
int main(int argc,char** argv){
    if(argc!=3||_isatty(_fileno(stdout)))return 2;
    _setmode(_fileno(stdout),_O_BINARY);
    CoInitializeEx(nullptr,COINIT_MULTITHREADED);
    HWND win=CreateWindowExW(0,L"STATIC",L"Tideforge capture",WS_POPUP,0,0,width,height,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
    int rc=0;
    try{
        auto shot=std::make_unique<Capture>(win,argv[2]);
        std::string_view mode=argv[1];
        if(mode!="heroes"&&mode!="heroes-preview")shot->app.enemy=Faction::Seawall;
        if(mode=="north"||mode=="north-preview")shot->runNorth(mode=="north-preview");
        else if(mode=="campaign"||mode=="campaign-preview")shot->runCampaign(mode=="campaign-preview");
        else if(mode=="industry"||mode=="industry-preview")shot->runIndustry(mode=="industry-preview");
        else if(mode=="protocols"||mode=="protocols-preview")shot->runProtocols(mode=="protocols-preview");
        else if(mode=="doctrine"||mode=="doctrine-preview")shot->runDoctrine(mode=="doctrine-preview");
        else if(mode=="coast"||mode=="coast-preview")shot->runCoast(mode=="coast-preview");
        else if(mode=="commands"||mode=="commands-preview")shot->runCommands(mode=="commands-preview");
        else if(mode=="impossible"||mode=="impossible-preview")shot->runOpponent(mode=="impossible-preview");
        else if(mode=="heroes"||mode=="heroes-preview")shot->runHeroes(mode=="heroes-preview");
        else if(mode=="infantry"||mode=="platoon-preview")shot->runInfantry(mode=="platoon-preview");
        else if(mode=="drill"||mode=="match"||mode=="drill-preview"||mode=="match-preview"){
            shot->preview=mode.ends_with("-preview");
            if(shot->preview){
                shot->previewDir=std::filesystem::path("qa")/std::string(mode);
                std::filesystem::create_directories(shot->previewDir);
            }
            if(mode.starts_with("drill"))shot->runDrill();else shot->runMatch();
        }
        else if(mode=="joint"||mode=="preview")shot->runFront(mode=="preview");
        else if(mode=="arsenal"||mode=="scout")shot->runArsenal(mode=="scout");
        else throw std::runtime_error("Unknown recording mode");
        std::cerr<<shot->frames<<" frames exported.\n";
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';rc=1;}
    DestroyWindow(win);CoUninitialize();return rc;
}
