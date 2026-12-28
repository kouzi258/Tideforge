J seatQuery(Match& b,int s,const string& op,const J& a){
    if(op=="units")return b.listUnits(s,a);
    if(op=="inspect"){
        keys(a,{"match","side","actor"});
        return b.inspect(s,integer(a,"actor",1,INT_MAX));
    }
    if(op=="terrain"){
        keys(a,{"match","side","center","radius"});
        auto& map=b.game.arena;
        auto p=a.contains("center")?position(a.at("center"),map):map.bases[s];
        auto r=integer(a,"radius",1,48,10);
        auto data=gridData(b.game,p,r,r,s);
        data["tick"]=b.game.frame;
        return data;
    }
    if(op=="sites"){
        keys(a,{"match","side","kind","near","limit","radius","actor"});
        auto& map=b.game.arena;
        K k=parseKind(a);
        Entity* rig=nullptr;
        if(k==K::Base){
            rig=b.lookup(s,integer(a,"actor",1,INT_MAX),true);
            must(rig->kind==K::MCV&&rig->ready(),"not_ready","请指定己方可用的基地车");
        }else must(!a.contains("actor"),"unexpected_field","actor 仅用于 Base 展开选址");
        P near=a.contains("near")?position(a.at("near"),map):rig?rig->p:k==K::Shipyard?map.ports[s]:map.bases[s];
        return {{"tick",b.game.frame},{"sites",b.sites(s,k,near,integer(a,"limit",1,64,8),integer(a,"radius",1,64,26),rig?rig->id:0)}};
    }
    throw Issue("unknown_method",op);
}
struct Session {
    string token;
    unsigned sequence=0;
    std::unique_ptr<Match> battle;
    fs::path recordPath;
    std::unique_ptr<Journal> journal;
    std::unique_ptr<Playback> review;
    J final;
    void end(){
        if(journal&&journal->open()&&battle)journal->seal(finalData(*battle));
        review.reset();journal.reset();battle.reset();final=nullptr;
    }
    ~Session(){try{end();}catch(...){}}

    static string detail(const J& a,bool local){
        auto mode=str(a,"view",local?"full":"brief");
        must(mode=="brief"||mode=="full"||mode=="summary","unknown_view",mode);
        return mode;
    }
    J state(int s,const string& view){
        auto v=battle->observe(s,view);
        v["match"]=token;
        if(journal)journal->info(v);
        if(!final.is_null()){
            v["checksum"]=final["checksum"];v["showmanship"]=final["showmanship"];
            v["decisions"]=final["decisions"];
        }
        return v;
    }
    J dispatch(const string& op,const J& a,bool local){
        must(a.is_object(),"invalid_argument","需要 JSON 对象");
        if(op=="help"){
            keys(a,{"topic"});
            auto topic=str(a,"topic","quick");
            return {{"guide",helpChapter(topic)},{"version",version},{"topic",topic},{"topics",helpTopics()}};
        }
        if(op=="status"){
            keys(a,{});
            if(!battle)return {{"active",false}};
            return {{"active",!battle->done()},{"match",token},{"tick",battle->game.frame},{"config",battle->cfg.json()}};
        }
        if(op=="baselines"){keys(a,{});return baselines();}
        if(op=="rules")return queryRules(a);
        if(op=="new"){
            keys(a,{"opponent","map","starting_cash","blitz","faction","enemy_faction","replace","limit_seconds","view","record","labels"});
            must(local||!a.contains("labels"),"local_only","选手名称仅用于脚本比赛");
            Config c(a);
            auto view=detail(a,local);
            must(c.level>=0||local,"local_only","外部双脚本需通过本地比赛程序运行");
            must(flag(a,"replace")||!battle||battle->done(),"match_active","已有对局，重开请指定 replace=true");
            auto labels=a.value("labels",J::array({"Challenger",c.level<0?"Opponent":utf8(baseline(c.level).name)}));
            validateLabels(labels);
            auto fresh=std::make_unique<Match>(c);
            std::unique_ptr<Journal> next;
            if(flag(a,"record")){
                next=std::make_unique<Journal>();
                next->start(recordPath.empty()?replayRoot():recordPath,c,labels,fresh->game);
            }
            end();journal=std::move(next);battle=std::move(fresh);
            token="g"+std::to_string(++sequence);
            return state(0,view);
        }
        must(battle&&str(a,"match")==token,"no_match","会话不存在或已更换");
        auto& b=*battle;
        int s=integer(a,"side",0,local&&b.cfg.level<0?1:0,0);
        if(op=="close"){
            keys(a,{"match"});
            end();return {{"ok",true}};
        }
        if(op=="replay"){
            keys(a,{"match","tick","history","limit","offset"});
            must(b.done(),"match_active","本局结束后才能复盘");
            must(journal&&!journal->failed&&!journal->open(),"not_recorded","请在开局时启用 record");
            return ReplayReader::review(review,journal->path,final,a);
        }
        if(op=="observe"){
            keys(a,{"match","view","side"});
            return state(s,detail(a,local));
        }
        if(op=="units"||op=="inspect"||op=="terrain"||op=="sites")return seatQuery(b,s,op,a);
        if(op=="step"){
            keys(a,{"match","tick","ticks","actions","enemy_actions","view"});
            auto view=detail(a,local);
            must(integer(a,"tick",0,maxSeconds*ticksPerSecond)==b.game.frame,"stale_tick","请读取新状态，勿重复下令");
            must(!b.done(),"game_over","本局已结束");
            int ticks=integer(a,"ticks",1,maxAdvance,20);
            const J empty=J::array();
            auto& left=required(a,"actions");
            must(!a.contains("enemy_actions")||b.cfg.level<0,"not_external","无法操控陪练");
            auto& right=b.cfg.level<0?required(a,"enemy_actions"):empty;
            validateBatches(left,right);
            const int issuedAt=b.game.frame;
            J r0,r1;
            b.submit(left,right,r0,r1);
            string states;
            b.advance(ticks,journal&&journal->open()?&states:nullptr);
            if(journal&&journal->open())journal->write({{"tick",issuedAt},{"ticks",ticks},{"actions",left},{"enemy_actions",right},
                {"results",r0},{"enemy_results",r1},{"states",std::move(states)}});
            if(b.done()){
                final=finalData(b);
                if(journal)journal->seal(final);
            }
            J result=state(0,view);
            result["results"]=std::move(r0);
            if(b.cfg.level<0){
                result["other"]=state(1,view);
                result["other"]["results"]=std::move(r1);
            }
            return result;
        }
        throw Issue("unknown_operation",op);
    }
    J invoke(const string& op,const J& arg,bool local)try{
        J out=dispatch(op,arg,local);
        out["ok"]=true;
        return out;
    }catch(const Issue& e){return e.json();}
};
