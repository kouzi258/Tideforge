// Trusted post-match reader. Replay annotations are data, never executable
// scripts. Both views share the verified simulation and its original ID books.
struct ReplayReader {
    Playback::Impl& p;
    Match& match;
    Game& g;
    std::vector<SimEvent> pending;
    explicit ReplayReader(Playback& film):p(*film.impl),match(*p.sim),g(match.game){}
    ~ReplayReader(){g.audit=nullptr;}
    ReplayReader(const ReplayReader&)=delete;
    ReplayReader& operator=(const ReplayReader&)=delete;
    static J exact(P a){return J::array({a.x,a.z});}
    static J order(const Order& o){
        J r={{"cmd",orders[int(o.type)]},{"at",exact(o.dest)}};
        if(o.target)r["target"]=o.target;
        if(o.memory>0)r["seen_building"]=o.memory;
        if(o.memory<0)r["blind_fire_stopped"]=true;
        if(o.mine>=0)r["mine"]=o.mine;
        if(o.refinery)r["refinery"]=o.refinery;
        if(o.approach!=World::invalid)r["approach"]=exact(o.approach);
        return r;
    }
    J takeEvents(){
        J list=J::array();
        for(const auto& e:pending){
            J r={{"tick",e.tick},{"side",e.side},{"event",e.event}};
            if(e.actor)r["actor"]=e.actor;
            if(e.target)r["target"]=e.target;
            if(e.kind!=K::None)r["kind"]=name(e.kind);
            if(e.at!=World::invalid)r["at"]=exact(e.at);
            if(e.index>=0)r[std::string_view(e.event)=="cancel"?"queue_index":"mine"]=e.index;
            if(e.protocol)r["protocol"]=e.protocol;
            if(std::string_view(e.event)=="order")r["order"]=orders[int(e.order)];
            list.push_back(std::move(r));
        }
        pending.clear();return list;
    }
    J frame(){
        J row={{"type","frame"},{"tick",g.frame},{"seconds",double(g.frame)/ticksPerSecond},{"winner",g.winner},
            {"sides",J::array()},{"units",J::array()},{"shots",J::array()},{"warnings",J::array()},
            {"traps",J::array()},{"events",takeEvents()}};
        for(int s=0;s<2;++s){
            J data={{"side",s},{"faction",sideName(g.factions[s])},{"technology",g.technology(s)},
                    {"economy",economy(g.sides[s])},{"launches",g.launches[s]}};
            if(g.blitz){data["auto_reinforce"]=g.autoReinforce[s];data["economy"]["unlimited"]=true;}
            if(!g.legacy)data["last_seen_buildings"]=match.lastSeen(s);
            match.protocolStatus(data,s);
            row["sides"].push_back(std::move(data));
        }
        auto add=[&](const Entity& e){
            if(!e.alive&&!e.carrier)return;
            J data=match.record(e.side,e,!civic(e.kind),true);
            data["side"]=e.side;data["at"]=exact(e.p);
            data["hp"]=e.hp;data["facing"]=e.yaw;
            data["visible_to"]=J::array();
            for(int s=0;s<2;s++)if(g.hasIntel(s,e)||(e.carrier&&e.side==s))data["visible_to"].push_back(s);
            if(!building(e.kind)||tower(e.kind))data["current_order"]=order(e.order);
            if(!e.orders.empty()){
                auto& queue=data["pending_orders"]=J::array();
                for(const auto& o:e.orders)queue.push_back(order(o));
            }
            if(auto* relay=g.objective(e.id);relay&&civic(e.kind)){
                data["capture_side"]=relay->occupant;
                data["capture_work"]=relay->progress;
                data["contested"]=relay->contested;
            }
            if(e.hasRally)data["rally"]=exact(e.rally);
            row["units"].push_back(std::move(data));
        };
        for(const auto& e:g.entities)add(e);
        for(const auto& e:g.relays)add(e);
        for(const auto& e:g.houses)add(e);
        for(auto& s:g.shots)row["shots"].push_back({{"from",s.from},{"target",s.victim},{"side",s.side},
            {"start",exact(s.start)},{"end",exact(s.end)},{"ammo",hits[int(s.ammo)]},{"amount",s.amount},
            {"time",s.time},{"flight",s.flight},{"radius",s.radius},{"empowered",s.empowered}});
        for(auto& m:g.missions)row["warnings"].push_back({{"side",m.side},{"kind",name(m.kind)},{"at",exact(m.p)},
            {"source",m.source},{"start",m.start},{"duration",m.duration},{"target",m.tracked}});
        for(auto& t:g.traps)row["traps"].push_back({{"side",t.side},{"at",exact(t.p)},{"from",t.from},{"armed",t.armed}});
        return row;
    }
    J decision(){
        auto& record=p.batch;
        const int first=!match.cfg.human&&match.cfg.level<0?(match.decisions-1)%2:0;
        J cmds=J::array();
        for(int n=0;n<2;n++){
            int s=(first+n)%2;
            auto& actions=record.at(s?"enemy_actions":"actions");
            auto& receipts=record.at(s?"enemy_results":"results");
            auto worldId=[&](const J& h)->J{
                if(match.cfg.human&&!s)return h;
                if(!h.is_number_integer()||h.get<double>()<=0||h.get<double>()>2147483647.)return nullptr;
                auto id=match.book[s].resolve(h.get<int>());
                return id?J(id):J(nullptr);
            };
            for(size_t i=0;i<actions.size();i++){
                const J& a=actions[i];
                J out={{"side",s},{"index",i},{"action",a},{"result",receipts.at(i)}};
                if(a.contains("actor"))out["world_actor"]=worldId(a.at("actor"));
                if(a.contains("target"))out["world_target"]=worldId(a.at("target"));
                if(a.contains("units")&&a.at("units").is_array()){
                    auto& idsOut=out["world_units"]=J::array();
                    for(auto& h:a.at("units"))idsOut.push_back(worldId(h));
                }
                cmds.push_back(std::move(out));
            }
        }
        return {{"type","decision"},{"tick",record.at("tick")},{"priority",first},
            {"commands",std::move(cmds)},{"record",record}};
    }
    static J transition(J before,const J& batch,int seat,const J& after){
        return {{"observation",std::move(before)},{"actions",batch.at(seat?"enemy_actions":"actions")},
                {"results",batch.at(seat?"enemy_results":"results")},{"reward",after.at("reward")},
                {"next_observation",after},{"terminated",after.at("terminated")},{"truncated",after.at("truncated")}};
    }
    J header(int stride){
        return {{"type","header"},{"format",frameFormat},{"version",p.header.at("version")},{"tick_rate",ticksPerSecond},
            {"view","world"},{"replayable",true},{"stride",stride},{"labels",p.header.at("labels")},
            {"map",mapData(g.arena,true)},{"record",p.header}};
    }
    // Only a closed journal belonging to this stdio session is reviewable.
    // No client-provided paths. Verify once, then seek on a private simulation.
    static J review(std::unique_ptr<Playback>& player,const fs::path& file,J final,const J& args,bool localDump=false){
        if(!player||player->impl->stamp!=fs::last_write_time(file)){
            auto run=std::make_unique<Playback>(file);run->enableSeeking();
            while(run->tick()){}
            must(run->finished(),"incomplete","对局尚未写完");
            if(localDump)final=run->impl->stats;
            must(run->impl->stats==final,"simulation_mismatch","录像和终局不一致");
            player=std::move(run);
        }
        int total=final.at("tick").get<int>();
        int tick=integer(args,"tick",0,total);
        int from=std::max(0,tick-integer(args,"history",0,200,0));
        int limit=integer(args,"limit",1,64,24);
        int offset=integer(args,"offset",0,100000,0);
        auto& stream=*player->impl;
        stream.restore(std::max(0,from-1),true);
        ReplayReader reader(*player);
        auto& game=reader.g;
        J commands=J::array();
        for(;;){
            if(game.frame==tick)break;
            if(game.frame>=from)game.audit=&reader.pending;
            if(!stream.left){
                must(stream.fetch(),"incomplete","目标帧不可用");
                if(game.frame>=from)reader.collect(commands);
            }
            if(game.frame+1>=from)game.audit=&reader.pending;
            stream.step();
            must(reader.pending.size()<16384,"review_too_large","请缩短 history");
        }
        auto frame=reader.frame();
        if(tick<total&&!stream.left&&stream.fetch())reader.collect(commands);
        auto& items=frame["units"];int count=int(items.size());
        if(localDump)limit=count;
        J page=J::array();
        for(int i=offset;i<std::min(offset+limit,count);++i)page.push_back(std::move(items[i]));
        items=std::move(page);
        J data={{"frame",std::move(frame)},{"unit_count",count},{"from_tick",from},{"tick",tick},
            {"next_offset",offset+limit<count?J(offset+limit):J(nullptr)},{"view","world"},
            {"commands",std::move(commands)},{"verified_ticks",total},{"checksum",final.at("checksum")}};
        must(localDump||data.dump().size()<maxLine/3,"review_too_large","请减小 history 或 limit");
        return data;
    }
    void collect(J& out){
        auto row=decision();
        for(auto& cmd:row["commands"]){
            cmd["tick"]=row.at("tick");
            out.push_back(std::move(cmd));
        }
        must(out.size()<4096,"review_too_large","请缩短 history");
    }
    void writeData(int seat,int stride){
        must(seat!=1||match.cfg.level<0,"native_seat","内置陪练没有脚本观测，请选 world 查看其实际指令");
        Trace data;
        std::uint64_t bytes=0;
        auto emit=[&](J row,bool snapshot=false,bool finish=false){
            if(snapshot)row.erase("type");
            string line=row.dump();
            if(snapshot)line.insert(1,"\"type\":\"frame\",");
            must(line.size()<=maxFrameLine,"oversized","单条回放记录过长，请降低采样间隔");
            line+='\n';bytes+=line.size();
            must(bytes<maxFrameFile,"oversized","数据超出文件限制，请增大采样间隔");
            if(!finish&&seat<0)data.update(line);
            std::cout.write(line.data(),std::streamsize(line.size()));
            must(bool(std::cout),"write_failed","写入失败");
        };
        J before;
        int sampled=0;
        if(seat<0){
            g.audit=&pending;
            emit(header(stride));emit(frame(),true);
        }else if(!match.cfg.human||seat!=1)before=match.observe(seat,"full");
        if(seat==1&&match.cfg.human){
            // A human can issue multiple orders between script decisions.
            // Capture the actual pre-policy observation *after* human input
            // on that tick. Do not turn intermediate clicks into bot turns.
            J now,last;
            p.redObservation=&now;
            while(p.fetch()){
                if(g.frame%match.cfg.decisionTicks()==0){
                    if(!last.is_null()){
                        now["results"]=last.at("enemy_results");
                        emit(transition(std::move(before),last,seat,now));
                    }
                    before=std::move(now);last=p.batch;
                }
                while(p.left)p.step();
            }
            p.redObservation=nullptr;
            if(!last.is_null()){
                match.identify();
                auto after=match.observe(seat,"full");
                after["results"]=last.at("enemy_results");
                if(match.done()){
                    auto final=finalData(match);
                    for(auto field:{"checksum","showmanship","decisions"})after[field]=final.at(field);
                }
                emit(transition(std::move(before),last,seat,after));
            }
        }
        while(!p.finished&&p.fetch()){
            if(seat<0)emit(decision());
            while(p.left){
                p.step();
                if(seat<0&&g.frame%stride==0){emit(frame(),true);sampled=g.frame;}
                else if(pending.size()>=2048)emit({{"type","events"},{"tick",g.frame},{"events",takeEvents()}});
            }
            if(seat>=0){
                auto after=match.observe(seat,"full");
                // A live bot sees the preceding command receipts in its next
                // observation. Session tokens and paths are transport metadata.
                after["results"]=p.batch.at(seat?"enemy_results":"results");
                if(match.done()){
                    auto final=finalData(match);
                    for(auto field:{"checksum","showmanship","decisions"})after[field]=final.at(field);
                }
                emit(transition(std::move(before),p.batch,seat,after));
                before=std::move(after);
            }
        }
        must(p.finished,"incomplete","请等待对局写入完成");
        if(seat<0){
            g.audit=nullptr;
            if(sampled!=g.frame)emit(frame(),true);
            J end={{"end",p.stats},{"trace",p.trace.hex()}};
            emit({{"type","end"},{"data_trace",data.hex()},{"record",std::move(end)}},false,true);
        }
        std::cout.flush();must(bool(std::cout),"write_failed","写入失败");
    }
};
int replayAt(const fs::path& file,const string& tick,const string& history)try{
    auto parse=[](const string& s){
        int n=0;
        auto [end,error]=std::from_chars(s.data(),s.data()+s.size(),n);
        must(error==std::errc{}&&end==s.data()+s.size()&&n>=0,"invalid_integer","帧号必须是非负整数");
        return n;
    };
    std::unique_ptr<Playback> player;
    auto row=ReplayReader::review(player,file,nullptr,J{{"tick",parse(tick)},{"history",parse(history)}},true);
    std::cout<<row.dump()<<'\n';return 0;
}catch(const Issue& e){
    std::cerr<<e.json().dump(-1,' ',false,J::error_handler_t::replace)<<'\n';return 1;
}catch(const std::exception&){
    std::cerr<<"{\"ok\":false,\"error\":\"invalid_recording\"}\n";return 1;
}
int replayData(const fs::path& file,const string& view,const string& interval)try{
    int stride=1;
    auto [ptr,ec]=std::from_chars(interval.data(),interval.data()+interval.size(),stride);
    must(ec==std::errc{}&&ptr==interval.data()+interval.size()&&stride>=1&&stride<=200,
         "invalid_stride","每 1 至 200 帧采样一次");
    must(view=="world"||view=="blue"||view=="red","invalid_view","选择 world、blue 或 red");
    must(view=="world"||stride==1,"invalid_stride","单方训练样本按指令回合导出");
    _setmode(_fileno(stdout),_O_BINARY);
    Playback player(file);
    ReplayReader reader(player);
    reader.writeData(view=="world"?-1:view=="blue"?0:1,stride);
    return 0;
}catch(const Issue& e){
    std::cerr<<e.json().dump(-1,' ',false,J::error_handler_t::replace)<<'\n';return 1;
}catch(const std::exception&){
    std::cerr<<"{\"ok\":false,\"error\":\"invalid_recording\"}\n";return 1;
}
