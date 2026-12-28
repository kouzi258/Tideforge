// Included inside App::demo so this follows the normal SDL input paths.
// The live renderer captures each step for manual layout checks.
largeMap=true;mist=false;
save("01-harbour");
press(SDLK_F8);
auto& g=sim();
expect(g.coast&&g.arena.large&&production==4,"F8 did not start coastal defence");
g.difficulty=-1;
advance(.25f);move({-1,-1});
save("02-defence");
press(SDLK_B);expect(production==0,"building tab");
render();
for(auto k:defenses)expect(std::none_of(buttons.begin(),buttons.end(),[&](const auto& b){
    return b.op==Op::Buy&&b.a==ix(k);
}),"defence project on economy tab");
key(SDLK_LSHIFT,true,false);press(SDLK_B);key(SDLK_LSHIFT,false,false);
expect(production==4,"shift+B defence tab");
render();
for(auto k:defenses)expect(std::any_of(buttons.begin(),buttons.end(),[&](const auto& b){
    return b.op==Op::Buy&&b.a==ix(k);
}),"missing defence card");
auto* hq=g.first(0,K::Base);
auto locate=[&](P p,float zoom){setView(p,zoom);move({-1,-1});render();};
auto focus=[&](Entity& e,float zoom){
    locate(e.p,zoom);touch(view.project(e.p,e.altitude+e.spec().height*.4f));
    expect(current()&&current()->id==e.id,"coast selection");
};
focus(*hq,20);
int cash=g.sides[0].cash,existing=g.count(0,K::Wall);
buy(K::Wall);advance(1.2f);buy(K::Wall);
expect(mode==Mode::Site&&placement==K::Wall,"no wall cursor");
P origin=World::invalid,delta{8,0};
for(int z=-12;z<=19&&origin==World::invalid;z++)for(int x=-12;x<=18;x++){
    P p=hq->p+P{float(x),float(z)};
    auto plan=g.wallPlan(p,p+delta);
    if(std::all_of(plan.begin(),plan.end(),[&](P q){return !g.offshore(q)&&g.site(0,K::Wall,q).empty();})){
        origin=p;break;
    }
}
expect(origin!=World::invalid,"no wall row available");
locate(origin+delta*.5f,26);
move(view.project(origin));click(SDL_BUTTON_LEFT,false);
move(view.project(origin+delta));expect(drag==Drag::Wall,"no drag preview");
save("03-wall-preview");release(SDL_BUTTON_LEFT);
expect(g.count(0,K::Wall)==existing+5&&g.sides[0].cash==cash-5*rule(K::Wall).cost,"wall release or expense");
advance(1);move({-1,-1});save("04-wall");
auto& gun=*g.first(0,K::Bombard);
focus(gun,29);
P target=gun.p+P{27,4};
locate(gun.p+P{13,2},std::min(23.f,view.area.w/39.f));
key(SDLK_LCTRL,true,false);touch(view.project(target),SDL_BUTTON_RIGHT);key(SDLK_LCTRL,false,false);
expect(gun.order.type==Act::Ground&&close(gun.order.dest,target,.2f),"Ctrl+RMB ground attack");
advance(.45f);save("05-fire");
press(SDLK_X);expect(gun.order.type!=Act::Ground,"X should cease fire");
press(SDLK_F);expect(mode==Mode::Salvo,"siege skill cursor");
locate(hq->p,28);move(view.project(hq->p));save("05b-salvo");
press(SDLK_ESCAPE);expect(mode==Mode::Normal,"cancelled siege skill");
choose({g.first(0,K::Rifle)->id,gun.id});
key(SDLK_LCTRL,true,false);move(view.project(hq->p));save("05c-friendly");
key(SDLK_LCTRL,false,false);choose({gun.id});
P blind=World::invalid;
for(int j=0;j<36;j++){
    P closeTarget=gun.p+aim(j*(pi/18))*9.1f;
    if(!g.risksAllies(0,closeTarget,K::Bombard,Hit::HE)){blind=closeTarget;break;}
}
expect(blind!=World::invalid,"no clear blind-spot target");
locate(blind,22);key(SDLK_LCTRL,true,false);move(view.project(blind));save("05d-blind");
key(SDLK_LCTRL,false,false);locate(gun.p+P{13,2},std::min(23.f,view.area.w/39.f));
key(SDLK_LALT,true,false);press(SDLK_A);key(SDLK_LALT,false,false);
expect(mode==Mode::Ground,"Alt+A fire cursor");
touch(view.project(target+P{2,2}));expect(gun.order.type==Act::Ground,"fire cursor ignored");
press(SDLK_X);
auto* jet=g.first(0,K::Interceptor);
expect(jet&&jet->rounds==4,"initial interceptor load");
choose({jet->id});locate(jet->p,33);save("05e-interceptor");
auto* airport=g.first(0,K::Airfield);
focus(*airport,38);save("06-apron");
buy(K::Interceptor);buy(K::Bomber);
expect(airport->slots==hangarSlots&&airport->queue.size()==2,"slot reservation");
buy(K::Interceptor);
expect(airport->queue.size()==2,"airfield capacity not enforced");
buy(K::Gunship);
expect(airport->queue.size()==3,"helicopter should bypass slots");
save("07-reserved");
auto nearObjective=[&](auto& list)->Relay&{
    return *std::min_element(list.begin(),list.end(),[&](auto& a,auto& b){return dist(a.p,hq->p)<dist(b.p,hq->p);});
};
auto& post=*std::min_element(g.relays.begin(),g.relays.end(),[&](auto& a,auto& b){
    return a.seaborne!=b.seaborne?a.seaborne:dist(a.p,hq->p)<dist(b.p,hq->p);
});
auto& block=nearObjective(g.houses);
auto& eng=*g.first(0,K::Engineer);
focus(eng,31);locate(post.p,26);
touch(view.project(post.p,1.1f),SDL_BUTTON_RIGHT);
expect(eng.order.type==Act::Engineer&&eng.order.target==post.id,"right-click station");
auto& soldier=*g.first(0,K::Rifle);
focus(soldier,31);locate(block.p,26);
touch(view.project(block.p,1.2f),SDL_BUTTON_RIGHT);
expect(soldier.order.type==Act::Garrison&&soldier.order.target==block.id,"right-click civic garrison");
bool swim=false,working=false;
for(int n=0;n<1400&&(post.side!=0||block.side!=0);n++){
    advance(.05f);
    if(!swim&&eng.alive&&eng.seaborne){
        choose({eng.id});locate(eng.p,39);save("08-swimming");swim=true;
    }
    if(!working&&eng.work>1){
        locate(post.p,35);save("09-capture");working=true;
    }
}
expect(swim&&working&&post.side==0&&!eng.alive,"swim and occupy");
expect(block.side==0&&block.passengers.size()==1,"garrison finish");
focus(block,39);save("10-garrison");press(SDLK_F);advance(.2f);
expect(block.side<0&&soldier.alive&&!soldier.carrier,"F to evacuate");
focus(post,37);save("11-platform");
auto& mcv=*g.first(0,K::MCV);
focus(mcv,28);
P plot=g.arena.ports[0]+P{-12,0};
locate(plot,22);touch(view.project(plot),SDL_BUTTON_RIGHT);
for(int i=0;i<400&&mcv.order.type==Act::Move;++i)advance(.05f);
expect(mcv.seaborne&&close(mcv.p,plot,1.4f),"water travel");
if(!g.site(0,K::Base,mcv.p,mcv.id).empty()){
    press(SDLK_F);expect(mcv.transform==0&&mcv.kind==K::MCV,"deployed on occupied water");
}
plot=g.arena.ports[0]+P{-23,6};
expect(g.site(0,K::Base,plot,mcv.id).empty(),"no clear sea site");
locate(plot,22);touch(view.project(plot),SDL_BUTTON_RIGHT);
for(int i=0;i<280&&mcv.order.type==Act::Move;++i)advance(.05f);
expect(mcv.seaborne&&close(mcv.p,plot,1.4f),"move outside harbour");
locate(plot,41);save("12-sail");
press(SDLK_F);advance(3.8f);expect(mcv.kind==K::Base,"F deploy at sea");
locate(plot,31);save("13-wet-base");
locate(g.arena.mines[7].p,34);save("14-sea-mine");
locate(g.arena.mines[9].p,12);save("15-island");
fit();save("16-map");
press(SDLK_F10);save("17-tech");press(SDLK_ESCAPE);
press(SDLK_ESCAPE);run(Op::Menu);run(Op::Confirm);
tap(Op::Setup,0);tap(Op::SwitchMap,0);tap(Op::Coast,0);
expect(sim().coast&&!sim().arena.large,"F8 alternate map");
sim().difficulty=-1;advance(.25f);save("18-bay");

