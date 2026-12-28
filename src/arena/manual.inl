// The desktop controller records semantic orders at native precision. Replay
// calls this exact dispatcher. No raw input events or screen coordinates enter a film.
struct ManualResult {
    int accepted=0;
    Group created;
    ManualResult(int n=0):accepted(n){}
    J receipt()const{
        J out={{"ok",accepted>0},{"accepted",accepted}};
        if(!created.empty())out["created"]=created;
        return out;
    }
};
J exactPoint(P p){return J::array({p.x,p.z});}
P rawPoint(const J& data,const char* key="at"){
    const auto& p=required(data,key);
    must(p.is_array()&&p.size()==2&&p[0].is_number()&&p[1].is_number(),"invalid_point");
    auto x=p[0].get<double>(),z=p[1].get<double>();
    must(std::abs(x)<=4096&&std::abs(z)<=4096,"invalid_point");
    return {float(x),float(z)};
}
ManualResult applyManual(Game& g,const J& a){
    const auto cmd=str(a,"cmd");
    auto id=[&](const char* key){return integer(a,key,-1000000,1000000,0);};
    auto owner=[&](Id i){auto* u=g.find(i);return u&&!u->side;};
    auto team=[&](){
        const auto& items=required(a,"units");
        must(items.is_array()&&items.size()<=4096,"invalid_group");
        Group out;
        for(auto& item:items){
            auto n=number(item,-1000000,1000000,"units");
            if(owner(n))out.push_back(n);
        }
        return out;
    };
    if(cmd=="squad"){
        auto slot=integer(a,"slot",1,squadCount);auto bit=squadBit(slot);
        auto list=team();
        if(!flag(a,"append"))for(auto& e:g.entities)if(e.side==0){
            e.groups&=~bit;
            if(e.reinforce==slot)e.reinforce=0;
        }
        for(auto k:list)g.find(k)->groups|=bit;
        return 1;
    }
    if(cmd=="reinforce"){
        if(!g.blitz)return 0;
        g.autoReinforce[0]=flag(a,"enabled");return 1;
    }
    if(cmd=="unlock"||cmd=="support"){
        auto code=str(a,"protocol");
        for(int n=0;n<protocolCount;n++){
            auto key=ProtocolId(n);
            if(code==protocolSpec(key).code)return cmd=="unlock"?g.learnProtocol(0,key):g.castProtocol(0,key,rawPoint(a));
        }
        throw Issue("invalid_protocol",code);
    }
    if(cmd=="undo_waypoint")return g.undoWaypoint(team());
    if(cmd=="board")return g.board(team(),id("target"));
    if(cmd=="train"){
        auto actor=id("actor");
        return (!actor||owner(actor))&&g.train(0,parseKind(a),actor);
    }
    if(a.contains("units")){
        auto list=team();
        Act op=Act::Idle;bool known=false;
        for(Act t:{Act::Idle,Act::Move,Act::Advance,Act::Attack,Act::Hold,Act::Crush,Act::Mine,Act::Engineer,
                   Act::Follow,Act::Patrol,Act::Garrison,Act::Ground})if(cmd==orders[int(t)]){op=t;known=true;break;}
        must(known,"invalid_order");
        Order order{op,rawPoint(a),id("target"),integer(a,"mine",-1,int(g.arena.mines.size())-1)};
        order.refinery=id("refinery");order.memory=id("memory");
        must(!order.memory||op==Act::Ground,"invalid_memory");
        if(op==Act::Mine)must(order.mine>=0,"invalid_mine");
        if(op==Act::Garrison||op==Act::Follow||op==Act::Attack||op==Act::Engineer)
            must(order.target!=0,"invalid_target");
        return g.give(list,order,flag(a,"queue"));
    }
    auto actor=id("actor");auto* unit=g.find(actor);
    if(!unit||unit->side!=0)return 0;
    if(cmd=="use")return g.use(actor,rawPoint(a),id("target"));
    if(cmd=="cancel")return g.cancel(actor,integer(a,"index",0,99));
    if(cmd=="repair")return g.repair(actor);
    if(cmd=="sell")return g.sell(actor);
    if(cmd=="clear_rally"){g.clearRally(*unit);return 1;}
    if(cmd=="rally")return g.rally(actor,rawPoint(a),integer(a,"mine",-1,int(g.arena.mines.size())-1),flag(a,"advance"));
    if(cmd=="link"){
        if(!productionSite(unit->kind))return 0;
        unit->reinforce=integer(a,"slot",0,squadCount);return 1;
    }
    if(cmd=="place"){
        auto k=parseKind(a);
        must(building(k),"invalid_structure");
        auto placed=g.place(actor,rawPoint(a),k);
        ManualResult r(placed?1:0);if(placed)r.created.push_back(placed);return r;
    }
    if(cmd=="wall"){
        ManualResult r;
        r.created=g.placeWall(actor,rawPoint(a),rawPoint(a,"end"));
        r.accepted=int(r.created.size());return r;
    }
    throw Issue("invalid_order",cmd);
}
