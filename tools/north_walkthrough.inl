// Replay a real campaign through player inputs. The only edits to the
// recording are camera framing, cuts in the sailing time and explanatory titles.
void runNorth(bool proof){
    using M=NorthMission;
    using Stage=NorthStage;
    preview=proof;previewDir="qa/north";
    if(preview)std::filesystem::create_directories(previewDir);
    app.autoRecord=false;app.edges=false;app.focused=true;app.masterSfx=.43f;
    app.quiet=true;app.masterMusic=0;mixer.musicLevel=0;
    app.northLevel=2;app.chapterIndex=int(Chapter::North);app.campaignHub();
    app.move({-1,-1});
    auto ensure=[](bool ok,const char* why){if(!ok)throw std::runtime_error(why);};
    auto imageFrame=[&](float fade=1.f){app.update(1.f/fps);frame(fade);};
    auto clip=[&](int seconds){
        for(int j=0;j<seconds*fps;++j)imageFrame(bound(std::min(j+1,seconds*fps-j)/8.f,0.f,1.f));
    };
    auto text=[&](const wchar_t* part=L"",const wchar_t* action=L"",const wchar_t* hint=L""){
        chapter=part;headline=action;caption=hint;
        app.move({-1,-1});
    };
    clip(4);
    app.startCampaign(Chapter::North);
    auto& g=app.sim();auto& c=*app.campaign;auto& m=*c.north;
    auto camera=[&](P p,float zoom){app.northTrack=false;app.setView(p,zoom);};
    auto until=[&](int tick){
        for(int limit=(tick-g.frame)*4+5;g.frame<tick&&g.winner<0&&limit-->0;)imageFrame();
        ensure(g.frame>=tick||g.winner>=0,"video clock stalled");
    };
    auto cut=[&](int tick){
        for(int limit=(tick-g.frame)*2+4;g.frame<tick&&g.winner<0&&limit-->0;)app.update(timeStep);
        ensure(g.frame>=tick||g.winner>=0,"cut stalled");
    };
    auto select=[&](int n){
        auto group=m.team(g,n);
        ensure(!group.empty(),"missing unit group");
        app.choose(group);
    };
    auto go=[&](P p,Act action){
        ensure(app.pointerCommand(p,0,action),"invalid player order");
    };
    auto salvo=[&](P target){
        select(3);app.ability();
        ensure(app.mode==Mode::Salvo,"carrier not ready");
        app.issueTarget(target,0);
        ensure(app.current()->order.type==Act::Salvo,"carrier out of range");
        app.move({-1,-1});
    };
    auto mark=[&](const char* event){
        std::cerr<<event<<" at frame "<<g.frame<<", video "<<frames/float(fps)<<" s.\n";
    };
    until(M::handover);mark("Handover");
    ensure(!c.cinematic()&&m.stage==Stage::Channel&&g.sides[0].cash==10000,"handover failed");
    text(L"01   /   护送登陆艇",L"接过指挥",L"蓝色部队归你指挥。绿色友军共享视野，独立作战。");
    app.northOrder();until(M::handover+87);
    cut(M::handover+13*20);
    text(L"01   /   护送登陆艇",L"礁群伏击",L"北港守军也在侧岛设伏。按 A 攻击移动，边走边还击。");
    until(M::handover+22*20);
    cut(M::handover+42*20);
    text(L"01   /   护送登陆艇",L"穿过火网",L"护航舰守住航道。两艘登陆艇里有四名工程师和十二名步兵。");
    until(M::handover+49*20);
    cut(M::handover+65*20);
    text(L"01   /   护送登陆艇",L"中岛战况",L"中岛双方的增援不消耗资金，各有八条矿线持续运转。");
    auto saved=app.view;camera(M::front,17);
    until(M::handover+70*20);
    app.view=saved;app.northTrack=true;
    cut(M::handover+93*20);
    text(L"02   /   抢滩登陆",L"进入北湾",L"按 2 选中登陆艇，按 F 后点东滩。航母向西靠近北港。");
    for(int i=0;m.stage==Stage::Channel&&i<fps*20;++i)imageFrame();
    ensure(m.stage==Stage::Beach,"convoy did not reach northern bay");mark("Entering bay");
    const int inlet=g.frame;
    app.northOrder();until(inlet+64);
    text(L"03   /   夺回北港",L"航母掩护",L"按 3 选航母。守军集结在维修站旁，按 F 点橙圈压制。");
    select(3);
    for(int i=0;i<fps*12&&dist(app.current()->p,M::assembly)>39;++i){
        app.move(app.view.project(M::assembly));imageFrame();
    }
    salvo(M::assembly);mark("Cover");
    for(int i=0;i<fps*10&&!m.landingAt;++i)imageFrame();
    ensure(m.landingAt,"landing failed");
    camera({-3,-131},23);
    until(m.landingAt+150);
    text(L"03   /   夺回北港",L"清理守军",L"按 7 选步兵，向指挥部南侧攻击移动。先让工程师留在岸边。");
    camera({13,-122},21);
    select(7);go({7,-132},Act::Advance);until(inlet+210);
    select(3);go({8,-104},Act::Move);select(7);
    until(m.landingAt+299);
    camera({6,-134},24);
    text(L"03   /   夺回北港",L"接管设施",L"按 6 选工程师，右键指挥部。到达后需要四秒完成接管。");
    select(6);ensure(app.pointerCommand(M::port,m.portHQ,Act::Move),"engineer order failed");
    for(int i=0;i<fps*21&&!m.portTakenAt;++i)imageFrame();
    ensure(m.portTakenAt,"recapture failed");mark("Port reclaimed");
    text(L"03   /   夺回北港",L"恢复采矿",L"北港矿车已经复工。初始军费 10,000，生产线和友军分开结算。");
    camera({-5,-146},17.5f);until(g.frame+52);
    text();app.dialog(Overlay::Tech);clip(4);app.dialog(Overlay::None);
    mark("Power phase");
    app.northOrder();
    cut(g.frame+94);
    text(L"04   /   切断电力",L"袭击油库",L"按 F 让舰载无人机攻击燃油桶。爆炸会波及附近的发电站。");
    camera(M::power+P{0,-6},22);
    until(g.frame+66);
    for(int i=0;i<fps*20&&app.current()->cooldown>0;++i)imageFrame();
    ensure(!m.blackOut&&c.burned(g)==0,"automatic fire spoiled the fuel lesson");
    salvo(M::fuel);
    for(int i=0;i<fps*12&&!m.blackOut;++i)imageFrame();
    ensure(m.blackOut&&m.stage==Stage::Pincer,"power grid survived");mark("Power cut");
    const int lightsOut=g.frame;
    until(lightsOut+45);
    text(L"05   /   南北夹击",L"开辟空桥",L"按 Alt + V，在废墟空投。断电后，机动防空仍会威胁航线。");
    app.northOrder();app.callFlight();app.move(app.view.project(M::power));
    until(g.frame+35);
    for(int trip=0;trip<2;++trip){
        if(trip){app.northOrder();app.callFlight();}
        app.issueTarget(M::power,0);app.move({-1,-1});
        ensure(c.available==1-trip,"airlift not dispatched");
        int launchTick=g.frame;
        if(!trip){
            cut(launchTick+53);
            camera({-13,-61},22);
            until(launchTick+164);
            text(L"05   /   南北夹击",L"北线突击",L"按 8 选中落地部队。沿公路向南，直取岚翼指挥部。");
            camera({-6,-44},17.5f);
            until(launchTick+220);
        }else cut(launchTick+220);
        ensure(c.landed[0]>=6*(trip+1),"airlift intercepted");
        select(8);go(g.arena.bases[1],Act::Advance);
        if(!trip)until(launchTick+300);
    }
    text(L"05   /   南北夹击",L"合围",L"海堤友军从正面推进。与北线空降部队一起摧毁敌方指挥部。");
    camera({-6,-28},21);
    until(g.frame+195);
    // Locate the final exchange on a copy, then record the last 13 seconds
    // of the same battle. No health thresholds or assumed finishing times.
    auto rehearsal=std::make_unique<Game>(g);
    auto script=c;
    for(int i=0;i<3600&&rehearsal->winner<0;++i){
        rehearsal->tick();script.step(*rehearsal);rehearsal->sounds.clear();
    }
    ensure(rehearsal->winner==0,"assault did not finish");
    int finish=rehearsal->frame;
    cut(finish-13*20);
    camera(g.arena.bases[1],21);
    until(finish);
    ensure(g.frame==finish,"final exchange diverged from the recording clock");
    ensure(g.winner==0,"pincer failed");
    mark("Victory");
    text();
    for(int j=0;j<4*fps;++j)imageFrame(std::min(1.f,(4*fps-j)/18.f));
}