// Check the new multi-lane HUD on a normal, paid construction order.
auto& bay=sim();
auto* commandPost=bay.first(0,K::Base);
choose({commandPost->id});
auto& homeOre=bay.arena.mines[0];
locate((homeOre.p+homeOre.pad)*.5f+P{5,5},26);
buy(K::Factory);buy(K::Bastion);advance(4.f);move({-1,-1});render();
auto slotOf=[&](K k){
    int slot=commandPost->lane(k);
    expect(slot>=0&&commandPost->queue[slot].kind==k,"construction lane missing");
    int receipt=commandPost->queue[slot].receipt;
    for(auto& b:buttons)if(b.op==Op::Cancel&&b.a==commandPost->id&&b.b==receipt)return b.rect;
    throw std::runtime_error("HUD missing construction slot");
};
auto mainJob=slotOf(K::Factory),defenseJob=slotOf(K::Bastion);
expect(mainJob.right()<=defenseJob.x&&commandPost->queue[0].fraction>0&&commandPost->queue[1].fraction>0,
       "construction did not advance independently");
save("19-dual-industry");
touch(defenseJob.center(),SDL_BUTTON_RIGHT);move({-1,-1});render();
expect(commandPost->queue.size()==1&&commandPost->queue.front().kind==K::Factory,"wrong lane cancelled");
advance(6.f);
touch(slotOf(K::Factory).center());
expect(mode==Mode::Site&&placement==K::Factory,"lane did not select its finished kit");
press(SDLK_ESCAPE);
focus(*bay.first(0,K::Refinery),33);
locate((homeOre.p+homeOre.pad)*.5f+P{2,0},36);save("20-gold");
for(auto [index,name]:{std::pair{2,"21-land-supply"},std::pair{3,"22-hospital"},std::pair{5,"23-workshop"}}){
    auto& facility=bay.relays[index];
    locate(facility.p,39);touch(view.project(facility.p,facility.spec().height*.38f));move({-1,-1});
    expect(current()&&current()->id==facility.id,"wrong facility selected");
    save(name);
}
fit();save("24-services-map");
