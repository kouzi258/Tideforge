// Inside App::demo. Use the normal event handlers and screen projections.
largeMap=true;mist=true;
auto mainScreen=[&]{
    render();
    expect(page==Page::Menu&&front==FrontPanel::Root&&!popup(),"missing home");
    expect(buttons.size()==std::size(mainActions)+3,"expected primary options and all three player controls on home screen");
    for(auto needed:{Op::Tutorial,Op::Online,Op::MissionHub,Op::ChooseDifficulty,Op::Setup,Op::LoadList,Op::OpenReplay,Op::Exit,Op::WatchPlayer,Op::PlayerReview,Op::PlayerFolder})
        expect(std::any_of(buttons.begin(),buttons.end(),[&](auto& b){return b.op==needed;}),"missing menu button");
};
auto backHome=[&]{
    if(!popup())tap(Op::Pause,0);
    tap(Op::Menu,0);tap(Op::Confirm,0);mainScreen();
};
auto focusUnit=[&](Entity& u){
    setView(u.p,26);move({-1,-1});render();touch(view.project(u.p,u.altitude+u.spec().height*.35f));
    expect(current()&&current()->id==u.id,"unit selection");
    move({-1,-1});
};
mainScreen();save("01-menu");
tap(Op::OpenReplay,0);expect(watchRequested&&watchLog==L":open","open replay from root");
watchRequested=false;watchLog.clear();press(SDLK_DOWN);press(SDLK_DOWN);press(SDLK_RETURN);
expect(watchRequested&&watchLog==L":open","keyboard replay selection");
watchRequested=false;watchLog.clear();menuCursor=1;
SDL_Event fileDrop{};fileDrop.type=SDL_EVENT_DROP_FILE;fileDrop.drop.data="test.jsonl";event(fileDrop);
expect(watchRequested&&watchLog==L"test.jsonl","drop world journal on root");
watchRequested=false;watchLog.clear();tap(Op::ChooseDifficulty,0);save("02-level");
tap(Op::Level,2);expect(difficulty==2,"difficulty choice");mainScreen();
tap(Op::Setup,0);save("03-setup");
tap(Op::SetFaction,0);tap(Op::SetFaction,1);
expect(player==Faction::Gale&&enemy==Faction::Seawall,"faction swap");save("04-gale");
tap(Op::SetFaction,0);tap(Op::SetFaction,1);tap(Op::Begin,0);
expect(page==Page::Match&&sim().arena.large&&sim().difficulty==2,"match launch");
save("05-start");
press(SDLK_F);advance(3.75f);buy(K::Plant);advance(.8f);
auto* headquarters=sim().first(0,K::Base);expect(headquarters&&!headquarters->queue.empty(),"start plant");
auto* mainTank=sim().first(0,K::Tank);focusUnit(*mainTank);tap(Op::Activate,0);
expect(mainTank->alternate,"alternate gun button");
press(SDLK_F3);render();
expect(page==Page::Models&&model==K::Tank,"open equipment on current unit");
expect(std::any_of(buttons.begin(),buttons.end(),[](const auto& b){return b.op==Op::Manual;}),"manual shortcut");
expect(pose,"preview should open on deployed variant");
press(SDLK_F);expect(!pose,"model variant keyboard");tap(Op::Pose,0);expect(pose,"model variant button");
press(SDLK_TAB);expect(archiveFaction==Faction::Gale&&pose,"faction comparison");
press(SDLK_TAB);save("35-equipment");
press(SDLK_F3);expect(page==Page::Match&&current()&&current()->alternate,"close model");
press(SDLK_F10);expect(overlay==Overlay::Tech,"technology overlay");save("36-tech");press(SDLK_F10);
press(SDLK_F1);expect(overlay==Overlay::Help,"input guide");save("37-inputs");press(SDLK_F1);
press(SDLK_SPACE);save("06-pause");press(SDLK_F2);expect(overlay==Overlay::Save,"pause and save shortcut");
auto persist=sim().frame;
tap(Op::ChooseSlot,1);
if(overlay==Overlay::ReplaceSave)tap(Op::ConfirmWrite,0);
expect(slots[1].state==SlotState::Ready&&slots[1].frame==persist,"saving");
save("07-saved");
tap(Op::ChooseSlot,1);expect(overlay==Overlay::ReplaceSave,"overwrite guard");
save("08-confirm");tap(Op::Back,0);tap(Op::Resume,0);
advance(3);expect(sim().frame>persist,"could not resume");
P remembered=view.center;
backHome();tap(Op::LoadList,0);save("09-load");
tap(Op::ChooseSlot,1);
expect(page==Page::Match&&sim().frame==persist&&current()&&current()->alternate,"restored unit state");
expect(sim().first(0,K::Base)&&!sim().first(0,K::Base)->queue.empty()&&close(view.center,remembered,.5f),"restored queue and camera");
advance(.50f);expect(sim().frame>persist,"loaded battle did not continue");save("10-return");
backHome();

