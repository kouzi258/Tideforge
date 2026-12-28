// Exercise the production renderer, event routing and simulation together.
// Test scenes credit points explicitly. Progression itself is tested in protocols.cpp.
using D=ProtocolId;
{
    tap(Op::Setup,0);save("00-setup");
    press(SDLK_P);
    expect(page==Page::Match&&overlay==Overlay::Protocols,"P should open a paused, full-point joint skirmish");
    expect(sim().joint&&sim().protocols[0].points()==5&&sim().protocols[1].points()==5,"preset symmetry");
    BookMark b;b.fullProtocols=true;
    auto copy=unpackSave(packSave(sim(),b));
    expect(copy.game&&copy.book.fullProtocols&&!copy.book.largeRadar,"saved protocol skirmish flag");
    auto initial=sim().frame;advance(.75f);
    expect(sim().frame==initial,"protocol page must freeze battle");
    tap(Op::ProtocolPick,3);press(SDLK_RETURN);press(SDLK_RETURN);
    press(SDLK_F9);
    const auto unitSelection=selected;
    key(SDLK_LALT,true,false);press(SDLK_E);key(SDLK_LALT,false,false);
    expect(mode==Mode::Protocol&&supportId==D::Survey,"Alt E survey");
    touch(miniPoint(sim().arena.bases[1]));
    expect(selected==unitSelection&&sim().protocols[0].casts==1&&mode==Mode::Normal,"direct minimap dispatch preserves selection");
    press(SDLK_SPACE);run(Op::Restart);run(Op::Confirm);
    expect(popup()&&sim().protocols[0].points()==5&&!sim().protocols[0].learned,"restart keeps full-point setup");
    press(SDLK_ESCAPE);run(Op::Menu);run(Op::Confirm);
    tap(Op::Setup,0);tap(Op::ProtocolSkirmish,0);
    expect(popup()&&fullProtocols&&sim().protocols[0].points()==5,"quick start button");
    press(SDLK_ESCAPE);run(Op::Menu);run(Op::Confirm);
    tap(Op::Setup,0);tap(Op::Begin,0);
    expect(sim().protocols[0].points()==1&&sim().protocols[1].points()==1&&!popup(),"normal skirmish leaked practice credits");
}
mist=false;difficulty=-1;largeMap=true;edges=false;
auto setProtocolScenario=[&](Faction faction){
    player=faction;enemy=rival(faction);start(false,true,true);sim().begin();
    sim().protocols[0].merit=protocolThresholds.back();
    choose({sim().first(0,K::Base)->id});production=0;
    sim().messages.clear();
    move({-15,-15});
};
auto reserve=[&](std::initializer_list<D> ids){
    for(D id:ids)expect(sim().learnProtocol(0,id),"test protocol research failed");
    sim().messages.clear();
};
auto aimSupport=[&](D id,P target){
    render();tap(Op::ProtocolAim,int(id));
    expect(mode==Mode::Protocol&&supportId==id,"support aim");
    move(view.project(target));render();
};
auto cast=[&](D id,P target){
    aimSupport(id,target);
    touch(mouse);move({-15,-15});expect(mode==Mode::Normal,"support cast");
};
setProtocolScenario(Faction::Seawall);advance(.15f);save("01-seawall");
tap(Op::Protocols,0);
tap(Op::ProtocolPick,3);press(SDLK_RETURN);
tap(Op::ProtocolPick,4);save("02-seawall-tree");
tap(Op::ProtocolLearn,0);tap(Op::ProtocolPick,0);press(SDLK_RETURN);tap(Op::ProtocolPick,1);press(SDLK_RETURN);
tap(Op::ProtocolPick,2);press(SDLK_RETURN);
expect(!popup()&&sim().protocols[0].points()==0,"dialog should return to battle");
cast(D::Survey,sim().arena.bases[0]+P{13,-7});advance(.69f);save("03-survey");
setProtocolScenario(Faction::Gale);advance(.15f);save("04-gale");
tap(Op::Protocols,0);tap(Op::ProtocolPick,0);press(SDLK_RETURN);press(SDLK_RETURN);
tap(Op::ProtocolPick,3);press(SDLK_RETURN);tap(Op::ProtocolPick,4);save("05-gale-tree");
press(SDLK_RETURN);tap(Op::ProtocolPick,2);press(SDLK_RETURN);
press(SDLK_L);save("06-gale-map");press(SDLK_L);
const P frontLine{-85,5};
auto battle=[&](Faction f){
    player=f;enemy=rival(f);largeMap=true;
    start(false,true);sim().difficulty=-1;sim().begin();
    auto& b=sim();Group line;
    b.protocols[0].merit=protocolThresholds.back();
    auto add=[&](int s,K k,float x,float z,float wait){
        auto id=b.spawn(s,k,frontLine+P{x,z});auto& u=*b.find(id);
        u.yaw=u.turret=s?pi:0.f;u.shot=wait;return id;
    };
    for(int i=0;i<4;++i){
        float z=-5.6f+3.78f*i;
        line.push_back(add(0,i%2?K::Tank:K::Siege,-6.f+.55f*(i%2),z,.18f+.37f*i));
        add(1,i==1?K::Siege:K::Tank,6.f+.66f*(i%2),z,.42f+.22f*i);
        for(int s:{0,1})add(s,i%2?K::Rifle:K::Rocket,s?4.2f:-4.f,z+1.3f,.26f+.44f*i);
    }
    add(0,K::Gun,-10.5f,-3.5f,.49f);add(1,K::Gun,10,-4.2f,1.07f);
    add(1,K::Barrage,11,4.1f,.36f);
    b.refresh();b.visibility();choose(line);production=1;view.elevation=.83f;
    setView(frontLine+P{0,1.34f},std::min(view.area.w/37.f,view.area.h/26.f));
    b.give(line,{Act::Advance,frontLine+P{6,0}});
    move({-15,-15});
};
battle(Faction::Seawall);
reserve({D::Hull,D::Dome,D::EMP,D::Recovery,D::Swarm});
advance(.25f);save("07-contact");
cast(D::Dome,frontLine+P{-4,0});advance(.4f);save("08-dome");
cast(D::EMP,frontLine+P{7,0});advance(.75f);save("09-emp-warning");
advance(1.25f);save("10-emp");
cast(D::Swarm,frontLine+P{-4,0});advance(.55f);save("11-swarm");
battle(Faction::Gale);
reserve({D::Pursuit,D::Frenzy,D::Drop,D::Racks,D::Flare});
advance(.3f);cast(D::Frenzy,frontLine+P{-4,0});cast(D::Drop,frontLine+P{9,0});
advance(1.5f);save("12-drop");advance(1.4f);save("13-landed");
battle(Faction::Gale);
reserve({D::Racks,D::Flare,D::Run,D::Bounty,D::Mines});
advance(.4f);aimSupport(D::Run,frontLine+P{4,0});save("14-corridor");
touch(mouse);move({-15,-15});expect(mode==Mode::Normal,"run cast");
advance(2.1f);save("15-flyover");advance(.9f);save("16-impacts");
cast(D::Mines,frontLine+P{0,4});advance(.65f);save("17-mines");
// Exercise the command panel with real kill credit, a power shortfall and
// reserved population. These scenes use the same UI and damage path as play.
battle(Faction::Seawall);
{
    auto& g=sim();
    auto local=[&](int side,K kind)->Entity&{
        for(auto& e:g.entities)if(e.ready()&&e.side==side&&e.kind==kind&&close(e.p,frontLine,16))return e;
        throw std::runtime_error("missing test combatant");
    };
    auto& gunner=local(0,K::Rocket);
    auto& first=local(1,K::Tank);
    first.hp=1;g.hit(first.id,gunner.id,0,Hit::Rocket,102);
    choose({gunner.id});press(SDLK_I);advance(.35f);
    expect(gunner.killValue==870&&gunner.stars()==1,"rank panel credit");
    move({-1,-1});save("18-rank");
    // Hover the actual portrait at the lower right. The archive button in
    // the header opens the same page but does not show individual credit.
    render();
    auto portrait=std::find_if(buttons.begin(),buttons.end(),[&](const auto& b){
        return b.op==Op::Archive&&b.rect.y>h()*.65f&&b.rect.x>w()-338;
    });
    expect(portrait!=buttons.end(),"portrait missing from lower right");
    move(portrait->rect.center());render();
    expect(hint.find(L"870")!=std::wstring::npos,"portrait rank ledger");
    save("19-rank-tip");
    auto& second=local(1,K::Tank);
    second.hp=1;g.hit(second.id,gunner.id,0,Hit::Rocket,102);
    expect(gunner.stars()==3,"multi-rank promotion");
    move({-1,-1});save("20-rank-cap");
    g.sides[0].cash=987654321;
    g.spawn(0,K::Citadel,g.arena.bases[0]+P{9,3});
    g.refresh();
    expect(!g.sides[0].online()&&g.train(0,K::Rifle),"economy HUD fixture");
    const float resourcesY=miniMap().bottom()+70;
    move({w()-166,resourcesY});render();expect(hint.find(L"电力缺口")!=std::wstring::npos,"power deficit absent");
    save("21-power");
    move({w()-269,resourcesY});render();expect(hint.find(L"987,654,201")!=std::wstring::npos,"cost not deducted");
    move({w()-68,resourcesY});render();expect(hint.find(L"已预留  1")!=std::wstring::npos,"reserved population absent");
    save("22-reservations");
}
std::ofstream(base/"protocols.log")<<"Both factions, branch traversal, dispatch, radar, 3D field effects and landing OK\n";
