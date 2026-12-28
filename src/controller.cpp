#include "app.hpp"
#include <cmath>
#include <format>
namespace forge {
App::App(Renderer& output,SDL_Window* win,bool silent)
    :display(output),art(output),window(win),testing(silent){
    if(!silent)audio=std::make_unique<Audio>();
    if(testing)saveRoot=std::filesystem::current_path()/L"test-saves"/L"menu";
    else if(char* prefs=SDL_GetPrefPath("Tideforge","Tideforge")){
        saveRoot=std::filesystem::path(reinterpret_cast<const char8_t*>(prefs))/L"Saves";SDL_free(prefs);
    }
    if(silent)largeMap=false;else readControls();
    game=std::make_unique<Game>(difficulty,mist);layout();
}
void App::startProtocolSkirmish(){
    start(false,true,false,false,false,false,false,true);
    fullProtocols=true;
    auto& g=sim();
    for(auto& tree:g.protocols)tree.merit=protocolThresholds.back();
    g.messages.clear();
    choose({g.first(0,K::Base)->id});
    production=0;
    setView(g.arena.bases[0]+P{-3,0},std::min(view.area.w/65,view.area.h/46));
    dialog(Overlay::Protocols);
    launchDuel();
}
void App::resetMatchScreen(){
    northTrack=false;lastTrained=K::None;
    sites.clear();suggestedDock=World::invalid;largeRadar=false;protocolSelection=0;fullProtocols=false;
    buttons.clear();lastTeam=0;lastRecall=-1;siteReturn.reset();contactIndex=0;lastContact=-10;
    page=Page::Match;overlay=Overlay::None;priorOverlay=Overlay::None;
    front=FrontPanel::Root;menuCursor=1;cancelMode();resetInput();
    speed=1;accum=0;timeOfDay=sim().clock;markers.clear();toast.clear();toastUntil=0;
    production=0;queuePage=0;infantryTab=false;focusKind=K::None;selected.clear();
    view={};view.zoom=21;layout();home();
}
void App::start(bool training,bool combined,bool advanced,bool field,bool heroes,bool coast,bool blitz,bool protocols){
    closeDuel();lesson.reset();resetCampaign();matchError.clear();
    const auto level=training?difficulty:arena::script(rivalMode)?-1:rivalMode==arena::Rival::Full?3:difficulty;
    game=std::make_unique<Game>(level,mist,training,combined,largeMap,advanced,field,player,enemy,heroes,coast,blitz);
    editFunds();
    sim().fundOpening(startFunds);
    if(!training&&level>=0&&(!sim().joint||sim().blitz)){
        // Pick once per fresh skirmish, never while loading a save or replay.
        // A stride of three visits each approach before repeating it.
        static std::array<unsigned,4> deals{};
        static const unsigned startCard=unsigned(SDL_GetTicks()/19)%4;
        sim().nativePlan=1+int((startCard+level+3*deals[level]++)%4);
        sim().fieldScreen=level>=2&&!sim().blitz;
    }
    resetMatchScreen();choose({1});
    if(sim().blitz){
        Group lead=sim().prepareSquads();
        choose(std::move(lead));production=1;
        setView(sim().arena.home(0,{-32,6}),std::min(view.area.w/80.f,view.area.h/53.f));
    }else if(sim().coast){
        choose({sim().first(0,K::Engineer)->id});production=4;
        setView(sim().arena.home(0,{-39,10}),std::min(view.area.w/68.f,view.area.h/48.f));
    }else if(sim().heroes){
        choose({sim().first(0,K::Hero)->id});production=1;infantryTab=true;
        setView(sim().arena.home(0,{-24.3f,12.8f}),std::min({38.f,view.area.w/33.f,view.area.h/24.f}));
    }else if(sim().field){
        selectWing(1,false);infantryTab=true;
        setView(sim().arena.home(0,{-24.5f,11}),std::min({44.f,view.area.w/25.f,view.area.h/20.f}));
    }else if(sim().arsenal){
        choose({sim().first(0,K::Orbital)->id});production=0;
        view.elevation=.85f;
        setView(sim().arena.bases[0]+P{.9f,-5.8f},std::min(view.area.w/68.f,view.area.h/51.f));
    }else if(sim().joint){
        selectWing(2,false);production=2;
        setView(sim().arena.home(0,{-49,10}),std::min(view.area.w/59.f,view.area.h/42.f));
    }
    if(!protocols&&!launchDuel())return;
    sound(Cue::Ready);
}
void App::layout(){
    if(cinematic()){northCamera();return;}
    if(page==Page::Match){
        view.area={0,62,w()-338,h()-62};
        setView(view.center,view.zoom);
    }else if(page==Page::Models)view.area={0,62,w()-368,h()-62};
    else view.area={0,0,w(),h()};
}
void App::setView(P center,float zoom){
    float minZoom=std::min(view.area.w/sim().arena.spanX(),view.area.h/(sim().arena.spanZ()*std::sin(view.elevation)));
    view.zoom=bound(zoom,minZoom,std::max(50.f,minZoom*2));
    float x=std::max(0.f,sim().arena.halfX-view.area.w/(2*view.zoom)),z=std::max(0.f,sim().arena.halfZ-view.area.h/(2*view.zoom*std::sin(view.elevation)));
    view.center={bound(center.x,-x,x),bound(center.z,-z,z)};
}
void App::fit(){view.elevation=.966f;setView({},0);}
void App::home(){
    if(sim().drill){
        view.elevation=.93f;setView({-34,6},std::min(view.area.w/32.f,view.area.h/28.f));return;
    }
    if(cinematic())return;
    if(campaign&&campaign->north&&!campaign->north->portTakenAt){northPoint(0);return;}
    auto* core=sim().homeSite(0);
    if(core){view.elevation=.963f;setView(core->p+(east()?P{-4,4}:P{4,-4}),std::max(19.f,view.area.w/55.f));}
}
void App::selectWing(int branch,bool locate){
    auto wing=sim().military(0);
    std::erase_if(wing,[&](Id id){return album(sim().find(id)->kind)!=branch;});
    production=branch;infantryTab=branch==1&&sim().field;cancelMode();
    if(wing.empty()){
        auto* homeBase=sim().first(0,branch==2?K::Shipyard:branch==3?K::Airfield:K::Factory);
        if(homeBase){choose({homeBase->id});if(locate)setView(homeBase->p,22.f);}
        else message(std::wstring(L"尚无")+branchNames[branch]+L"作战单位");
        return;
    }
    choose(wing,shift);
    if(!locate)return;
    P lo{999,999},hi{-999,-999};
    for(Id id:wing){
        auto p=sim().find(id)->p;
        lo={std::min(lo.x,p.x),std::min(lo.z,p.z)};
        hi={std::max(hi.x,p.x),std::max(hi.z,p.z)};
    }
    view.elevation=.966f;
    float comfortable=std::min({26.f,view.area.w/(hi.x-lo.x+20),view.area.h/((hi.z-lo.z+22)*std::sin(view.elevation))});
    setView((lo+hi)*.5f,comfortable);
}
void App::zoom(float step){
    if(page==Page::Models){
        modelZoom=bound(modelZoom*std::exp(step*.11f),.63f,1.5f);return;
    }
    if(page!=Page::Match||popup()||cinematic())return;
    if(miniMap().contains(mouse)){
        setView(miniWorld(mouse),view.zoom*std::exp(step*.139f));return;
    }
    XY anchorPoint=battlefieldAt(mouse)?mouse:view.area.center();
    P before=view.world(anchorPoint);
    setView(view.center,view.zoom*std::exp(step*.139f));
    setView(view.center+(before-view.world(anchorPoint)),view.zoom);
}
Entity* App::current(){
    for(auto id:selected)if(auto* e=sim().find(id);e&&e->kind==focusKind&&sim().shown(*e))return e;
    for(auto id:selected)if(auto* e=sim().find(id);e&&sim().shown(*e))return e;
    return nullptr;
}
Entity* App::finished(K k){
    for(auto& e:sim().entities)if(e.alive&&e.playerOwned()&&e.kind==K::Base&&e.readyKit(k)>=0)return &e;
    return nullptr;
}
void App::cancelMode(){
    if(siteReturn){
        view.elevation=siteReturn->elevation;
        setView(siteReturn->center,siteReturn->zoom);
        siteReturn.reset();
    }
    supportId=ProtocolId::Count;wallOrigin=World::invalid;chaining=false;mode=Mode::Normal;placement=K::None;constructor=0;siteReceipt=0;drag=Drag::None;
}
void App::choose(Group list,bool add){
    cancelMode();lastTeam=0;
    auto& g=sim();
    if(g.arena.north){
        bool inspecting=list.size()==1;
        std::erase_if(list,[&](Id id){
            auto* unit=g.find(id);
            return !unit||(inspecting?unit->side==0&&!unit->mainForce():!unit->playerOwned());
        });
        if(inspecting&&list.empty()){
            message(L"海堤友军   ·   共享视野，独立指挥",1);return;
        }
    }
    if(add&&!selected.empty()&&!list.empty()){
        auto* a=current();auto* b=g.find(list.front());
        if(a&&b&&a->playerOwned()&&b->playerOwned()&&!building(a->kind)&&!building(b->kind)){
            for(Id id:list)if(std::find(selected.begin(),selected.end(),id)==selected.end())selected.push_back(id);
            list=selected;
        }
    }
    if(campaign&&list.size()>1)std::erase_if(list,[&](Id id){auto* e=g.find(id);return e&&e->courier();});
    selected=std::move(list);focusKind=K::None;
    auto* u=current();if(!u)return;
    focusKind=u->kind;
    if(selected.size()>1){
        for(auto id:selected)if(auto* e=g.find(id);e&&militaryUnit(e->kind)&&(!militaryUnit(focusKind)||rule(e->kind).cost>rule(focusKind).cost))focusKind=e->kind;
    }
    if(u->playerOwned()&&building(u->kind)){
        if(productionSite(u->kind)){
            production=u->kind==K::Shipyard?2:u->kind==K::Airfield?3:1;
            infantryTab=u->kind==K::Barracks;
        }
        if(u->kind==K::Base)production=0;
        if(tower(u->kind)||u->kind==K::Wall||superweapon(u->kind))production=4;
    }
    sound(Cue::Select,.69f);
}
void App::changeFocus(){
    if(selected.empty())return;
    for(int i=1;i<=kinds;i++){
        auto next=K((ix(focusKind)+i)%kinds);
        for(Id id:selected)if(auto* e=sim().find(id);e&&e->kind==next){focusKind=next;return;}
    }
}
void App::sound(Cue id,float level){
    if(audio)audio->play(id,0,level);
    if(recording)recording->sound(id,0,level);
}
void App::message(std::wstring s,int tone){toast=std::move(s);toastUntil=wall+2.28f;toastTone=tone;}
void App::dialog(Overlay o){
    if(o!=Overlay::None)priorOverlay=overlay;
    if(o==Overlay::Help)commandHelp=page==Page::Match&&!sim().drill;
    buttons.clear();overlay=o;cancelMode();std::fill_n(arrows,4,false);
}
void App::showcase(K k){
    missionModel=-1;
    paint=page==Page::Match&&overlay!=Overlay::Tech&&current()?std::max(0,current()->side):0;
    archiveFaction=page==Page::Match&&overlay!=Overlay::Tech&&current()?current()->faction:force(paint);
    priorPage=page;priorOverlay=overlay;overlay=Overlay::None;page=Page::Models;
    model=k;spin=building(k)?.49f:-.69f;pitch=.51f;pose=false;modelZoom=1;modelTurn=wall+2;
    if(priorPage==Page::Match&&priorOverlay!=Overlay::Tech&&current()&&current()->kind==k){
        const auto& unit=*current();
        pose=unit.anchored||unit.alternate||unit.bracedHull()||(transport(k)&&unit.occupied>0);
    }
    cancelMode();layout();
}
void App::screenMusic(){
    if(masterMusic==0){masterMusic=lastMusic;quiet=false;}
    else quiet=!quiet;
    message(quiet?L"配乐已静音":L"动态配乐已开启",quiet?0:1);
}
P edgeDirection(XY p,Rect r,float margin){
    if(!r.contains(p))return {};
    float x=p.x<r.x+margin?-1.f:p.x>=r.right()-margin?1.f:0.f;
    float z=p.y<r.y+margin?-1.f:p.y>=r.bottom()-margin?1.f:0.f;
    return unit({x,z});
}
P App::edgeMotion()const{
    if(!edges||drag!=Drag::None||popup()||!focused||page!=Page::Match)return {};
    if(!mouseOutside)return edgeDirection(mouse,{0,0,w(),h()},12.f);
    // Windowed mode: crossing the desktop gap between the game and the
    // physical display edge must not trap the cursor or leave a stale pan.
    if(!window||testing||SDL_GetKeyboardFocus()!=window)return {};
    float mx=0,my=0;
    if(SDL_GetGlobalMouseState(&mx,&my))return {};
    SDL_Rect displayBounds{};
    auto monitor=SDL_GetDisplayForWindow(window);
    if(!monitor||!SDL_GetDisplayBounds(monitor,&displayBounds))return {};
    auto [x,y,width,height]=displayBounds;
    return edgeDirection({mx,my},{float(x),float(y),float(width),float(height)},5.f);
}
void App::battleSounds(){
    auto& g=sim();
    for(auto& s:g.sounds)if(audio||recording){
        bool local=s.id==Cue::Order||s.id==Cue::Reject||s.id==Cue::Place||s.id==Cue::Credit||s.id==Cue::Ready||s.id==Cue::Siren||s.id==Cue::Charge||s.id==Cue::Beam||s.id==Cue::Shock||s.id==Cue::Rainfall||s.id==Cue::Surge;
        float dxAudio=local?0.f:(s.p.x-view.center.x)*view.zoom/view.area.w;
        float attn=local?1.f:bound(1.24f-dist(s.p,view.center)*.021f,.09f,1.f);
        float pan=bound(dxAudio*1.58f,-1.f,1.f);
        if(audio)audio->play(s.id,pan,s.volume*attn);
        if(recording)recording->sound(s.id,pan,s.volume*attn);
    }
    g.sounds.clear();
}
void App::update(float dt){
    wall+=dt;panIntent={};
    if(online)updateOnline(dt);
    if(page==Page::Menu)timeOfDay+=dt;
    if(page==Page::Models&&drag!=Drag::Spin&&wall>modelTurn)spin+=dt*.18f;
    if(page==Page::Match){
        layout();
        auto& g=sim();
        if(!popup()&&focused&&!chatting()){
            P keys{float(int(arrows[1])-int(arrows[0])),float(int(arrows[3])-int(arrows[2]))};
            P scrollDir=norm2(keys)>0?unit(keys):edgeMotion();
            if(northTrack&&campaign&&campaign->north){
                auto& m=*campaign->north;
                if(norm2(scrollDir)>0||m.stage!=NorthStage::Channel||drag!=Drag::None)northTrack=false;
                else{
                    P point{};int ships=0;
                    for(auto id:m.flotilla)if(auto* u=g.find(id);u&&ship(u->kind)){point+=u->p;++ships;}
                    if(ships)scrollDir={};
                    if(ships)setView(view.center+(point/float(ships)+P{0,-5}-view.center)*std::min(1.f,dt*4.5f),view.zoom);
                }
            }
            P before=view.center;
            if(!cinematic())setView(view.center+scrollDir*(dt*710.f/view.zoom),view.zoom);
            panIntent=unit(view.center-before);
            timeOfDay+=dt;
            if(!online&&g.started&&g.winner<0){
                accum+=dt*speeds[speed];
                while(accum>=timeStep){
                    if(duel){
                        duel->step();
                        if(duel->botFailed()){
                            closeDuel();matchError=L"脚本对手中断，已保留此前完整帧。请检查 Python 和脚本文件。";
                            page=Page::Menu;front=FrontPanel::Root;menuCursor=1;
                            selected.clear();dialog(Overlay::None);layout();return;
                        }
                        if(duel->failed()&&matchError.empty()){
                            matchError=L"录像中断，请检查磁盘空间";message(matchError,4);
                        }
                    }else{
                        g.tick();
                        if(campaign){
                            bool opening=campaign->cinematic();
                            campaign->step(g);
                            if(opening&&!campaign->cinematic())assumeCommand();
                            if(campaign->savePoint&&g.winner<0)saveCampaign();
                        }
                    }
                    accum-=timeStep;
                    battleSounds();
                    if(g.winner>=0)break;
                }
            }
        }
        std::erase_if(selected,[&](Id id){auto* e=g.find(id);return !e||!g.shown(*e);});
        if(!selected.empty()&&current())focusKind=current()->kind;
        if((mode==Mode::Ground||mode==Mode::Landing||mode==Mode::Salvo||mode==Mode::Engineering||
            mode==Mode::Patrol||mode==Mode::Advance||mode==Mode::Crush)&&
            (!current()||current()->side||(mode==Mode::Engineering&&current()->kind!=K::Engineer)))cancelMode();
        if(mode==Mode::Site&&!siteOrder())cancelMode();
        if(!sites.empty()&&g.winner<0&&(online?!online->blocked():!popup()&&focused))placeReserved();
        if(lesson&&!popup())updateTutorial();
        // In an online match the last frame and the debrief can arrive in
        // separate packets. Only the authority's result opens the end menu.
        if(!online&&g.winner!=-1&&!popup())dialog(Overlay::End);
        std::erase_if(markers,[&](auto& m){return wall-m.when>1;});
    }
    if(audio||recording){
        float factor=focused?1.f:0.f;
        if(popup()&&overlay!=Overlay::End&&overlay!=Overlay::Settings)factor*=.48f;
        auto mood=page==Page::Menu?Mood::Build:sim().tension.mood;
        if(audio)audio->control(mood,quiet?0:masterMusic*factor,masterSfx*factor);
        if(recording){
            recording->target(mood);recording->musicLevel=quiet?0:masterMusic*factor;
            recording->effectsLevel=masterSfx*factor;
        }
    }
}
Id App::hitAt(XY q)const{
    float best=1e8f;Id hit=0;
    for(auto& e:sim().entities)if(e.alive&&sim().shown(e)){
        const bool b=building(e.kind);
        if(siteTool()&&!b)continue;
        float x=std::max(10.f,view.zoom*(b?e.spec().width*.5f+.28f:collider(e.kind)+.33f));
        float y=std::max(10.f,view.zoom*((b?e.spec().depth*.5f:collider(e.kind))*std::sin(view.elevation)+.52f*e.spec().height*std::cos(view.elevation))+.21f*view.zoom);
        if(e.courier()){
            x=std::max(10.f,view.zoom*3.56f);
            y=std::max(10.f,view.zoom*4.2f*std::sin(view.elevation));
        }
        XY d=q-view.project(e.p,e.altitude+e.spec().height*.41f);
        if(std::abs(d.x)>x||std::abs(d.y)>y)continue;
        float cost=norm2({d.x/x,d.y/y})+(b?.64f:0);
        if(cost<best){best=cost;hit=e.id;}
    }
    for(const auto* group:{&sim().houses,&sim().relays})for(auto& obj:*group)if(obj.alive&&(!obj.fieldFort||sim().shown(obj))){
        XY d=q-view.project(obj.p,obj.spec().height*.32f);
        float x=std::max(9.f,view.zoom*(obj.spec().width*.5f+.13f));
        float y=std::max(9.f,view.zoom*(obj.spec().depth*.5f*std::sin(view.elevation)+obj.spec().height*.44f*std::cos(view.elevation)));
        if(std::abs(d.x)>x||std::abs(d.y)>y)continue;
        float cost=norm2({d.x/x,d.y/y})+.59f;
        if(cost<best){best=cost;hit=obj.id;}
    }
    return hit;
}
int App::oreAt(XY q)const{
    if(sim().blitz)return -1;
    for(int i=0;i<int(sim().arena.mines.size());i++){
        XY d=q-view.project(sim().arena.mines[i].p,.61f);
        if(norm({d.x,d.y/std::sin(view.elevation)})<view.zoom*(sim().arena.mines[i].r+.43f))return i;
    }
    return -1;
}
void App::minimapMove(){
    P dest=miniWorld(mouse);
    setView(dest,std::max(view.zoom,17.f));
}
void App::move(XY at){
    XY diff=at-mouse;mouse=at;mouseOutside=false;
    if(drag==Drag::None)return;
    if(std::abs(at.x-anchor.x)+std::abs(at.y-anchor.y)>6)dragMoved=true;
    if(drag==Drag::Mini)minimapMove();
    if(drag==Drag::Pan)setView(panAt+P{(anchor.x-at.x)/view.zoom,(anchor.y-at.y)/(view.zoom*std::sin(view.elevation))},view.zoom);
    if(drag==Drag::Spin){spin-=diff.x*.009f;pitch=bound(pitch+diff.y*.009f,.07f,1.558f);modelTurn=wall+5;}
}
Entity* App::casterAt(P at,Id aimed){
    auto* lead=current();if(!lead)return nullptr;
    auto& g=sim();Entity* caster=nullptr;
    for(auto id:selected)if(auto* u=g.find(id);u&&u->side==0&&u->aimKind()==lead->aimKind()&&
            u->ready()&&u->cooldown<=0&&g.skillIssue(*u,at,aimed).empty()&&
            (!caster||norm2(u->p-at)<norm2(caster->p-at)))caster=u;
    return caster;
}
bool App::pointerCommand(P p,Id target,Act act,int mine){
    auto& g=sim();auto* lead=current();
    if(!lead||!lead->playerOwned()){message(L"请先框选己方单位");return false;}
    if(!target&&!alt&&(act==Act::Move||act==Act::Advance)&&mine<0&&!g.drill){
        if(auto* site=g.silhouette(0,p);site&&std::any_of(selected.begin(),selected.end(),[&](Id id){
            auto* e=g.find(id);return e&&!e->side&&indirectFire(e->kind);
        })){
            Order fire{Act::Ground,site->p};fire.memory=site->id;
            if(inputs().give(selected,fire,shift)){
                markers.push_back({site->p,danger,wall});sound(Cue::Order);
                message(L"炮击敌军建筑残影  ·  重新侦察可确认目标，X 停火",2);return true;
            }
            return false;
        }
    }
    if(act==Act::Ground){
        int shooters=inputs().give(selected,{Act::Ground,p},shift);
        if(shooters){
            markers.push_back({p,danger,wall});sound(Cue::Order);
            message(L"强制攻击地面    留意爆炸友伤，X 停火",1);
        }else message(tower(lead->kind)?L"请在对地射程内指定落点":L"请选择有对地火力的部队",2);
        return shooters>0;
    }
    if(act==Act::Salvo&&lead->aimKind()!=AimKind::None&&!g.drill){
        AimKind aim=lead->aimKind();
        bool individual=aim==AimKind::Fort||aim==AimKind::Flare;
        Entity* caster=casterAt(p,target);
        if(!caster){
            auto why=g.skillIssue(*lead,p,target);
            message(why.empty()?L"技能尚未就绪":why,2);sound(Cue::Reject);return false;
        }
        bool used=false;
        if(individual)used=inputs().use(caster->id,p,target);
        else for(auto id:selected)if(auto* e=g.find(id);e&&!e->side&&e->aimKind()==aim&&e->ready()&&
                e->cooldown<=0&&g.skillIssue(*e,p,target).empty())used|=inputs().use(e->id,p,target);
        if(!used)return false;
        markers.push_back({aim==AimKind::Fort?snapped(p):p,individual?cyan:danger,wall});
        return true;
    }
    if(act==Act::Salvo&&globalSkill(lead->kind)){
        if(inputs().use(lead->id,p)){markers.push_back({p,gold,wall});if(lead->kind==K::Sentinel)setView(p,std::max(14.f,view.zoom));return true;}
        return false;
    }
    if(building(lead->kind)){
        if(productionSite(lead->kind)){
            if(inputs().rally(lead->id,p,mine,act==Act::Advance)){
                markers.push_back({lead->rally,lead->attackRally?gold:cyan,wall});return true;
            }
        }else message(L"选择部队后再下达命令");
        return false;
    }
    auto* hit=g.find(target);
    Order cmd{act,p};RGB colorMove=good;
    if(act==Act::Move&&hit&&hit->side==0&&assists(lead->kind,hit->kind)&&
        std::all_of(selected.begin(),selected.end(),[&](Id id){auto* v=g.find(id);return v&&v->kind==lead->kind;})){
        if(inputs().give(selected,{Act::Follow,hit->p,hit->id},shift)){
            markers.push_back({hit->p,good,wall});sound(Cue::Order);
            message(std::wstring(L"跟随支援  ·  ")+hit->spec().name,1);return true;
        }
        return false;
    }
    if(act==Act::Move&&hit&&hit->garrisonable()&&hit->side!=1&&
            std::any_of(selected.begin(),selected.end(),[&](Id id){auto* v=g.find(id);return v&&infantry(v->kind);})){
        int count=inputs().give(selected,{Act::Garrison,hit->p,hit->id},shift);
        if(count){
            markers.push_back({hit->p,cyan,wall});sound(Cue::Order);
            message(L"步兵前往驻扎   ·   选中建筑按 F 撤出",1);
        }else message(L"驻军楼已满",2);
        return count>0;
    }
    bool engineersOnly=lead->kind==K::Engineer&&std::all_of(selected.begin(),selected.end(),
        [&](Id id){auto* v=g.find(id);return v&&v->kind==K::Engineer;});
    auto* engineer=lead;
    if(hit&&(hit->kind==K::Station||hit->portHQ()))for(Id id:selected)if(auto* e=g.find(id);e&&e->kind==K::Engineer){engineer=e;break;}
    if(act==Act::Engineer||(act==Act::Move&&hit&&building(hit->kind)&&
            (engineersOnly||((hit->kind==K::Station||hit->portHQ())&&engineer->kind==K::Engineer)))){
        if(!hit){message(L"请选择要接管或抢修的设施",2);return false;}
        if(auto why=g.engineerIssue(*engineer,*hit);!why.empty()){message(why,2);sound(Cue::Reject);return false;}
        if(inputs().give(selected,{Act::Engineer,hit->p,hit->id},shift)){
            markers.push_back({hit->p,hit->side?gold:good,wall});sound(Cue::Order);
            message(std::wstring(hit->side?L"接管  ·  ":L"抢修  ·  ")+hit->spec().name+L"    完成后消耗一名工程师",1);return true;
        }
        return false;
    }
    if(act==Act::Unload){
        int n=0;
        for(auto id:selected)if(auto* e=g.find(id);e&&e->kind==lead->kind&&!e->passengers.empty()&&inputs().use(id,p))n++;
        if(n){markers.push_back({p,cyan,wall});message(std::wstring(lead->spec().action),1);}
        return n>0;
    }
    if(hit&&hit->courier()&&hit->side==0&&act==Act::Move){
        message(L"海燕沿预定航线空投，无法中途登机",2);return false;
    }
    if(hit&&hit->playerOwned()&&transport(hit->kind)&&act==Act::Move&&
        std::any_of(selected.begin(),selected.end(),[&](Id id){auto* a=g.find(id);return a&&plane(a->kind)==Layer::Ground;})){
        int n=inputs().board(selected,hit->id);
        if(n){
            markers.push_back({hit->p,good,wall});choose({hit->id});
            message(L"部队前往登乘    ·    完成后按 F 选址卸载",1);
        }else if(hit->order.type==Act::Unload)message(L"运输中，先按 X 取消卸载",2);
        else if(hit->occupied+g.reservedSeats(*hit)>=capacity(hit->kind))message(L"舱位已满",2);
        else if(g.reservedSeats(*hit))message(L"已有登乘预约，请从同一岸接人或等本批完成",2);
        else message(hit->kind==K::Lift?L"仅可空运步兵，需有空余舱位":L"舱位不足或无法靠岸，试试更换位置",2);
        return n>0;
    }
    if(act==Act::Salvo){
        int n=0;
        for(auto id:selected)if(auto* e=g.find(id);e&&e->kind==lead->kind&&aimsAtPoint(e->kind,e->faction)&&inputs().use(id,p))n++;
        if(n){markers.push_back({p,lead->kind==K::Mortar?cyan:danger,wall});message(std::wstring(lead->spec().action),1);}
        return n>0;
    }
    if(hit&&(hit->side==1||hit->side==-1)){
        bool onlyRammers=rammer(lead->kind)&&std::all_of(selected.begin(),selected.end(),
            [&](Id id){auto* v=g.find(id);return v&&rammer(v->kind);});
        if(g.drill||onlyRammers)act=Act::Crush;
        if(act==Act::Crush){
            bool possible=false;
            for(Id id:selected)if(auto* v=g.find(id);v&&v->canCrush(*hit))possible=true;
            if(!possible){message(L"碾压等级不足，无法碾压该目标",2);sound(Cue::Reject);return false;}
        }
        cmd={act==Act::Crush?Act::Crush:Act::Attack,hit->p,hit->id};
        colorMove=danger;
    }else if(!g.drill&&lead->kind==K::Hauler&&mine>=0){
        cmd={Act::Mine,sim().arena.mines[mine].p,0,mine};colorMove=gold;
    }else if(lead->kind==K::Hauler&&hit&&hit->kind==K::Refinery&&hit->playerOwned()){
        mine=hit->rallyMine>=0?hit->rallyMine:g.nearestOre(hit->p);
        cmd={Act::Mine,sim().arena.mines[mine].p,0,mine};cmd.refinery=hit->id;colorMove=gold;
    }else{
        if(!g.arena.inside(p)){message(L"指令超出战区",2);return false;}
        bool valid=std::any_of(selected.begin(),selected.end(),[&](Id id){
            auto* a=g.find(id);return a&&g.destination(a->kind,p,ship(a->kind)?38:6)!=World::invalid;
        });
        if(!valid){message(afloat(lead->kind)?L"请选择可航行的海面":L"请选择可通行的陆地",2);return false;}
        if(act==Act::Advance||act==Act::Crush)colorMove=gold;
        if(act==Act::Patrol)colorMove=cyan;
    }
    int n=inputs().give(selected,cmd,shift);
    if(n){
        if(lesson&&lesson->step==Lesson::Advance&&cmd.type==Act::Advance&&
           (close(cmd.dest,lesson->assembly,9)||close(cmd.dest,g.arena.bases[1],16)))lesson->advanced=true;
        markers.push_back({cmd.dest,colorMove,wall});sound(Cue::Order);
        if(cmd.type==Act::Patrol)message(shift?L"已追加巡逻路点  ·  退格撤销":L"沿途接战，抵达后自动折返",1);
        else if(shift)message(L"指令已追加",1);
        else if(lead->servicing()&&lead->flight!=Flight::Stranded)message(L"新指令将在飞机补给后执行",1);
        else if(cmd.type==Act::Attack)message(std::wstring(L"集中攻击  ·  ")+hit->spec().name);
        else if(cmd.type==Act::Crush)message(lead->kind==K::Hauler&&!lead->orders.empty()&&lead->orders.back().type==Act::Mine?
                L"执行碾压  ·  结束后继续采矿":L"执行碾压指令");
        else if(cmd.type==Act::Mine)message(L"采矿目标已更新",1);
    }else {
        if(cmd.type==Act::Mine){
            auto* ref=g.refineryAt(cmd.mine);
            message(ref&&ref->ready()&&ref->side==0?L"该金矿已有矿车工作":L"请先在配套地基上部署精炼厂",2);
        }else if(plane(lead->kind)==Layer::Ground&&!amphibious(lead->kind)&&g.grid.separateIslands(lead->p,cmd.dest))
            message(L"隔海无法直达，请用登陆艇或运输机运送部队",2);
        else if(hit&&hit->kind==K::Wall)message(L"围墙免疫枪弹，请用火箭或炮击突破",2);
        else if(hit&&hit->side&&flying(hit->kind))message(L"缺少对空武器，试试隼眼、防空车或截击机",2);
        else if(hit&&hit->side&&hit->kind==K::Sub)message(L"需要猎潜舰或反潜机投放深弹",2);
        else message(L"所选单位无法攻击该目标或执行命令",2);
        sound(Cue::Reject);
    }
    return n>0;
}
void App::order(Act a){
    auto* unit=current();
    if(a==Act::Ground){
        if(!unit||unit->side||sim().drill||std::none_of(selected.begin(),selected.end(),[&](Id id){
            auto* e=sim().find(id);return e&&!civic(e->kind)&&groundWeapon(e->kind,e->faction)!=Hit::None;
        })){message(L"请选择有对地火力的部队",2);return;}
        cancelMode();mode=Mode::Ground;
        message(L"左键指定落点  ·  持续射击，榴弹等会误伤友军",1);return;
    }
    if(unit&&!unit->side&&tower(unit->kind)&&a==Act::Idle){
        cancelMode();inputs().give(selected,{Act::Idle});message(L"已恢复自动索敌",1);return;
    }
    if(unit&&!unit->side&&productionSite(unit->kind)){
        cancelMode();
        if(a==Act::Advance&&unit->kind!=K::Refinery)mode=Mode::Advance;
        else if(a==Act::Idle){
            inputs().clearRally(*unit);
            message(unit->reinforce?L"已撤旗，恢复编队增援":L"已清除集结点",1);
        }else message(L"右键设置集结点，X 撤销");
        return;
    }
    if(!unit||unit->side||building(unit->kind)){message(L"先选择可操作的单位");return;}
    cancelMode();
    if(a==Act::Advance)mode=Mode::Advance;
    else if(a==Act::Patrol)mode=Mode::Patrol;
    else if(a==Act::Crush){
        if(std::none_of(selected.begin(),selected.end(),[&](Id id){auto* e=sim().find(id);return e&&e->crushLevel()>0;})){
            message(L"请选择矿车、坦克、基地车或防空车",2);return;
        }
        mode=Mode::Crush;
    }else if(inputs().give(selected,{a})){message(a==Act::Hold?L"原地驻守":L"已停止并清空指令队列");sound(Cue::Order);}
}
void App::aimGlobal(K k){
    if(auto* why=sim().restriction(0,k)){message(why,2);return;}
    auto* unit=sim().first(0,k);
    if(!unit){message(std::wstring(L"尚未部署")+profile(k).name,2);return;}
    choose({unit->id});
    ability();
}
P App::miniWorld(XY at)const{
    auto r=miniMap();auto& a=sim().arena;
    return {(at.x-r.x)/r.w*a.spanX()-a.halfX,(at.y-r.y)/r.h*a.spanZ()-a.halfZ};
}
void App::ability(){
    auto* first=current();
    if(!first||!first->playerOwned())return;
    cancelMode();
    if(first->courier()){message(L"运输机正沿预定航线飞行，抵达后自动空投");return;}
    if(first->disarmed>0&&selected.size()==1){message(L"武器受电磁封锁",2);return;}
    if(globalSkill(first->kind)){
        if(superweapon(first->kind)&&(!sim().powered(*first)||first->cooldown>0)){
            message(std::wstring(first->spec().name)+L"   "+sim().strategicStatus(*first),2);return;
        }
        if(first->cooldown>0){message(L"远程扫描尚在冷却",2);return;}
        mode=Mode::Salvo;message(std::wstring(first->spec().action)+L"   ·   左键点战场或小地图，右键取消",1);
        return;
    }
    if(transport(first->kind)){
        if(sim().reservedSeats(*first)){message(L"仍有部队正在登乘",2);return;}
        if(first->passengers.empty()&&selected.size()==1){message(L"先框选陆军，再右键运输单位登乘",2);return;}
        if(first->cooldown>0&&selected.size()==1){message(L"卸载准备中",2);return;}
        mode=Mode::Landing;return;
    }
    if(first->kind==K::Engineer){
        mode=Mode::Engineering;
        message(L"左键指定中立或阵营设施  ·  接管或抢修，右键取消",1);return;
    }
    if(first->aimKind()!=AimKind::None&&!sim().drill&&
       !(shift&&(first->aimKind()==AimKind::Fort||first->aimKind()==AimKind::Flare))){
        if(first->servicing()){message(sim().flightStatus(*first),2);return;}
        if(first->cooldown>0&&selected.size()==1){message(L"技能尚在冷却",2);return;}
        mode=Mode::Salvo;
        return;
    }
    if(aimsAtPoint(first->kind,first->faction)){
        if(first->kind==K::Bomber&&selected.size()==1&&first->flight!=Flight::Ready){
            message(sim().flightStatus(*first),2);return;
        }
        if(first->cooldown>0&&selected.size()==1){message(std::wstring(first->spec().action)+L"正在冷却");return;}
        mode=Mode::Salvo;return;
    }
    int n=0;
    for(auto id:selected)if(auto* e=sim().find(id);e&&first->kind==e->kind&&inputs().use(id))n++;
    if(first->kind==K::Tank||first->kind==K::Hauler)return;
    if(!building(first->kind)&&first->kind!=K::MCV){
        if(n){
            auto* actionName=!first->wing()&&first->kind==K::Rifle?L"架枪压制":
                !first->wing()&&first->kind==K::Scout?L"就地侦测":first->spec().action;
            message(actionName,1);
        }
        else if(first->cooldown>0)message(L"技能尚在冷却",2);
    }
}
void App::purchase(K k,bool right){
    if(right){undoPurchase(k);return;}
    if(auto* b=orderedKit(k)){
        stageKit(*b,!view.area.contains(view.project(b->p)),k);return;
    }
    auto* yard=directBuild&&building(k)&&k!=K::Wall?sim().producer(0,k,preferredFactory(k)):nullptr;
    int times=shift&&!building(k)&&k!=K::Hero?5:1;
    int bought=0;
    for(;bought<times;++bought){
        if(!inputs().train(0,k,preferredFactory(k)))break;
    }
    if(bought){
        if(!building(k))lastTrained=k;
        std::wstring info=std::wstring(building(k)?L"开始预制  ·  ":L"已排产  ·  ")+profile(k).shortName;
        if(times>1)info+=L" × "+num(bought)+(bought<times?L" / "+num(times):L"");
        if(!sim().blitz)info+=L"    −$"+num(bought*profile(k).cost);
        if(building(k)&&k!=K::Wall){
            if(yard){stageKit(*yard,true,k);return;}
            info+=L"    再按同键可提前选址";
        }else if(!building(k)&&k!=K::Hero)info+=L"    F4 再生产";
        message(info,1);
    }else{
        auto why=sim().requirement(0,k,preferredFactory(k));
        if(why==L"资金不足")why+=L"    还差 $"+num(profile(k).cost-sim().sides[0].cash);
        if(!why.empty()&&(sim().messages.empty()||why!=sim().messages.back().text))message(why,2);
    }
}
void App::click(int b,bool twice){
    if(chatting()&&page==Page::Match){
        if(b==SDL_BUTTON_LEFT)for(auto it=buttons.rbegin();it!=buttons.rend();++it){
            if(it->op>=Op::NetField&&it->rect.contains(mouse)){auto hit=*it;onlineAction(hit.op,hit.a);return;}
        }
        onlineAction(Op::NetChat);return;
    }
    // A right click first backs out of a gesture, even over a paid order.
    if(page==Page::Match&&!popup()&&b==SDL_BUTTON_RIGHT&&(mode!=Mode::Normal||drag!=Drag::None)){
        cancelMode();return;
    }
    if(b==SDL_BUTTON_LEFT||b==SDL_BUTTON_RIGHT){
        for(auto i=buttons.rbegin();i!=buttons.rend();++i)if(i->rect.contains(mouse)){
            Button hit=*i;
            if(hit.op==Op::Recall){
                commandSquad(hit.a,b==SDL_BUTTON_RIGHT,twice,true);
                return;
            }
            if(b==SDL_BUTTON_LEFT||hit.op==Op::Buy||hit.op==Op::Cancel)apply(hit,b==SDL_BUTTON_RIGHT);
            return;
        }
    }
    if(popup())return;
    if(cinematic())return;
    northTrack=false;
    anchor=mouse;dragMoved=false;
    if(page==Page::Models&&b==SDL_BUTTON_LEFT&&view.area.contains(mouse)){drag=Drag::Spin;return;}
    if(page!=Page::Match)return;
    if(miniMap().contains(mouse)){
        if(b==SDL_BUTTON_LEFT||b==SDL_BUTTON_RIGHT)mapInput(b==SDL_BUTTON_LEFT);
        return;
    }
    if(!view.area.contains(mouse))return;
    if(b==SDL_BUTTON_MIDDLE){drag=Drag::Pan;panAt=view.center;return;}
    if(!battlefieldAt(mouse))return;
    under=hitAt(mouse);
    if(b==SDL_BUTTON_LEFT&&siteTool()){workOnSite(under);return;}
    P p=view.world(mouse);
    if(b==SDL_BUTTON_RIGHT){pointerCommand(p,alt||ctrl?0:under,ctrl?Act::Ground:Act::Move,alt||ctrl?-1:oreAt(mouse));return;}
    if(b!=SDL_BUTTON_LEFT)return;
    if(mode==Mode::Site){
        if(placement==K::Wall){wallOrigin=snapped(p);drag=Drag::Wall;return;}
        placeAt(p);
        return;
    }
    if(mode!=Mode::Normal){
        issueTarget(p,under);return;
    }
    drag=Drag::Select;doubleClick=twice;adding=shift;
}
void App::release(int b){
    if(b==SDL_BUTTON_MIDDLE&&drag==Drag::Pan){drag=Drag::None;return;}
    if(b!=SDL_BUTTON_LEFT)return;
    auto gesture=drag;drag=Drag::None;
    if(gesture==Drag::Wall&&page==Page::Match&&!popup()){
        if(!battlefieldAt(mouse)){wallOrigin=World::invalid;return;}
        for(auto point:sim().wallPlan(wallOrigin,view.world(mouse)))if(auto why=placementIssue(K::Wall,point);!why.empty()){
            wallOrigin=World::invalid;message(why,2);sound(Cue::Reject,.6f);return;
        }
        auto fence=inputs().placeWall(constructor,wallOrigin,view.world(mouse));
        wallOrigin=World::invalid;
        if(!fence.empty()){
            bool remote=siteReturn.has_value();cancelMode();
            if(!remote)choose({fence.back()});
            production=4;
            if(shift)inputs().train(0,K::Wall);
        }
        return;
    }
    if(gesture!=Drag::Select||page!=Page::Match||popup())return;
    auto& g=sim();
    if(dragMoved){
        Rect region{std::min(mouse.x,anchor.x),std::min(mouse.y,anchor.y),std::abs(anchor.x-mouse.x),std::abs(anchor.y-mouse.y)};
        Group members;
        for(auto& e:g.entities)if(e.alive&&e.playerOwned()&&!building(e.kind)){
            auto point=view.project(e.p,e.altitude+e.spec().height*.4f);
            if(region.inset(-2).contains(point)&&battlefieldAt(point))members.push_back(e.id);
        }
        if(!alt&&std::any_of(members.begin(),members.end(),[&](auto id){return militaryUnit(g.find(id)->kind);}))
            std::erase_if(members,[&](Id id){return !militaryUnit(g.find(id)->kind);});
        if(!members.empty()||!adding)choose(std::move(members),adding);
    }else if(auto* e=g.find(under)){
        if(ctrl&&e->playerOwned()&&!building(e->kind)){
            Group list;
            for(auto& u:g.entities)if(u.alive&&u.playerOwned()&&u.kind==e->kind)list.push_back(u.id);
            choose(std::move(list),adding);
        }else if(doubleClick&&e->playerOwned()&&command(e->kind)){choose({e->id});ability();}
        else if(doubleClick&&e->playerOwned()&&!building(e->kind)){
            Group list;for(auto& u:g.entities)if(u.playerOwned()&&u.kind==e->kind&&u.alive&&
                (u.id==e->id||battlefieldAt(view.project(u.p,u.altitude+u.spec().height*.41f))))list.push_back(u.id);
            choose(std::move(list),adding);
        }else if(adding&&std::find(selected.begin(),selected.end(),under)!=selected.end())std::erase(selected,under);
        else choose({under},adding);
    }else if(int m=oreAt(mouse);m>=0)message(L"金矿  ·  配套地基建厂，每车 250，标准往返 10 秒",1);
    else if(!adding)choose({});
}
void App::editFunds(bool accept){
    if(accept&&!fundDigits.empty())startFunds=bound(std::stoi(fundDigits),minOpeningCash,maxOpeningCash);
    editingFunds=false;fundDigits.clear();
}
void App::apply(const Button& b,bool right){
    if(b.op==Op::Online){enterOnline();return;}
    if(b.op>=Op::NetField){if(online&&!right)onlineAction(b.op,b.a);return;}
    if(online){
        switch(b.op){
        case Op::Restart:case Op::SaveList:case Op::ChooseSlot:case Op::ConfirmWrite:
        case Op::Speed:case Op::ToggleRecord:case Op::Begin:case Op::Drill:case Op::ToggleSupply:return;
        case Op::Confirm:onlineAction(overlay==Overlay::End?Op::NetLobby:Op::NetConfirm);return;
        case Op::Back:if(page==Page::Menu&&!popup()){onlineAction(Op::NetLeave);return;}break;
        default:break;
        }
    }
    if(editingFunds&&b.op!=Op::SetFunds)editFunds();
    auto& g=sim();int a=b.a;
    if(b.op!=Op::Null&&b.op!=Op::Buy)sound(Cue::Select,.72f);
    switch(b.op){
    case Op::Null:break;
    case Op::ChooseDifficulty:
        backPanel=front;front=FrontPanel::Difficulty;menuCursor=rivalCursor();buttons.clear();break;
    case Op::Setup:front=FrontPanel::Setup;buttons.clear();break;
    case Op::LoadList:refreshSlots();front=FrontPanel::Load;buttons.clear();break;
    case Op::SaveList:if(!lesson&&!campaign){refreshSlots();dialog(Overlay::Save);}break;
    case Op::ChooseSlot:showSlot(a);break;
    case Op::ConfirmWrite:storeMatch(true);break;
    case Op::Manual:openManual();break;
    case Op::ToggleRecord:autoRecord=!autoRecord;break;
    case Op::WatchPlayer:watchPlayer(a==1);break;
    case Op::PlayerFolder:openPlayerFolder();break;
    case Op::PlayerReview:openReview(a==1);break;
    case Op::OpenReplay:case Op::Spectate:
        if(page==Page::Menu){watchRequested=true;watchLog=b.op==Op::OpenReplay?L":open":L"";}
        break;
    case Op::Begin:start();break;
    case Op::MissionHub:campaignHub();break;
    case Op::MissionModel:previewMission(a);break;
    case Op::ChapterPick:chapterIndex=bound(a,0,2);buttons.clear();break;
    case Op::NorthLevel:northLevel=bound(a,0,3);break;
    case Op::SkipIntro:
        if(cinematic()){campaign->skipIntro(g);assumeCommand();saveCampaign();}
        break;
    case Op::NorthPoint:if(campaign&&campaign->north)northPoint(a);break;
    case Op::NorthOrder:if(campaign&&campaign->north)northOrder();break;
    case Op::LaunchMission:startCampaign(Chapter(chapterIndex));break;
    case Op::FocusMission:if(campaign)focusMission();break;
    case Op::MissionFold:if(campaign){campaign->folded=!campaign->folded;buttons.clear();}break;
    case Op::CallFlight:if(campaign)callFlight();break;
    case Op::RetryMission:if(campaign)retryCampaign();break;
    case Op::NextMission:
        if(campaign&&campaign->defend())startCampaign(Chapter::Strike);
        else campaignHub();
        break;
    case Op::Tutorial:startTutorial();break;
    case Op::LessonFocus:if(lesson)focusLesson();break;
    case Op::LessonUndo:if(lesson)retryLesson();break;
    case Op::LessonFold:if(lesson){lesson->folded=!lesson->folded;buttons.clear();}break;
    case Op::LessonTips:if(lesson)lesson->extra=!lesson->extra;break;
    case Op::PracticeBattle:
        if(lesson){
            lesson.reset();selected.clear();dialog(Overlay::None);
            front=FrontPanel::Setup;page=Page::Menu;layout();
        }
        break;
    case Op::Blitz:start(false,false,false,false,false,false,true);break;
    case Op::ToggleSupply:
        if(g.blitz){
            inputs().reinforce(!g.autoReinforce[0]);
            message(g.autoReinforce[0]?L"自动补兵开启  ·  空闲工厂会补齐开局编制":L"已改为手动生产  ·  已下订单继续完成",1);
        }
        break;
    case Op::ProtocolSkirmish:startProtocolSkirmish();break;
    case Op::Coast:start(false,true,false,false,false,true);break;
    case Op::Drill:start(true);break;
    case Op::Infantry:start(false,true,false,true);break;
    case Op::Heroes:start(false,true,false,true,true);break;
    case Op::SetFaction:
        if(a)enemy=rival(enemy);else player=rival(player);
        break;
    case Op::ViewFaction:archiveFaction=Faction(a);break;
    case Op::FindHero:{
        if(g.drill)break;
        cancelMode();
        Id id=0;
        for(const auto& u:g.entities)if(u.playerOwned()&&u.kind==K::Hero&&(u.alive||u.carrier)){
            id=u.carrier?u.carrier:u.id;break;
        }
        if(auto* e=g.find(id)){
            choose({id});setView(e->p,std::max(25.f,view.zoom));
            if(transport(e->kind))message(L"英雄已登乘，按 F 选择卸载地点",1);
        }else if(g.count(0,K::Hero,true))message(L"英雄正在训练中");
        else message(L"研究所和实验室就绪后，在兵营训练英雄");
        production=1;infantryTab=true;break;
    }
    case Op::Front:start(false,true);break;
    case Op::Arsenal:start(false,true,true);break;
    case Op::SetFunds:
        if(!a){if(editingFunds)editFunds();else editingFunds=true;}
        else{editFunds();startFunds=bound(startFunds+a,minOpeningCash,maxOpeningCash);}
        break;
    case Op::SwitchMap:largeMap=a!=0;break;
    case Op::Protocols:
        if(page==Page::Match&&!g.drill&&!spectator)dialog(Overlay::Protocols);
        break;
    case Op::ProtocolPick:protocolSelection=std::clamp(a,0,8);break;
    case Op::ProtocolLearn:{
        auto id=protocolAt(force(0),protocolSelection);
        if(overlay==Overlay::Protocols&&inputs().learnProtocol(0,id)){
            if(g.protocols[0].points()==0)dialog(Overlay::None);
            else if(protocolSelection%3!=2)++protocolSelection;
        }else sound(Cue::Reject,.55f);
        break;
    }
    case Op::ProtocolAim:aimProtocol(ProtocolId(a));break;
    case Op::Tech:dialog(Overlay::Tech);break;
    case Op::Inspect:showcase(K(a));break;
    case Op::Research:{
        dialog(Overlay::None);production=0;
        if(auto* e=g.first(0,K(a))){choose({e->id});setView(e->p,23.f);}
        else if(finished(K(a))||!g.count(0,K(a),true)){
            if(g.first(0,K::Base))purchase(K(a));else home();
        }else for(auto& bld:g.entities)if(bld.ready()&&bld.playerOwned()&&bld.kind==K::Base&&
            bld.lane(K(a))>=0&&bld.queue[bld.lane(K(a))].kind==K(a)){
            choose({bld.id});setView(bld.p,22.f);break;
        }
        break;
    }
    case Op::Aim:aimGlobal(K(a));break;
    case Op::ShowStrike:{
        auto* mission=g.pending(a);
        auto* gun=g.find(a);
        if(mission)setView(mission->p,std::min(20.f,view.area.h/41.f));
        else if(gun){setView(gun->p,22.f);choose({a});}
        break;
    }
    case Op::SelectLanding:{
        auto list=g.lastLanding;
        std::erase_if(list,[&](Id id){return !g.find(id);});
        if(list.empty())message(L"尚无可选的登陆部队");
        else{
            P middle{};for(auto id:list)middle+=g.find(id)->p;
            setView(middle/float(list.size()),std::max(21.f,view.zoom));
            choose(list);production=1;infantryTab=std::all_of(list.begin(),list.end(),[&](Id id){return infantry(g.find(id)->kind);});
        }
        break;
    }
    case Op::ChooseArm:selectWing(a,true);break;
    case Op::ShowArm:apply({{},Op::ShowModel,ix(catalogue(a,true).front())},false);break;
    case Op::ShowMine:if(a>=0&&a<int(g.arena.mines.size()))setView((g.arena.mines[a].p+g.arena.mines[a].pad)*.5f,24.f);break;
    case Op::ShowRelay:setView(g.relays[a].p,22.f);break;
    case Op::Port:{
        if(auto* dock=g.first(0,a==2?K::Shipyard:K::Airfield)){setView(dock->p,22.f);choose({dock->id});}
        else message(a==2?L"需要先建船厂":L"需要先建机场");
        break;
    }
    case Op::Level:
        rivalMode=a<4?arena::Rival::Native:arena::Rival(bound(a-3,1,6));
        difficulty=bound(a,0,3);matchError.clear();front=backPanel;menuCursor=1;buttons.clear();break;
    case Op::Fog:mist=!mist;break;
    case Op::ShowHelp:case Op::Guide:dialog(Overlay::Help);break;
    case Op::HelpTab:commandHelp=!commandHelp;break;
    case Op::Sound:case Op::Settings:dialog(Overlay::Settings);break;
    case Op::MusicToggle:screenMusic();break;
    case Op::EffectsToggle:if(masterSfx>0){lastSfx=masterSfx;masterSfx=0;}else masterSfx=lastSfx;break;
    case Op::Music:
        if(masterMusic>0)lastMusic=masterMusic;
        masterMusic=bound((quiet?0.f:masterMusic)+a*.1f,0.f,1.f);quiet=masterMusic==0;break;
    case Op::Fx:masterSfx=bound(masterSfx+a*.1f,0.f,1.f);break;
    case Op::Fullscreen:if(window&&!testing&&SDL_SetWindowFullscreen(window,!full)){
        full=!full;mouseOutside=false;mouse={-20,-20};
    }break;
    case Op::Edges:edges=!edges;break;
    case Op::DirectBuild:directBuild=!directBuild;saveControls();break;
    case Op::ShowKeys:showKeys=!showKeys;saveControls();break;
    case Op::Archive:
        if(page==Page::Menu&&front==FrontPanel::Campaign)previewMission(0);
        else if(campaign&&current()&&current()->feature!=Special::None)
            previewMission(int(current()->feature)-int(Special::Courier));
        else showcase(current()&&!civic(current()->kind)?current()->kind:model);
        break;
    case Op::Back:
        buttons.clear();
        if(overlay==Overlay::ReplaceSave){overlay=Overlay::Save;priorOverlay=Overlay::Pause;}
        else if(overlay==Overlay::Save){overlay=Overlay::Pause;priorOverlay=Overlay::None;}
        else if(popup()){
            auto previous=priorOverlay;overlay=previous==Overlay::Pause?Overlay::Pause:Overlay::None;priorOverlay=Overlay::None;
        }else if(page==Page::Models){
            missionModel=-1;
            page=priorPage;overlay=priorOverlay;priorOverlay=Overlay::None;
            layout();
        }else if(page==Page::Menu){
            front=front==FrontPanel::Difficulty?backPanel:FrontPanel::Root;menuCursor=1;
        }
        break;
    case Op::Paint:paint=1-paint;break;
    case Op::Pose:pose=!pose;break;
    case Op::ShowModel:model=K(a);pose=false;spin=building(model)?.52f:-.63f;modelZoom=1;modelTurn=wall+1.6f;break;
    case Op::Restart:dialog(Overlay::Restart);break;
    case Op::Menu:dialog(Overlay::Return);break;
    case Op::Exit:closeDuel();quit=true;break;
    case Op::Resume:dialog(Overlay::None);break;
    case Op::Confirm:
        if(overlay==Overlay::Return||a==1){
            closeDuel();lesson.reset();resetCampaign();
            page=Page::Menu;front=FrontPanel::Root;menuCursor=1;
            selected.clear();dialog(Overlay::None);layout();
        }else if(campaign)startCampaign(campaign->chapter);
        else if(lesson)startTutorial();
        else if(fullProtocols)startProtocolSkirmish();
        else start(g.drill,g.joint,g.arsenal,g.field,g.heroes,g.coast,g.blitz);
        break;
    case Op::Pause:dialog(Overlay::Pause);break;
    case Op::Speed:speed=(speed+1)%3;break;
    case Op::Home:home();break;
    case Op::ShowContact:showContact();break;
    case Op::Radio:
        if(g.impossible()){
            radioVisible=!radioVisible;buttons.clear();
            message(radioVisible?L"已打开对局公屏":L"公屏已收起    ·    O 恢复",0);
        }
        break;
    case Op::RadioLook:seeRadio(a);break;
    case Op::MapSize:
        if(drag==Drag::Mini)drag=Drag::None;
        largeRadar=!largeRadar;buttons.clear();break;
    case Op::Fit:fit();message(L"全图视角  ·  向上滚轮放大后可沿边缘卷屏");break;
    case Op::Angle:if(page==Page::Models)pitch=pitch>1.4f?.51f:1.56f;
        else {view.elevation=view.elevation>1.4f?.96f:1.56f;layout();}break;
    case Op::All:choose(g.military(0));break;
    case Op::BuildTab:production=0;cancelMode();break;
    case Op::DefenseTab:production=4;cancelMode();break;
    case Op::Ground:order(Act::Ground);break;
    case Op::TrainTab:infantryTab=a==4;production=infantryTab||!a?1:a;cancelMode();break;
    case Op::Buy:purchase(K(a),right);break;
    case Op::UndoBuy:undoPurchase();break;
    case Op::PlaceNext:openSite(a);break;
    case Op::QueuePage:{
        int jobs=0;
        for(const auto& site:g.entities)if(site.alive&&site.playerOwned())jobs+=int(site.queue.size());
        queuePage=std::clamp(queuePage+a,0,std::max(0,jobs-1)/pageOrders);break;
    }
    case Op::Cancel:
        if(auto* site=g.find(a);site&&site->playerOwned())for(int i=0;i<int(site->queue.size());++i){
            auto& job=site->queue[i];if(job.receipt!=b.b)continue;
            if(!right&&building(job.kind)&&(job.kind!=K::Wall||job.fraction>=1))stageKit(*site,true,job.kind);
            else if(!right){choose({site->id});setView(site->p,21);}
            else{
                if(constructor==a&&placement==job.kind)cancelMode();
                if(inputs().cancel(a,i))std::erase_if(sites,[&](auto& pin){return pin.receipt==b.b;});
            }
            break;
        }
        break;
    case Op::Activate:ability();break;
    case Op::Repair:case Op::Sell:{
        if(g.drill||spectator||popup())break;
        const auto tool=b.op==Op::Repair?Mode::Repair:Mode::Sell;
        const bool done=mode==tool;
        cancelMode();if(!done)mode=tool;
        break;
    }
    case Op::Advance:order(Act::Advance);break;
    case Op::Patrol:order(Act::Patrol);break;
    case Op::Crush:order(Act::Crush);break;
    case Op::Hold:order(Act::Hold);break;
    case Op::Stop:order(Act::Idle);break;
    case Op::Narrow:{
        Group keep;
        for(auto id:selected)if(auto* e=g.find(id);e&&e->kind==K(a))keep.push_back(id);
        choose(std::move(keep));break;
    }
    case Op::Recall:commandSquad(a,right);break;
    }
}
void App::resetInput(){
    if(chaining)cancelMode();
    heldModifiers=0;shift=ctrl=alt=false;drag=Drag::None;wallOrigin=World::invalid;
    std::fill_n(arrows,4,false);
}
void App::key(SDL_Keycode k,bool down,bool repeat){
    constexpr SDL_Keycode modifiers[]={SDLK_LSHIFT,SDLK_RSHIFT,SDLK_LCTRL,SDLK_RCTRL,SDLK_LALT,SDLK_RALT};
    for(unsigned i=0;i<std::size(modifiers);++i)if(k==modifiers[i]){
        if(down)heldModifiers|=1u<<i;else heldModifiers&=~(1u<<i);
        shift=(heldModifiers&3)!=0;ctrl=(heldModifiers&12)!=0;alt=(heldModifiers&48)!=0;
        if(!shift&&chaining)cancelMode();
        return;
    }
    auto action=[&](Op op,int a=0){apply({{},op,a},false);};
    if(online&&onlineKey(k,down,repeat))return;
    if(!popup()){
        if(k==SDLK_LEFT)arrows[0]=down;
        if(k==SDLK_RIGHT)arrows[1]=down;
        if(k==SDLK_UP)arrows[2]=down;
        if(k==SDLK_DOWN)arrows[3]=down;
    }
    if(!down||repeat)return;
    if(k==SDLK_F11||(k==SDLK_RETURN&&alt)){action(Op::Fullscreen);return;}
    if(k==SDLK_M){screenMusic();return;}
    if(k==SDLK_N){action(Op::EffectsToggle);return;}
    if(popup()){
        if(overlay==Overlay::Protocols){
            if(k==SDLK_F9||k==SDLK_ESCAPE||k==SDLK_SPACE)action(Op::Back);
            else if(k==SDLK_RETURN||k==SDLK_KP_ENTER)action(Op::ProtocolLearn);
            else if(k==SDLK_LEFT||k==SDLK_RIGHT)action(Op::ProtocolPick,(protocolSelection+(k==SDLK_LEFT?6:3))%9);
            else if(k==SDLK_UP||k==SDLK_DOWN)action(Op::ProtocolPick,protocolSelection/3*3+(protocolSelection+(k==SDLK_UP?2:1))%3);
            return;
        }
        if(overlay==Overlay::Pause&&k==SDLK_F1){action(Op::Guide);return;}
        if(overlay==Overlay::Pause&&k==SDLK_F2){action(campaign?Op::RetryMission:lesson?Op::LessonUndo:Op::SaveList);return;}
        if(overlay==Overlay::Help&&k==SDLK_TAB){action(Op::HelpTab);return;}
        if(overlay==Overlay::End){
            if(k==SDLK_RETURN||k==SDLK_KP_ENTER)action(campaign?(sim().winner==0?Op::NextMission:Op::RetryMission):lesson?(sim().winner==0?Op::PracticeBattle:Op::LessonUndo):Op::Confirm);
            if(k==SDLK_ESCAPE)action(Op::Confirm,1);
            return;
        }
        if(k==SDLK_ESCAPE||k==SDLK_F1||k==SDLK_SPACE||k==SDLK_F10)action(Op::Back);
        else if(k==SDLK_RETURN&&(overlay==Overlay::Return||overlay==Overlay::Restart))action(Op::Confirm);
        return;
    }
    if(page==Page::Models){
        if(k==SDLK_ESCAPE||k==SDLK_F3){action(Op::Back);return;}
        if(missionModel>=0){
            if(k==SDLK_RIGHT||k==SDLK_LEFT)action(Op::MissionModel,(missionModel+(k==SDLK_RIGHT?1:4))%5);
            if(k>=SDLK_1&&k<=SDLK_5)action(Op::MissionModel,int(k-SDLK_1));
            if(k==SDLK_SPACE&&missionModel!=1)action(Op::Paint);
            if(k==SDLK_F&&missionModel>=2)action(Op::Pose);
            return;
        }
        if(k==SDLK_RIGHT||k==SDLK_LEFT)action(Op::ShowModel,(ix(model)+kinds+(k==SDLK_RIGHT?1:-1))%kinds);
        if(k==SDLK_SPACE)action(Op::Paint);
        if(k==SDLK_F&&variantAvailable())action(Op::Pose);
        if(k==SDLK_TAB)action(Op::ViewFaction,int(rival(archiveFaction)));
        return;
    }
    if(cinematic()){
        if(k==SDLK_SPACE||k==SDLK_RETURN||k==SDLK_KP_ENTER)action(Op::SkipIntro);
        else if(k==SDLK_ESCAPE)action(Op::Pause);
        return;
    }
    if(k==SDLK_F1){action(Op::Guide);return;}
    if(k==SDLK_F10){action(Op::Tech);return;}
    if(k==SDLK_F3){action(Op::Archive);return;}
    if(k==SDLK_F4&&!alt&&(page==Page::Menu||sim().drill)){start(true);return;}
    if(page==Page::Menu){
        if(front==FrontPanel::Root&&k==SDLK_C){action(Op::MissionHub);return;}
        if(front==FrontPanel::Campaign){
            if(k==SDLK_LEFT||k==SDLK_RIGHT||k==SDLK_UP||k==SDLK_DOWN||k==SDLK_TAB)action(Op::ChapterPick,(chapterIndex+(k==SDLK_UP||k==SDLK_LEFT?2:1))%3);
            else if(k>=SDLK_1&&k<=SDLK_3)action(Op::ChapterPick,int(k-SDLK_1));
            else if(k==SDLK_RETURN||k==SDLK_KP_ENTER||k==SDLK_SPACE)action(Op::LaunchMission);
            else if(k==SDLK_ESCAPE)action(Op::Back);
            return;
        }
        if(front==FrontPanel::Root&&k==SDLK_T){action(Op::Tutorial);return;}
        if(front==FrontPanel::Root&&k==SDLK_P){action(Op::Online);return;}
        if(front==FrontPanel::Setup){
            int digit=k>=SDLK_0&&k<=SDLK_9?int(k-SDLK_0):k==SDLK_KP_0?0:
                      k>=SDLK_KP_1&&k<=SDLK_KP_9?int(k-SDLK_KP_1)+1:-1;
            if(digit>=0){
                editingFunds=true;
                if(fundDigits.size()<5)fundDigits+=wchar_t(L'0'+digit);
                return;
            }
            if(editingFunds){
                if(k==SDLK_BACKSPACE&&!fundDigits.empty())fundDigits.pop_back();
                if(k==SDLK_ESCAPE)editFunds(false);
                if(k==SDLK_RETURN||k==SDLK_KP_ENTER)editFunds();
                return;
            }
            if(k==SDLK_LEFT||k==SDLK_RIGHT){action(Op::SetFunds,(k==SDLK_LEFT?-1:1)*(shift?5000:500));return;}
        }
        if(k==SDLK_ESCAPE){action(Op::Back);return;}
        if(front==FrontPanel::Root||front==FrontPanel::Difficulty){
            if(k==SDLK_L&&front==FrontPanel::Root){watchPlayer(false);return;}
            if(k==SDLK_O&&front==FrontPanel::Root){action(Op::OpenReplay);return;}
            if(k==SDLK_UP||k==SDLK_DOWN){
                int count=front==FrontPanel::Root?int(std::size(mainActions)):int(duelChoices.size());
                menuCursor=(menuCursor+(k==SDLK_UP?count-1:1))%count;return;
            }
            if(k==SDLK_RETURN||k==SDLK_KP_ENTER||k==SDLK_SPACE){
                if(front==FrontPanel::Root)action(mainActions[menuCursor]);else action(Op::Level,duelChoices[menuCursor].id);
                return;
            }
        }
        if(front==FrontPanel::Load)return;
        if(k==SDLK_F12)action(Op::Spectate);
        else if(k==SDLK_V)action(Op::Blitz);
        else if(k==SDLK_P)action(Op::ProtocolSkirmish);
        else if(k==SDLK_F5)start(false,true);
        else if(k==SDLK_F6)start(false,true,false,true);
        else if(k==SDLK_F7)action(Op::Heroes);
        else if(k==SDLK_Q||k==SDLK_E){front=FrontPanel::Setup;action(Op::SetFaction,k==SDLK_E);}
        else if(k==SDLK_F8)action(Op::Coast);
        else if(k==SDLK_F9)start(false,true,true);
        else if(k==SDLK_RETURN||k==SDLK_SPACE)start();
        return;
    }
    if(k==SDLK_ESCAPE){
        if(mode!=Mode::Normal||drag!=Drag::None)cancelMode();
        else if(largeRadar)action(Op::MapSize);
        else action(Op::Pause);
        return;
    }
    if(campaign&&alt&&!ctrl&&k==SDLK_V){action(Op::CallFlight);return;}
    if(campaign&&campaign->north&&alt&&!ctrl&&k==SDLK_J){action(Op::NorthOrder);return;}
    if(campaign&&alt&&!ctrl&&k==SDLK_G){action(Op::FocusMission);return;}
    if(sim().blitz&&ctrl&&k==SDLK_R){action(Op::ToggleSupply);return;}
    if(!sim().drill&&k==SDLK_DELETE){if(!repeat)action(Op::Sell);return;}
    if(!sim().drill&&k==SDLK_F9){action(Op::Protocols);return;}
    if(!sim().drill&&alt&&!ctrl)for(int i=0;i<int(std::size(supportKeys));++i)if(k==supportKeys[i]){
        auto id=supportKey(force(0),i);
        if(validProtocol(id))action(Op::ProtocolAim,int(id));
        return;
    }
    if(k>=SDLK_KP_1&&k<=SDLK_KP_9){commandSquad(int(k-SDLK_KP_1)+1);return;}
    if(k==SDLK_KP_0){commandSquad(10);return;}
    if(k>=SDLK_0&&k<=SDLK_9){
        commandSquad(k==SDLK_0?10:int(k-SDLK_0));return;
    }
    if(!sim().drill&&k==SDLK_BACKSPACE&&ctrl){action(Op::UndoBuy);return;}
    if(!ctrl&&k==SDLK_BACKSPACE){
        int n=inputs().undoWaypoint(selected);
        message(n?L"已撤销最后一道待执行指令":L"没有可撤销的路点    ·    X 停止当前任务",n?1:0);
        return;
    }
    if(!sim().drill&&(k==SDLK_RETURN||k==SDLK_KP_ENTER)){action(Op::PlaceNext,shift?2:ctrl?1:0);return;}
    if(ctrl&&!alt){
        if(k==SDLK_H){cycleFactory(K::Base);return;}
        if(!sim().drill){
            if(k==SDLK_I){cycleFactory(K::Barracks);return;}
            if(k==SDLK_U){cycleFactory(K::Factory);return;}
            if(k==SDLK_J){cycleFactory(K::Shipyard);return;}
            if(k==SDLK_K){cycleFactory(K::Airfield);return;}
        }
    }
    if(k==SDLK_F4&&!alt&&!ctrl&&!sim().drill){
        if(lastTrained==K::None)message(L"先生产一个单位，F4 可重复下单");
        else purchase(lastTrained);
        return;
    }
    if(quickBuy(k))return;
    switch(k){
    case SDLK_PAGEUP:if(!sim().drill)action(Op::QueuePage,-1);break;
    case SDLK_PAGEDOWN:if(!sim().drill)action(Op::QueuePage,1);break;
    case SDLK_SPACE:action(Op::Pause);break;
    case SDLK_F2:action(Op::All);break;
    case SDLK_PERIOD:{
        Group idle;
        for(auto& u:sim().entities){
            if(!u.playerOwned()||!u.ready()||!militaryUnit(u.kind)||u.servicing()||u.order.type!=Act::Idle||
               !u.orders.empty()||u.target||u.occupied||sim().clock-u.lastHit<3)continue;
            if(transport(u.kind)&&sim().reservedSeats(u))continue;
            idle.push_back(u.id);
        }
        if(idle.empty())message(L"没有待命的作战单位");
        else{
            message(L"已选中待命部队",1);
            choose(std::move(idle),shift);
        }
        break;
    }
    case SDLK_F5:if(!sim().drill)action(Op::ShowContact);break;
    case SDLK_O:if(sim().impossible())action(Op::Radio);break;
    case SDLK_V:action(Op::SelectLanding);break;
    case SDLK_Y:action(Op::FindHero);break;
    case SDLK_Z:aimGlobal(K::Orbital);break;
    case SDLK_C:aimGlobal(K::Pulse);break;
    case SDLK_F6:action(Op::ChooseArm,1);break;
    case SDLK_F7:action(Op::ChooseArm,2);break;
    case SDLK_F8:action(Op::ChooseArm,3);break;
    case SDLK_L:action(Op::MapSize);break;
    case SDLK_J:action(Op::TrainTab,2);break;
    case SDLK_K:action(Op::TrainTab,3);break;
    case SDLK_H:action(Op::Home);break;
    case SDLK_A:action(alt?Op::Ground:Op::Advance);break;
    case SDLK_P:action(Op::Patrol);break;
    case SDLK_G:action(Op::Crush);break;
    case SDLK_D:action(Op::Hold);break;
    case SDLK_X:case SDLK_S:action(Op::Stop);break;
    case SDLK_F:action(Op::Activate);break;
    case SDLK_R:if(!repeat&&!sim().drill)action(Op::Repair);break;
    case SDLK_TAB:changeFocus();break;
    case SDLK_B:action(shift?Op::DefenseTab:Op::BuildTab);break;
    case SDLK_I:action(Op::TrainTab,4);break;
    case SDLK_U:action(Op::TrainTab);break;
    case SDLK_T:action(Op::Fit);break;
    case SDLK_EQUALS:case SDLK_KP_PLUS:zoom(1);break;
    case SDLK_MINUS:case SDLK_KP_MINUS:zoom(-1);break;
    default:break;
    }
}
void App::event(const SDL_Event& e){
    auto logical=[&](float x,float y){
        int mw=1,mh=1;SDL_GetWindowSize(window,&mw,&mh);
        return XY{x*w()/std::max(1,mw),y*h()/std::max(1,mh)};
    };
    switch(e.type){
    case SDL_EVENT_TEXT_INPUT:
        if(online&&e.text.text)onlineText(e.text.text);
        break;
    case SDL_EVENT_TEXT_EDITING:
        if(online&&online->field!=pvp::Field::None)
            online->composition=e.edit.text?pvp::wide(e.edit.text).substr(0,48):L"";
        break;
    case SDL_EVENT_QUIT:case SDL_EVENT_WINDOW_CLOSE_REQUESTED:quit=true;break;
    case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:display.resize(e.window.data1,e.window.data2);layout();break;
    case SDL_EVENT_WINDOW_FOCUS_LOST:
        resetInput();focused=false;mouseOutside=false;mouse={-30,-30};break;
    case SDL_EVENT_WINDOW_FOCUS_GAINED:focused=true;break;
    case SDL_EVENT_WINDOW_MOUSE_ENTER:mouseOutside=false;break;
    case SDL_EVENT_WINDOW_MOUSE_LEAVE:mouseOutside=true;if(drag==Drag::None)mouse={-20,-20};break;
    case SDL_EVENT_DROP_FILE:
        if(page==Page::Menu&&front==FrontPanel::Root&&e.drop.data){
            auto path=std::filesystem::path(reinterpret_cast<const char8_t*>(e.drop.data));
            auto ext=path.extension().wstring();
            if(!_wcsicmp(ext.c_str(),L".tfr")||!_wcsicmp(ext.c_str(),L".jsonl")){
                watchLog=std::move(path);watchRequested=true;
            }
        }
        break;
    case SDL_EVENT_MOUSE_MOTION:move(logical(e.motion.x,e.motion.y));break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
        move(logical(e.button.x,e.button.y));click(e.button.button,e.button.clicks==2);break;
    case SDL_EVENT_MOUSE_BUTTON_UP:move(logical(e.button.x,e.button.y));release(e.button.button);break;
    case SDL_EVENT_MOUSE_WHEEL:{
        auto amount=e.wheel.direction==SDL_MOUSEWHEEL_FLIPPED?-e.wheel.y:e.wheel.y;
        if(online&&(chatting()||online->phase==pvp::Phase::Lobby))
            online->scroll=bound(online->scroll+(amount>0?1:-1),0,std::max(0,int(online->lines.size())-1));
        else zoom(amount);
        break;
    }
    case SDL_EVENT_KEY_DOWN:case SDL_EVENT_KEY_UP:key(e.key.key,e.type==SDL_EVENT_KEY_DOWN,e.key.repeat);break;
    default:break;
    }
}
}

