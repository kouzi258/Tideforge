#include "worker.inl"

const wchar_t* rivalTitle(Rival mode,int level){
    switch(mode){
        case Rival::Full:return L"不可能·全力";
        case Rival::Breaker:return L"破阵 Bot";
        case Rival::Rush:return L"疾潮 Bot";
        case Rival::Harbor:return L"远港 Bot";
        case Rival::Phoenix:return L"归潮 Bot";
        case Rival::Helm:return L"领航 Bot";
        default:return baseline(level).name;
    }
}
fs::path playerRoot(){
    auto base=replayRoot();return base.empty()?fs::path{}:base/L"Players";
}
fs::path latestPlayer(const fs::path& dir){
    std::error_code ec;
    fs::path best;auto newest=fs::file_time_type::min();
    for(fs::directory_iterator it(dir,ec),end;!ec&&it!=end;it.increment(ec)){
        if(it->path().extension()!=L".tfr"||!it->is_regular_file(ec))continue;
        auto stamp=it->last_write_time(ec);
        if(!ec&&stamp>newest){newest=stamp;best=it->path();}
    }
    return best;
}
static Config desktopConfig(const Game& g,Rival rival,bool fullProtocols){
    const char* id=script(rival)?"external":rival==Rival::Full?"impossible_full":baseline(g.difficulty).id;
    const char* opening=g.blitz?"standard":fullProtocols?"protocols":g.arsenal?"arsenal":g.heroes?"heroes":
        g.field?"field":g.coast?"coast":g.joint?"joint":"standard";
    Config config(J{{"opponent",id},{"human",true},{"mist",g.mist},{"opening",opening},
        {"policy",rival==Rival::Breaker?"Breaker":rival==Rival::Rush?"rush":rival==Rival::Harbor?"harbor":rival==Rival::Phoenix?"Phoenix":rival==Rival::Helm?"Helm":""},
        {"map",g.arena.large?"strait":"bay"},{"blitz",g.blitz},{"limit_seconds",playerLimit},
        {"faction",sideName(g.factions[0])},{"enemy_faction",sideName(g.factions[1])}});
    config.openingCash=g.openingCash;
    config.nativePlan=g.nativePlan;
        config.fieldScreen=g.fieldScreen;
    config.garrisonRace=g.garrisonRace;
    return config;
}
static fs::path orderFile(fs::path slot){slot+=L".orders";return slot;}
struct LiveMatch::Impl {
    Match sim;
    Rival mode;
    std::unique_ptr<DuelBot> bot;
    Journal journal;
    J pending=J::array(),replies=J::array(),before,beforeSample,batch;
    J samples=J::array();
    string states;
    int ticks=0,turns=0,actions=0,rejected=0;
    bool ended=false,botError=false;
    std::wstring message;
    Impl(Game& g,Rival rival,bool fullProtocols,bool record,const fs::path& folder,
         const fs::path& assets,const fs::path& python,const fs::path& saved,std::string_view botState):
        sim(desktopConfig(g,rival,fullProtocols),g),mode(rival){
        g.noExhibition=rival==Rival::Full;
        if(script(mode)){
            must(g.difficulty<0,"dual_control");
            bot=std::make_unique<DuelBot>();
            bot->start(python,assets,sim.cfg.policy);
            if(!botState.empty())restoreBot(parseMessage(botState));
        }
        if(!record)return;
        try{
            J labels=J::array({"玩家",utf8(rivalTitle(mode,g.difficulty))});
            if(saved.empty())journal.start(folder,sim.cfg,labels,g);
            else restore(saved,folder,labels);
            if(samples.empty())sample();
        }catch(...){failRecording();}
    }
    string botState(){
        if(!bot)return {};
        return J{{"books",J::array({sim.book[0].back,sim.book[1].back})},
                 {"prior",bot->prior},{"saved",bot->saveState()}}.dump();
    }
    void restoreBot(const J& meta){
        for(int s:{0,1}){
            auto& items=meta.at("books").at(s);
            must(items.is_array()&&items.size()<=100000&&items.at(0)==0,"invalid_link");
            sim.book[s]=Contacts{};
            for(size_t i=1;i<items.size();++i)sim.book[s].add(number(items.at(i),-1000000,1000000,"id"));
        }
        bot->prior=meta.at("prior");
        bot->loadState(sim,meta.at("saved"));
    }
    void failRecording()noexcept{
        journal.failed=true;journal.close();
        if(!journal.path.empty()){
            std::error_code ec;auto incomplete=journal.path;incomplete+=L".partial";
            fs::rename(journal.path,incomplete,ec);journal.path.clear();
        }
    }
    // Pause, speed and camera controls are not orders. Write a batch only at
    // a real input or a policy boundary, including the exact per-tick state.
    void flush(){
        if(!ticks)return;
        if(journal.open()){
            batch["states"]=std::move(states);batch["ticks"]=ticks;
            journal.write(batch);
        }
        ticks=0;states.clear();batch=nullptr;
    }
    J snapshot()const{
        auto& g=sim.game;
        J frame={{"tick",g.frame},{"seconds",double(g.frame)/ticksPerSecond},{"sides",J::array()}};
        for(int s:{0,1}){
            J units=J::object(),busy=J::object(),pieces=J::array();
            int value=0,air=0,aa=0,producers=0;
            for(auto& u:g.entities)if((u.alive||u.carrier)&&u.side==s){
                auto& n=units[name(u.kind)];n=n.is_null()?1:n.get<int>()+1;
                if(militaryUnit(u.kind))value+=u.unitCost();
                if(u.ready()){
                    if(flying(u.kind)&&(targets(u.kind,K::Base,u.faction)||targets(u.kind,K::Tank,u.faction)))++air;
                    if(targets(u.kind,K::Gunship,u.faction)||targets(u.kind,K::Bomber,u.faction))++aa;
                    if(u.kind==K::Airfield||u.kind==K::Barracks||u.kind==K::Factory||u.kind==K::Shipyard)++producers;
                }
                if(u.alive&&!u.carrier)pieces.push_back(J::array({u.id,name(u.kind),quant(u.p.x),quant(u.p.z),
                    int(std::round(100*u.ratio())),int(g.hasIntel(1-s,u)),int(u.faction)}));
                for(auto& job:u.queue){
                    auto& k=busy[name(job.kind)];k=k.is_null()?1:k.get<int>()+1;
                }
            }
            frame["sides"].push_back({{"side",s},{"tech",g.technology(s)},{"holdings",g.holdingCount(s)},
                {"economy",economy(g.sides[s])},{"launches",g.launches[s]},{"protocol_casts",g.protocols[s].casts},
                {"army_value",value},{"strike_aircraft",air},{"anti_air",aa},{"producers",producers},
                {"roster",std::move(units)},{"training",std::move(busy)},{"positions",std::move(pieces)}});
        }
        frame["stations"]=J::array();
        for(const auto& site:g.relays)if(site.alive)
            frame["stations"].push_back(J::array({quant(site.p.x),quant(site.p.z),site.side,serviceCode(site.service)}));
        return frame;
    }
    void sample(){
        if(!journal.open()||(!samples.empty()&&samples.back()["tick"]==sim.game.frame))return;
        samples.push_back(snapshot());
    }
    J chart()const{
        const auto& map=sim.game.arena;
        const auto& overview=map.overview();
        J rows=J::array(),mines=J::array(),types=J::object();
        for(int z=-map.halfZ;z<map.halfZ;z+=2){
            string row;
            for(int x=-map.halfX;x<map.halfX;x+=2)row+=char('0'+std::min<int>(3,overview[World::id(x,z)]));
            rows.push_back(std::move(row));
        }
        for(const auto& site:map.mines)mines.push_back(point(site.p));
        for(int i=0;i<kinds;++i){
            auto k=K(i);
            types[name(k)]=J::array({utf8(rule(k,Faction::Seawall).name),utf8(rule(k,Faction::Gale).name),
                command(k)?"hq":building(k)?tower(k)?"tower":"building":flying(k)?"air":ship(k)?"ship":infantry(k)?"foot":"armor"});
        }
        return {{"extent",J::array({map.halfX,map.halfZ})},{"rows",std::move(rows)},{"mines",std::move(mines)},{"types",std::move(types)}};
    }
    void report(const J& end){
        if(journal.path.empty()||journal.failed)return;
        J report={{"format","tideforge.player-review/1"},{"version",version},{"config",sim.cfg.json()},
            {"replay",utf8(journal.path.filename().wstring())},{"opponent",utf8(rivalTitle(mode,sim.game.difficulty))},
            {"result",end},{"player_actions",actions-int(pending.size())},{"bot_decisions",turns},{"chart",chart()},
            {"bot_rejected",rejected},{"bot_error",botError},{"sample_ticks",100},{"timeline",std::move(samples)}};
        auto path=journal.path;path.replace_extension(L".review.json");
        auto data=report.dump();
        {std::ofstream out(path,std::ios::binary);out<<data<<'\n';}
        // A standalone report may be shared as a single file. Escape literal
        // '<' even when importing archived data from a user-supplied save.
        const std::string_view page=playerReview,marker="__PLAYER_DATA__";
        const auto split=page.find(marker);
        if(split==std::string_view::npos)return;
        path=journal.path;path.replace_extension(L".review.html");
        std::ofstream html(path,std::ios::binary);html<<page.substr(0,split);
        for(size_t pos=0;pos<data.size();){
            size_t next=data.find('<',pos);
            html<<std::string_view(data).substr(pos,next-pos);
            if(next==std::string::npos)break;
            html<<"\\u003c";pos=next+1;
        }
        html<<page.substr(split+marker.size());
    }
    void finish()noexcept{
        if(ended)return;
        ended=true;
        try{
            if(journal.open()){
                flush();
                if(!sim.game.frame){
                    journal.close();std::error_code ec;
                    fs::remove(journal.path,ec);journal.path.clear();
                }else{
                    if(pending.empty())sample();
                    else if(!beforeSample.is_null())samples.push_back(std::move(beforeSample));
                    auto result=pending.empty()?finalData(sim):before;
                    journal.seal(result);
                    report(result);
                }
            }
        }catch(...){journal.failed=true;journal.close();}
        bot.reset();
    }
    // Keep the last complete simulation state if the user exits or restarts
    // while paused between an input event and the next simulation tick.
    ManualResult manual(const J& a){
        if(!journal.open())return applyManual(sim.game,a);
        if(pending.empty()){
            before=finalData(sim);
            if(sim.game.frame%100!=0)beforeSample=snapshot();
        }
        auto result=applyManual(sim.game,a);
        pending.push_back(a);replies.push_back(result.receipt());++actions;
        return result;
    }
    void step(){
        auto& g=sim.game;
        if(ended||g.winner>=0)return;
        if(!pending.empty()||g.frame%sim.cfg.decisionTicks()==0)flush();
        if(!ticks){
            J commands=J::array(),receipts;
            if(bot){
                if(g.frame%sim.cfg.decisionTicks()==0){
                    sim.identify();
                    try{
                        commands=bot->ordersFor(sim);
                    }catch(...){
                        botError=true;finish();return;
                    }
                    ++turns;
                }
                receipts=sim.apply(1,commands);
                for(auto& r:receipts)if(!r.value("ok",false))++rejected;
                if(g.frame%sim.cfg.decisionTicks()==0)bot->prior=receipts;
            }
            if(journal.open())batch={{"tick",g.frame},{"actions",std::move(pending)},{"results",std::move(replies)},
                {"enemy_actions",std::move(commands)},{"enemy_results",std::move(receipts)}};
            pending=J::array();replies=J::array();before=nullptr;beforeSample=nullptr;
            ++sim.decisions;
        }
        g.tick();
        ++ticks;
        if(journal.open())states+=std::format("{:016x}",replaySignature(g));
        if(g.frame%sim.cfg.decisionTicks()==0)sim.identify();
        if(g.frame%100==0)sample();
        if(g.winner>=0||g.frame>=playerLimit*ticksPerSecond)finish();
    }
    // Each save owns a copy of the recorded prefix. Loading it opens a new
    // film and never rewrites the original game. No executable path, action
    // interpreter or script contents are read from a save or from a replay.
    bool checkpoint(const fs::path& slot){
        if(!journal.open())return !journal.failed;
        flush();
        if(!journal.open())return false;
        auto dest=orderFile(slot),tmp=dest;tmp+=L".new";
        std::ofstream output(tmp,std::ios::binary|std::ios::trunc);
        J meta={{"signature",checksum(sim.game)},{"decisions",sim.decisions},{"trace",journal.trace.hex()},
            {"pending",pending},{"replies",replies},{"before",before},{"before_sample",beforeSample},{"actions",actions},{"turns",turns},{"rejected",rejected},
            {"samples",samples.size()}};
        output<<meta.dump()<<'\n';
        for(auto& row:samples)output<<row.dump()<<'\n';
        std::ifstream input(journal.path,std::ios::binary);
        output<<input.rdbuf();output.close();
        if(!output||!input||!MoveFileExW(tmp.c_str(),dest.c_str(),MOVEFILE_WRITE_THROUGH|MOVEFILE_REPLACE_EXISTING))return false;
        return true;
    }
    void restore(const fs::path& slot,const fs::path& dir,const J& labels){
        auto path=orderFile(slot);
        must(fs::file_size(path)<=maxJournal+maxJournalLine,"invalid_link");
        std::ifstream input(path,std::ios::binary);
        std::vector<char> buffer(maxJournalLine+2);
        std::string_view line;
        must(lineIn(input,buffer,line),"invalid_link");auto meta=parseMessage(line);
        must(str(meta,"signature")==checksum(sim.game),"save_mismatch");
        int count=integer(meta,"samples",0,sim.game.frame/100+2);
        for(int i=0;i<count;++i){
            must(lineIn(input,buffer,line),"invalid_link");auto row=parseMessage(line);
            must(integer(row,"tick",0,sim.game.frame)>=0&&row.contains("sides"),"invalid_link");
            samples.push_back(std::move(row));
        }
        must(lineIn(input,buffer,line),"invalid_link");auto header=parseMessage(line);
        auto revision=str(header,"version");
        bool prior=revision==priorVersion&&mode!=Rival::Phoenix;
        sim.cfg.fixedFunds=revision==fixedVersion||prior;
        sim.cfg.openingCash=sim.cfg.fixedFunds?priorOpeningCash:integer(header.at("config"),"starting_cash",minOpeningCash,maxOpeningCash,minOpeningCash);
        sim.game.openingCash=sim.cfg.openingCash;
        must(header.at("config")==sim.cfg.json()&&header.at("labels")==labels&&(revision==version||sim.cfg.fixedFunds),"save_mismatch");
        must(integer(header,"native_plan",0,Game::Aviation,0)==sim.game.nativePlan,"save_mismatch");
        must(flag(header,"garrison_race",false)==sim.game.garrisonRace,"save_mismatch");
        must(flag(header,"field_screen",false)==sim.game.fieldScreen,"save_mismatch");
        sim.cfg.preciseGround=sim.game.preciseGround=flag(header,"precise_ground",false)&&!sim.cfg.fixedFunds;
        sim.cfg.classicPace=sim.game.classicPace=prior;
        journal.start(dir,sim.cfg,labels,sim.game,str(header,"initial"));
        int frame=0,decisions=0;
        while(lineIn(input,buffer,line)){
            auto rec=parseMessage(line);
            must(integer(rec,"tick",0,sim.game.frame)==frame,"invalid_link");
            frame+=integer(rec,"ticks",1,maxAdvance);
            journal.write(rec);++decisions;
        }
        must(journal.open()&&frame==sim.game.frame&&meta.at("trace")==journal.trace.hex()&&
             meta.at("decisions")==decisions,"invalid_link");
        sim.decisions=decisions;
        pending=meta.at("pending");replies=meta.at("replies");before=meta.at("before");beforeSample=meta.at("before_sample");
        must(pending.is_array()&&replies.is_array()&&pending.size()==replies.size()&&pending.size()<=8192,"invalid_link");
        actions=integer(meta,"actions",0,INT_MAX);turns=integer(meta,"turns",0,INT_MAX);
        rejected=integer(meta,"rejected",0,INT_MAX);
    }
};
LiveMatch::LiveMatch(Game& game,Rival mode,bool protocols,bool record,const fs::path& folder,const fs::path& root,
                     const fs::path& python,const fs::path& saved,std::string_view botState)
    :impl(std::make_unique<Impl>(game,mode,protocols,record,folder,root,python,saved,botState)){}
