#include "arena/live.hpp"
#include "save.hpp"
#include <iostream>
#include <fstream>
#include <stdexcept>
#include <windows.h>

using namespace forge;
using namespace forge::arena;
namespace fs=std::filesystem;
static void require(bool ok,const char* what){if(!ok)throw std::runtime_error(what);}
static void verify(const fs::path& file,int frames,std::uint64_t expected,bool scriptMode){
    require(fs::is_regular_file(file),"missing file");
    auto review=file;review.replace_extension(L".review.json");
    require(fs::file_size(review)>100,"missing review");
    auto html=file;html.replace_extension(L".review.html");
    require(fs::file_size(html)>fs::file_size(review),"missing review page");
    Playback playback(file);
    playback.enableSeeking();
    require(playback.label(0)==L"玩家","not a human match");
    while(playback.tick()){}
    require(playback.finished()&&playback.game().frame==frames,"unexpected last frame");
    require(replaySignature(playback.game())==expected,"different state");
    if(scriptMode)require(playback.commands(1)>0,"no policy actions");
    if(frames>120){
        playback.prepareSeek(41);
        while(playback.tick()){}
        require(playback.finished()&&replaySignature(playback.game())==expected,"seek drift");
    }
}
static void scenario(const fs::path& dir,Rival mode,bool blitz,fs::path root,fs::path python,bool mist=true){
    auto g=std::make_unique<Game>(script(mode)?-1:3,mist,false,false,!blitz,false,false,
                  blitz?Faction::Gale:Faction::Seawall,blitz?Faction::Seawall:Faction::Gale,false,false,blitz);
    if(blitz)g->prepareSquads();
    else if(mode==Rival::Helm)g->fundOpening(11333);
    LiveMatch live(*g,mode,false,true,dir,root,python);
    require(live.recording()&&live.hasBot()==script(mode),"recording");
    HumanOrders player{*g,&live};
    auto advance=[&](int frames){
        for(int i=0;i<frames;++i){
            int at=g->frame;live.step();g->sounds.clear();
            require(!live.botFailed()&&g->frame==at+1,"advance");
        }
    };
    if(blitz){
        player.reinforce(false);
        auto* soldier=g->first(0,K::Tank);require(soldier!=nullptr,"tank opener");
        Group group{soldier->id};
        player.squad(6,group,false);
        require(player.give(group,{Act::Move,soldier->p+P{2.5f,.75f}})==1,"move");
        player.give(group,{Act::Advance,soldier->p+P{5.f,2.375f}},true);
        player.undoWaypoint(group);
        player.reinforce(true);
        advance(41);
        auto* factory=g->first(0,K::Factory);require(factory!=nullptr,"factory opener");
        player.rally(factory->id,factory->p+P{8,0},-1,true);
        player.link(factory->id,6);
        player.clearRally(*factory);
    }else{
        auto* car=g->first(0,K::MCV);
        require(car&&player.use(car->id),"deploy");
        advance(108);
        auto* hq=g->first(0,K::Base);require(hq,"hq");
        if(script(mode))require(g->first(1,K::Base)!=nullptr,"script failed to deploy");
        const Id yard=hq->id;
        require(player.train(0,K::Plant,yard),"plant");
        require(player.cancel(yard,0),"cancel");
        require(player.train(0,K::Plant,yard),"replace");
        for(int i=0;i<600&&g->find(yard)->readyKit(K::Plant)<0;++i)advance(1);
        require(g->find(yard)->readyKit(K::Plant)>=0,"kit");
        Id placed=0;
        for(int z=-10;z<=10&&!placed;++z)for(int x=-10;x<=10&&!placed;++x){
            P at=g->find(yard)->p+P{float(x),float(z)};
            if(g->site(0,K::Plant,at).empty())placed=player.place(yard,at,K::Plant);
        }
        require(placed,"place");
        advance(86);
        require(player.sell(placed),"sell live");
    }
    advance(67);
    if(script(mode))require(live.botDecisions()>3,"script cadence");
    if(mode==Rival::Phoenix||mode==Rival::Helm)require(live.botDecisions()==(g->frame+1)/2,"0.1 second cadence");
    auto slot=dir/(blitz?L"决战.tfs":L"实战.tfs");
    BookMark mark;mark.rival=int(mode);mark.centre=g->arena.bases[0];
    auto hq=g->first(0,K::Base);require(hq,"base at save");
    player.squad(9,Group{hq->id},false); // save between an order and the next tick
    mark.botState=live.botState();
    require(script(mode)==!mark.botState.empty(),"missing state");
    require(writeSave(slot,*g,mark,true),"write save");
    require(live.checkpoint(slot),"checkpoint");
    auto copy=readSave(slot);
    require(copy.game!=nullptr,"slot load");
    require(copy.book.rival==int(mode),"opponent changed");
    if(mode==Rival::Helm&&!blitz)require(copy.game->openingCash==11333,"opening funds changed");
    require(replaySignature(*copy.game)==replaySignature(*g),"save fidelity");
    advance(92);auto branchPoint=replaySignature(*g);
    auto continuedBot=live.botState();advance(42);
    auto state=replaySignature(*g);int end=g->frame;
    player.squad(9,{},false); // pause + exit, do not invent a tick
    live.finish();live.finish();
    require(!live.failed(),"end");
    verify(live.path(),end,state,script(mode));
    {
        LiveMatch resumed(*copy.game,mode,false,true,dir,root,python,slot,copy.book.botState);
        require(resumed.recording()&&resumed.path()!=live.path(),"resume recording");
        for(int i=0;i<92;++i){resumed.step();copy.game->sounds.clear();}
        require(!resumed.botFailed(),"resume script");
        require(replaySignature(*copy.game)==branchPoint,"reloaded branch simulation differs");
        require(resumed.botState()==continuedBot,"policy memory differs after reload");
        resumed.finish();
        verify(resumed.path(),copy.game->frame,replaySignature(*copy.game),script(mode));
        require(latestPlayer(dir)==resumed.path(),"latest");
    }
    std::cout<<"ok mode="<<int(mode)<<" blitz="<<blitz<<" ticks="<<end<<" decisions="<<live.botDecisions()<<'\n';
}
// A sustained session uses desktop orders and the real installed worker.
// No scoring, optimization, training, or production changes happen here.
static void continuity(const fs::path& dir,const fs::path& root,const fs::path& python,Rival policy=Rival::Breaker){
    auto p=std::make_unique<Game>(-1,true,false,false,false,false,false,Faction::Seawall,Faction::Gale,false,false,true);
    auto& g=*p;g.prepareSquads();
    LiveMatch live(g,policy,false,true,dir,root,python);
    HumanOrders player{g,&live};
    auto slot=dir/L"combat.tfs";BookMark mark;mark.rival=int(policy);mark.centre=g.arena.bases[0];
    auto until=[&](int tick){
        while(g.frame<tick&&g.winner<0){
            live.step();g.sounds.clear();
            require(!live.botFailed()&&g.frame>0,"lost opponent in combat");
        }
    };
    auto wave=[&]{
        auto army=g.military(0);
        if(!army.empty())player.give(army,{Act::Advance,g.arena.bases[1]});
    };
    wave();until(427);
    require(g.winner<0&&live.recording(),"early interruption");
    mark.botState=live.botState();
    require(writeSave(slot,g,mark,true)&&live.checkpoint(slot),"combat checkpoint");
    until(981);
    auto compare=g.frame;auto signature=replaySignature(g);auto second=live.botState();
    {
        auto loaded=readSave(slot);
        require(loaded.game!=nullptr,"combat load");
        LiveMatch branch(*loaded.game,policy,false,true,dir,root,python,slot,loaded.book.botState);
        while(loaded.game->frame<compare&&loaded.game->winner<0){
            branch.step();loaded.game->sounds.clear();
            require(!branch.botFailed(),"combat reconnect");
        }
        require(replaySignature(*loaded.game)==signature&&branch.botState()==second,"combat branch divergence");
        branch.finish();verify(branch.path(),compare,signature,true);
    }
    while(g.winner<0&&g.frame<(policy==Rival::Phoenix?1850:4800)){wave();until(g.frame+231);}
    live.finish();
    verify(live.path(),g.frame,replaySignature(g),true);
    require(g.sides[0].losses+g.sides[1].losses>0,"missing contact");
    std::cout<<"combat continuation verified to tick "<<g.frame<<" with "<<live.botDecisions()<<" policy calls\n";
}
int wmain(int argc,wchar_t** argv)try{
    fs::path dir=fs::current_path()/L"duel_smoke"/(L"QA-"+std::to_wstring(GetCurrentProcessId()));
    if(argc==4&&std::wstring_view(argv[3])==L"--combat")continuity(dir,argv[1],argv[2]);
    else if(argc==4&&std::wstring_view(argv[3])==L"--rapid")continuity(dir,argv[1],argv[2],Rival::Phoenix);
    else if(argc==3){
        scenario(dir,Rival::Breaker,false,argv[1],argv[2]);
        scenario(dir,Rival::Breaker,true,argv[1],argv[2]);
        scenario(dir,Rival::Phoenix,false,argv[1],argv[2]);
        scenario(dir,Rival::Phoenix,true,argv[1],argv[2]);
        scenario(dir,Rival::Helm,false,argv[1],argv[2]);
        scenario(dir,Rival::Helm,true,argv[1],argv[2]);
        scenario(dir,Rival::Rush,false,argv[1],argv[2]);
        scenario(dir,Rival::Harbor,false,argv[1],argv[2]);
    }else{
        scenario(dir,Rival::Full,false,{},{});
        scenario(dir,Rival::Native,true,{},{});
        scenario(dir,Rival::Native,false,{},{},false);
        auto g=std::make_unique<Game>();
        LiveMatch off(*g,Rival::Native,false,false,dir,{},{});
        require(!off.recording()&&off.path().empty(),"record off");
        LiveMatch empty(*g,Rival::Native,false,true,dir,{},{});
        auto blank=empty.path();empty.finish();
        require(!fs::exists(blank),"empty replay");
    }
    return 0;
}catch(const std::exception& e){std::cerr<<"duel: "<<e.what()<<'\n';return 1;}