auto fixture=[&](Faction f){
    player=f;enemy=rival(f);mist=true;largeMap=true;
    start();auto& g=sim();g.entities.clear();g.difficulty=-1;
    g.spawn(0,K::Base,g.arena.bases[0]);g.spawn(1,K::Base,g.arena.bases[1]);
    g.spawn(0,K::Plant,g.arena.home(0,{-28,11}));
    g.spawn(0,K::Refinery,g.arena.home(0,{-20,12}));
    g.begin();g.refresh();g.visibility();choose({});
    move({-1,-1});speed=1;
};
P axis{140,26};
fixture(Faction::Seawall);
{
    auto& g=sim();
    auto& truck=*g.find(g.spawn(0,K::Hauler,axis+P{-6,5}));
    auto& soldier=*g.find(g.spawn(0,K::Rifle,axis+P{-5,0}));
    auto& tank=*g.find(g.spawn(0,K::Tank,axis+P{4,4}));
    auto& scout=*g.find(g.spawn(0,K::Scout,axis+P{0,-7}));
    auto& guard=*g.find(g.spawn(0,K::Siege,axis+P{1,7}));
    g.refresh();g.visibility();focusUnit(truck);press(SDLK_F);
    expect(truck.anchored&&g.first(0,K::Base)->queue.empty(),"construction relay");
    setView(axis,31);save("11-relay");press(SDLK_F);expect(!truck.anchored,"folding");press(SDLK_F);
    focusUnit(tank);press(SDLK_F);expect(tank.alternate,"weapon toggle");setView(axis,42);save("12-howitzer");
    focusUnit(soldier);press(SDLK_F);expect(mode==Mode::Salvo,"fort target");
    setView(axis,34);move(view.project(axis));save("13-fort-site");
    touch(mouse,SDL_BUTTON_RIGHT);expect(mode==Mode::Normal&&soldier.order.type==Act::Idle,"cancel targeting");
    press(SDLK_F);render();touch(view.project(axis));move({-1,-1});advance(3.55f);
    expect(g.houses.back().fieldFort&&g.houses.back().passengers.size()==1,"soldier did not enter fort");
    auto& fort=g.houses.back();focusUnit(fort);setView(axis,34);save("14-fort");
    focusUnit(guard);press(SDLK_F);advance(.72f);expect(tank.shield>0,"defensive field");setView(axis+P{0,3},31);save("15-shield");
    focusUnit(scout);press(SDLK_F);P point=axis+P{23,-7};
    setView(axis+P{11,-6},18);render();touch(view.project(point));move({-1,-1});advance(1.38f);
    expect(!g.scans.empty()&&g.visible(point),"flare");setView(point,23);save("16-flight");
    key(SDLK_LSHIFT,true,false);tap(Op::DefenseTab,5);key(SDLK_LSHIFT,false,false);
    save("17-queue");
}
fixture(Faction::Gale);
{
    auto& g=sim();
    auto& tank=*g.find(g.spawn(0,K::Tank,axis+P{-4,4}));
    auto& sapper=*g.find(g.spawn(0,K::Sapper,axis+P{-7,0}));
    auto& prey=*g.find(g.spawn(1,K::Siege,axis+P{4,0}));prey.shot=tank.shot=100;
    g.refresh();g.visibility();focusUnit(tank);press(SDLK_F);setView(axis,35);save("18-missiles");
    focusUnit(sapper);press(SDLK_F);setView(axis,32);
    move(view.project(prey.p,prey.top()*.44f));save("19-rush-target");touch(mouse);move({-1,-1});
    expect(sapper.order.type==Act::Rush,"volunteer rush");
    advance(.28f);save("20-rushing");press(SDLK_X);
    expect(!sapper.committing(),"rush abort");
    press(SDLK_F);render();touch(view.project(prey.p,prey.top()*.44f));
    expect(sapper.order.type==Act::Rush,"second rush not locked");
    for(int n=0;n<40&&sapper.alive;++n)advance(.05f);
    if(sapper.alive||prey.ratio()>=1)throw std::runtime_error("rush contact order="+std::to_string(int(sapper.order.type))+
        " gap="+std::to_string(prey.gap(sapper.p))+" damage="+std::to_string(prey.maxHealth()-prey.hp));save("21-impact");
    Id airport=g.spawn(0,K::Airfield,axis+P{-18,0});
    auto& jet=*g.find(g.spawn(0,K::Interceptor,axis+P{-9,0}));jet.home=jet.hangar=airport;
    g.refresh();g.visibility();focusUnit(jet);setView(axis,31);press(SDLK_F);
    move(view.project(prey.p));save("22-dive-target");touch(mouse);move({-1,-1});advance(.38f);
    expect(jet.order.type==Act::Dive,"jet dive");save("23-dive");
    advance(1.5f);expect(!jet.alive&&!g.find(airport)->slots,"lost aircraft kept its slot");
    auto& mortar=*g.find(g.spawn(0,K::Mortar,axis+P{-7,0}));mortar.shot=50;
    focusUnit(mortar);press(SDLK_F);setView(axis,26);render();touch(view.project(axis+P{6,0}));move({-1,-1});
    advance(1.6f);expect(!g.zones.empty(),"fire patch");save("24-fire");
}
for(auto f:{Faction::Seawall,Faction::Gale}){
    fixture(f);auto& g=sim();bool gale=f==Faction::Gale;
    for(auto k:{K::Academy,K::Lab,K::Plant,K::Plant,K::Plant,K::Plant})g.spawn(0,k,{100.f+g.entities.size()*8,-28});
    g.spawn(0,K::Scout,axis+P{-10,0});
    for(int i=-1;i<=1;i++)for(int j=-1;j<=1;j++){
        P p=axis+P{8.f*i,7.f*j};
        if(i==-1&&!j)continue;
        auto& t=*g.find(g.spawn(1,i==j?K::Factory:K::Tank,p));t.shot=99;
    }
    Id orb=g.spawn(0,K::Orbital,{122,-20}),pulse=g.spawn(0,K::Pulse,{132,-20});
    g.refresh();g.visibility();g.find(orb)->cooldown=g.find(pulse)->cooldown=0;
    setView(axis,17);
    for(auto id:{pulse,orb}){
        bool beam=id==orb;auto* gun=g.find(id);choose({id});press(SDLK_F);
        setView(axis,beam?20.f:15.f);move(view.project(axis));render();
        if(beam)save(gale?"30-storm-aim":"25-focus-aim");
        touch(mouse);move({-1,-1});expect(g.pending(id)!=nullptr,"super targeting");
        advance(warnTime(gun->kind)-.35f);
        save(gale?beam?"31-storm-approach":"32-disrupt-warn":beam?"26-focus-warn":"27-pulse-warn");
        advance(.66f);save(gale?beam?"33-storm-impact":"34-disrupt":beam?"28-focus-impact":"29-pulse");
        expect(!g.pending(id),"super timeout");
        advance(2.5f);
    }
}
std::ofstream(base/"doctrine-ok.txt")<<"menu / save / load / fort / tank / flare / strike controls passed\n";
