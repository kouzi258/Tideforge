// Runs only with --check --human, from an isolated test-saves folder.
// Drive the desktop controller, not the referee action API.
static void checkHuman(App& app){
    namespace fs=std::filesystem;
    fs::create_directories("captures");
    if(app.study&&app.saveRoot.filename()!=app.study->key)throw std::runtime_error("test save directory");
    app.saveRoot=fs::current_path()/L"test-saves"/(L"duels-"+std::to_wstring(GetCurrentProcessId()))/L"Saves";
    if(app.study)app.saveRoot=app.saveRoot/L"Studies"/app.study->key;
    app.edges=false;app.liveTesting=true;
    auto expect=[](bool ok,const char* message){if(!ok)throw std::runtime_error(message);};
    auto tap=[&](Op what,int value=0){
        app.render();
        auto it=std::find_if(app.buttons.begin(),app.buttons.end(),[&](auto& b){return b.op==what&&b.a==value;});
        if(it==app.buttons.end())throw std::runtime_error(std::format("no control {}/{}",int(what),value));
        auto p=it->rect.center();
        app.move(p);app.click(SDL_BUTTON_LEFT,false);app.release(SDL_BUTTON_LEFT);
    };
    auto press=[&](SDL_Keycode code){app.key(code,true,false);app.key(code,false,false);};
    auto run=[&](Op op,int value=0){app.apply({{},op,value},false);};
    auto advance=[&](int frames){
        auto begin=app.sim().frame;
        for(int i=0;i<frames;i++)app.update(timeStep);
        expect(app.page==Page::Match&&app.sim().frame==begin+frames,"live simulation paused");
    };
    auto back=[&](){run(Op::Menu);run(Op::Confirm);expect(app.page==Page::Menu&&!app.duel,"close live match");};
    auto verify=[&](const fs::path& path,int frame){
        arena::Playback playback(path);while(playback.tick()){}
        expect(playback.finished()&&playback.game().frame==frame,"desktop replay mismatch");
        expect(playback.label(0)==L"玩家"&&playback.label(1)==arena::rivalTitle(app.rivalMode,app.difficulty),"wrong live labels");
        return replaySignature(playback.game());
    };
    if(app.study){
        expect(app.rivalMode==arena::Rival::Helm&&app.playerFolder().filename()==app.study->key,"study path");
        expect(app.rivalName(app.rivalMode,app.difficulty)==app.study->title,"study label");
        tap(Op::ChooseDifficulty);app.move({3,3});app.capture("captures/study-opponent.png");
        tap(Op::Level,1);
        expect(app.playerFolder().filename()==L"Other","alternate difficulty isolated");
        tap(Op::ChooseDifficulty);tap(Op::Level,9);tap(Op::Setup);tap(Op::Begin);
        expect(app.duel&&app.duel->hasBot()&&app.duel->recording(),"study script launch");
        expect(app.sim().sides[0].cash==app.startFunds&&app.sim().sides[1].cash==app.startFunds,"study funds");
        press(SDLK_F);advance(631);
        expect(app.duel->botDecisions()==316&&app.duel->path().parent_path()==app.playerFolder(),"study clock or replay");
        app.capture("captures/study-battle.png");
        run(Op::Pause);tap(Op::SaveList);tap(Op::ChooseSlot,0);
        expect(!app.slotProblem&&app.slotPath(0).parent_path()==app.saveRoot,"study checkpoint");
        app.dialog(Overlay::None);advance(40);
        auto first=app.duel->path();auto sig=replaySignature(app.sim());back();
        expect(verify(first,671)==sig,"study replay");
        tap(Op::LoadList);tap(Op::ChooseSlot,0);
        expect(app.duel&&app.duel->hasBot()&&app.sim().frame==631,"study restore");
        advance(40);auto second=app.duel->path();back();
        expect(first!=second&&verify(second,671)==sig,"study continuation");
        return;
    }
    tap(Op::ChooseDifficulty);app.move({3,3});app.capture("captures/opponents.png");
    std::vector<int> choices;
    for(auto& b:app.buttons)if(b.op==Op::Level)choices.push_back(b.a);
    expect(choices==std::vector<int>({0,1,2,3,9}),"exactly five playable rivals");
    for(int i=0;i<4;++i){
        tap(Op::Level,i);
        expect(app.rivalMode==arena::Rival::Native&&app.difficulty==i,"difficulty id");
        tap(Op::ChooseDifficulty);
    }
    press(SDLK_DOWN);press(SDLK_RETURN);
    expect(app.rivalMode==arena::Rival::Helm,"last row maps to Helm");
    tap(Op::ChooseDifficulty);press(SDLK_DOWN);press(SDLK_RETURN);
    expect(app.rivalMode==arena::Rival::Native&&app.difficulty==0,"wrap down from Helm");
    tap(Op::ChooseDifficulty);press(SDLK_UP);press(SDLK_RETURN);
    expect(app.rivalMode==arena::Rival::Helm,"wrap up to Helm");
    // Legacy opponents are still available to CLI callers and saves.
    run(Op::Level,5);expect(app.rivalMode==arena::Rival::Breaker,"legacy policy");
    app.move({3,3});app.capture("captures/player-menu.png");tap(Op::Setup);
    tap(Op::ToggleRecord);expect(!app.autoRecord,"record off");tap(Op::ToggleRecord);
    tap(Op::SwitchMap,0);app.move({3,3});app.capture("captures/player-setup.png");
    tap(Op::Begin);expect(app.duel&&app.duel->hasBot()&&app.duel->recording(),"real script launch");
    press(SDLK_F);advance(110);
    expect(app.sim().first(1,K::Base)&&app.sim().first(0,K::Base),"both yards");
    app.choose({app.sim().first(0,K::Base)->id});
    press(SDLK_DELETE);expect(app.sim().first(0,K::Base)&&app.mode==Mode::Sell,"must explicitly target sale");
    app.move(app.view.project(app.sim().first(0,K::Base)->p));app.capture("captures/sell.png");
    press(SDLK_ESCAPE);expect(app.mode==Mode::Normal,"cancel sale");
    advance(70);run(Op::Pause);app.capture("captures/record.png");
    int frame=app.sim().frame;app.update(.05f);expect(frame==app.sim().frame,"pause");
    tap(Op::SaveList);tap(Op::ChooseSlot,0);expect(!app.slotProblem,"save checkpoint");
    app.dialog(Overlay::None);advance(15);
    auto file=app.duel->path();auto sig=replaySignature(app.sim());back();
    expect(verify(file,frame+15)==sig,"desktop state diverged");
    press(SDLK_L);expect(app.watchRequested&&app.watchLog==file,"latest shortcut");
    app.watchRequested=false;app.watchLog.clear();
    tap(Op::LoadList);tap(Op::ChooseSlot,0);
    expect(app.duel&&app.duel->hasBot()&&app.duel->recording()&&app.sim().frame==frame,"load live match");
    advance(21);
    app.choose({app.sim().first(0,K::Base)->id});
    tap(Op::Sell);
    app.move(app.view.project(app.sim().first(0,K::Base)->p));
    app.click(SDL_BUTTON_LEFT,false);app.release(SDL_BUTTON_LEFT);
    app.update(timeStep);
    expect(app.sim().winner==1&&app.overlay==Overlay::End,"last sale must lose");
    app.move({3,3});app.capture("captures/record-finish.png");
    auto branch=app.duel->path();expect(file!=branch,"overwrote original replay");
    tap(Op::WatchPlayer,1);
    expect(app.watchRequested&&app.watchLog==branch,"watch end");
    app.watchRequested=false;app.watchLog.clear();
    verify(branch,frame+22);verify(file,frame+15);
    run(Op::Level,8);
    expect(app.rivalMode==arena::Rival::Phoenix,"select new opponent");
    tap(Op::Setup);tap(Op::Begin);press(SDLK_F);advance(83);
    expect(app.duel&&app.duel->hasBot()&&app.duel->botDecisions()==42,"desktop emergency clock");
    auto rapid=app.duel->path();back();verify(rapid,83);
    tap(Op::ChooseDifficulty);tap(Op::Level,9);
    expect(app.rivalMode==arena::Rival::Helm,"select Helm");
    tap(Op::Setup);tap(Op::SetFunds,-500);
    expect(app.startFunds==4000,"lower bound");
    for(auto k:{SDLK_5,SDLK_1,SDLK_0,SDLK_0,SDLK_0,SDLK_RETURN})press(k);
    expect(app.startFunds==50000,"upper bound");
    tap(Op::SetFunds,-500);press(SDLK_9);press(SDLK_ESCAPE);
    expect(!app.editingFunds&&app.startFunds==49500,"cancel cash edit");
    tap(Op::SetFunds);
    for(auto k:{SDLK_1,SDLK_9,SDLK_3,SDLK_4,SDLK_BACKSPACE,SDLK_5,SDLK_0,SDLK_RETURN})press(k);
    expect(app.startFunds==19350,"exact opening cash");
    app.move({3,3});app.capture("captures/helm-setup.png");
    tap(Op::Begin);
    expect(app.sim().sides[0].cash==19350&&app.sim().sides[1].cash==19350,"symmetric opening");
    press(SDLK_F);advance(87);
    expect(app.duel&&app.duel->hasBot()&&app.duel->botDecisions()==44,"Helm clock");
    auto helmlog=app.duel->path();back();verify(helmlog,87);
    run(Op::Level,4);press(SDLK_V);
    expect(app.sim().blitz&&app.sim().noExhibition&&app.duel&&!app.duel->hasBot(),"full vs blitz");
    run(Op::ToggleSupply);advance(65);
    auto unlimited=app.duel->path();back();verify(unlimited,65);
    // Characteristic opening variants also have to restore their initial state.
    for(Op op:{Op::ProtocolSkirmish,Op::Coast,Op::Arsenal,Op::Front,Op::Heroes,Op::Infantry}){
        run(op);expect(app.duel&&app.duel->recording(),"alternate start");
        if(app.popup())app.dialog(Overlay::None);
        if(!app.sim().started)app.sim().begin();
        advance(45);auto log=app.duel->path();back();verify(log,45);
    }
    // Native rotations are sampled at game creation only. An action issued
    // with a permanent HUD tool must survive both resume and exact replay.
    run(Op::Level,2);
    int previousPlan=0;
    for(int draw=0;draw<2;draw++){
        app.start();
        auto& battle=app.sim();
        expect(battle.nativePlan>0&&battle.nativePlan!=previousPlan,"native rematch reused opening");
        previousPlan=battle.nativePlan;
        press(SDLK_F);advance(80);
        auto* hq=battle.first(0,K::Base);expect(hq&&hq->ready(),"deploy in HUD check");
        auto hqAt=hq->p;
        tap(Op::BuildTab);tap(Op::Buy,ix(K::Plant));advance(140);
        tap(Op::Buy,ix(K::Plant));
        P position=World::invalid;
        for(float z:{7.f,-7.f,12.f,-12.f})for(float x:{-9.f,9.f,0.f}){
            P pt=snapped(hqAt+P{x,z});
            if(battle.site(0,K::Plant,pt).empty())position=pt;
        }
        expect(position!=World::invalid,"power site unavailable");
        app.setView(position,25);
        auto tapSite=[&](){
            app.render();app.move(app.view.project(position));app.click(SDL_BUTTON_LEFT,false);app.release(SDL_BUTTON_LEFT);
        };
        tapSite();advance(30);
        expect(battle.built(0,K::Plant),"power not ready");
        if(draw==0){
            run(Op::Pause);tap(Op::SaveList);tap(Op::ChooseSlot,1);
            expect(!app.slotProblem,"save native checkpoint");app.dialog(Overlay::None);
        }
        app.choose({});tap(Op::Sell);tapSite();
        expect(!battle.count(0,K::Plant)&&app.mode==Mode::Normal,"tool did not sell");
        advance(12);auto record=app.duel->path();auto check=replaySignature(battle);back();
        expect(verify(record,262)==check,"native rotation / HUD action replay");
        if(draw==0){
            tap(Op::LoadList);tap(Op::ChooseSlot,1);
            expect(app.duel&&app.sim().frame==250&&app.sim().nativePlan==previousPlan,"native plan changed on load");
            app.choose({});app.setView(position,25);tap(Op::Sell);tapSite();advance(12);
            auto resumed=app.duel->path();
            expect(resumed!=record&&replaySignature(app.sim())==check,"restored native sell diverged");
            back();expect(verify(resumed,262)==check,"resumed native HUD action replay");
        }
    }
    // Synthetic visibility fixture for the shader and right-click controls.
    // No journal is attached and no practice game is exported.
    app.liveTesting=false;app.rivalMode=arena::Rival::Native;app.difficulty=1;
    app.start();auto& g=app.sim();
    P site{-4,-2};
    auto gun=g.spawn(0,K::Bombard,site+P{-21,1});
    auto tank=g.spawn(0,K::Tank,site+P{-21,5});
    Id factory=g.spawn(1,K::Factory,site);
    g.spawn(1,K::Plant,site+P{7,-5});
    g.spawn(1,K::Turret,site+P{7,5});
    auto scout=g.spawn(0,K::Scout,site+P{-3,0});g.refresh();g.visibility();
    g.find(scout)->alive=false;g.refresh();g.visibility();
    expect(g.silhouette(0,site),"fog observation failed");
    app.choose({gun,tank});app.setView(site+P{-8,0},26);
    app.move(app.view.project(site));app.capture("captures/memory.png");
    app.click(SDL_BUTTON_RIGHT,false);app.release(SDL_BUTTON_RIGHT);
    expect(g.find(gun)->order.memory==factory&&g.find(tank)->order.type==Act::Idle,"mixed ghost click");
    press(SDLK_X);expect(g.find(gun)->order.memory<0,"stop firing");
    back();
}