LiveMatch::~LiveMatch(){finish();}
void LiveMatch::step(){impl->step();}
void LiveMatch::finish()noexcept{impl->finish();}
std::string LiveMatch::botState(){return impl->botState();}
bool LiveMatch::checkpoint(const fs::path& slot)noexcept try{return impl->checkpoint(slot);}catch(...){return false;}
bool LiveMatch::recording()const{return impl->journal.open();}
bool LiveMatch::failed()const{return impl->journal.failed;}
bool LiveMatch::botFailed()const{return impl->botError;}
bool LiveMatch::hasBot()const{return impl->bot!=nullptr;}
Rival LiveMatch::rival()const{return impl->mode;}
fs::path LiveMatch::path()const{return impl->journal.path;}
int LiveMatch::botDecisions()const{return impl->turns;}

ManualResult issue(const HumanOrders& input,const J& a){
    if(input.match)return input.match->impl->manual(a);
    return applyManual(input.game,a);
}
int HumanOrders::give(std::span<const Id> team,Order o,bool shift){
    J op={{"cmd",orders[int(o.type)]},{"units",Group(team.begin(),team.end())},{"at",exactPoint(o.dest)},{"queue",shift},{"mine",o.mine}};
    if(o.target)op["target"]=o.target;
    if(o.refinery)op["refinery"]=o.refinery;
    if(o.memory)op["memory"]=o.memory;
    return issue(*this,op).accepted;
}
int HumanOrders::board(std::span<const Id> team,Id target){
    return issue(*this,{{"cmd","board"},{"units",Group(team.begin(),team.end())},{"target",target}}).accepted;
}
int HumanOrders::undoWaypoint(std::span<const Id> team){
    return issue(*this,{{"cmd","undo_waypoint"},{"units",Group(team.begin(),team.end())}}).accepted;
}
bool HumanOrders::use(Id actor,P at,Id target){
    return issue(*this,{{"cmd","use"},{"actor",actor},{"at",exactPoint(at)},{"target",target}}).accepted!=0;
}
bool HumanOrders::train(int,K kind,Id actor){
    return issue(*this,{{"cmd","train"},{"kind",name(kind)},{"actor",actor}}).accepted!=0;
}
bool HumanOrders::cancel(Id actor,int index){
    return issue(*this,{{"cmd","cancel"},{"actor",actor},{"index",index}}).accepted!=0;
}
Id HumanOrders::place(Id actor,P at,K kind){
    auto r=issue(*this,{{"cmd","place"},{"actor",actor},{"at",exactPoint(at)},{"kind",name(kind)}});
    return r.created.empty()?0:r.created.front();
}
Group HumanOrders::placeWall(Id actor,P a,P b){
    return issue(*this,{{"cmd","wall"},{"actor",actor},{"at",exactPoint(a)},{"end",exactPoint(b)}}).created;
}
bool HumanOrders::rally(Id actor,P at,int depositId,bool advance){
    return issue(*this,{{"cmd","rally"},{"actor",actor},{"at",exactPoint(at)},{"mine",depositId},{"advance",advance}}).accepted!=0;
}
void HumanOrders::clearRally(Entity& b){issue(*this,{{"cmd","clear_rally"},{"actor",b.id}});}
bool HumanOrders::repair(Id actor){return issue(*this,{{"cmd","repair"},{"actor",actor}}).accepted!=0;}
bool HumanOrders::sell(Id actor){return issue(*this,{{"cmd","sell"},{"actor",actor}}).accepted!=0;}
bool HumanOrders::learnProtocol(int,ProtocolId id){
    return issue(*this,{{"cmd","unlock"},{"protocol",protocolSpec(id).code}}).accepted!=0;
}
bool HumanOrders::castProtocol(int,ProtocolId id,P at){
    return issue(*this,{{"cmd","support"},{"protocol",protocolSpec(id).code},{"at",exactPoint(at)}}).accepted!=0;
}
void HumanOrders::reinforce(bool enabled){issue(*this,{{"cmd","reinforce"},{"enabled",enabled}});}
void HumanOrders::squad(int slot,std::span<const Id> list,bool append){
    issue(*this,{{"cmd","squad"},{"slot",slot},{"units",Group(list.begin(),list.end())},{"append",append}});
}
void HumanOrders::link(Id actor,int slot){issue(*this,{{"cmd","link"},{"actor",actor},{"slot",slot}});}
