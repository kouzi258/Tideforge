    J action(int s,const J& a){
        auto cmd=str(a,"cmd");
        auto actor=[&](){return lookup(s,integer(a,"actor",1,INT_MAX),true);};
        auto target=[&](){return lookup(s,integer(a,"target",1,INT_MAX),false);};
        auto at=[&](){return position(required(a,"at"),game.arena);};
        auto oreIndex=[&](){return integer(a,"mine",0,int(game.arena.mines.size())-1);};
        auto accepted=[](int n){
            must(n>0,"rejected","未执行，请检查单位类型、部署状态、冷却、目标和可达性");
            return J{{"ok",true},{"accepted",n}};
        };
        auto can=[](const std::wstring& reason){
            if(!reason.empty())throw Issue("requirement",utf8(reason));
        };
        if(cmd=="reinforce"){
            keys(a,{"cmd","enabled"});
            must(game.blitz,"wrong_mode","自动补兵仅用于巅峰决战");
            required(a,"enabled");
            game.autoReinforce[s]=flag(a,"enabled");
            return accepted(1);
        }
        if(cmd=="unlock"||cmd=="support"){
            if(cmd=="unlock")keys(a,{"cmd","protocol"});
            else keys(a,{"cmd","protocol","at"});
            auto code=str(a,"protocol");
            auto id=ProtocolId::Count;
            for(int n=0;n<protocolsPerSide;++n){
                auto key=protocolAt(game.factions[s],n);
                if(code==protocolSpec(key).code){id=key;break;}
            }
            must(validProtocol(id),"unknown_protocol","协议名称或阵营不匹配");
            if(cmd=="unlock"){
                const auto& t=game.protocols[s];
                must(!t.has(id),"already_learned","该协议已学习");
                must(t.parent(id),"prerequisite","需先学习本列上一项");
                must(t.points()>0,"no_points","可用协议点不足");
                return accepted(game.learnProtocol(s,id));
            }
            auto p=at();
            can(game.protocolIssue(s,id,p));
            return accepted(game.castProtocol(s,id,p));
        }
        if(cmd=="train"){
            keys(a,{"cmd","kind","actor"});
            K k=parseKind(a);
            Id b=a.contains("actor")?actor()->id:0;
            can(game.requirement(s,k,b));
            auto* producer=game.producer(s,k,b);
            must(producer&&(!b||b==producer->id),"wrong_producer","该建筑无法接单");
            auto result=accepted(game.train(s,k,b));
            result["actor"]=book[s].handle(producer->id);
            return result;
        }
        if(cmd=="place"||cmd=="wall"){
            keys(a,{"cmd","actor","at","end","kind"});
            auto* b=actor();
            K requested=a.contains("kind")?parseKind(a):cmd=="wall"?K::Wall:K::None;
            int slot=b->readyKit(requested);
            must(b->kind==K::Base&&b->ready()&&slot>=0,"not_ready","等待指定建筑预制完成");
            auto k=b->queue[slot].kind;
            P p=snapped(at());
            if(cmd=="wall"){
                must(k==K::Wall,"not_wall","请先预制围墙");
                P end=position(required(a,"end"),game.arena);
                for(auto pos:game.wallPlan(p,end))must(game.arena.inside(pos)&&siteVisible(s,k,pos),"no_vision","该位置不在视野内");
                return accepted(int(game.placeWall(b->id,p,end).size()));
            }
            must(!a.contains("end"),"unexpected_field","end");
            must(siteVisible(s,k,p),"no_vision","该位置不在视野内");
            can(game.site(s,k,p,0,true));
            return accepted(game.place(b->id,p,k)!=0);
        }
        if(cmd=="cancel"){
            keys(a,{"cmd","actor","index"});
            return accepted(game.cancel(actor()->id,integer(a,"index",0,9,0)));
        }
        if(cmd=="rally"){
            keys(a,{"cmd","actor","at","mine","advance"});
            auto* b=actor();
            bool resource=b->kind==K::Refinery;
            must(resource?!a.contains("at")&&!a.contains("advance"):!a.contains("mine"),"invalid_rally","矿场指定 mine，其他生产建筑指定 at");
            int index=resource?oreIndex():-1;
            return accepted(game.rally(b->id,resource?game.arena.mines[index].p:at(),index,flag(a,"advance")));
        }
        if(cmd=="clear_rally"||cmd=="repair"||cmd=="sell"){
            keys(a,{"cmd","actor"});
            auto* e=actor();
            if(cmd=="clear_rally"){
                must(productionSite(e->kind),"wrong_producer","需要生产建筑");
                game.clearRally(*e);return accepted(1);
            }
            return accepted(cmd=="repair"?game.repair(e->id):game.sell(e->id));
        }
        if(cmd=="use"){
            keys(a,{"cmd","actor","at","target"});
            auto* e=actor();
            auto aim=std::string_view(aiming(e->kind,e->faction));
            P pos=World::invalid;
            Id aimed=0;
            if(aim=="structure"){
                must(!a.contains("at"),"invalid_aim","请指定建筑 target");
                auto* t=target();
                can(game.engineerIssue(*e,*t));
                return accepted(game.give(std::span(&e->id,1),{Act::Engineer,t->p,t->id}));
            }
            if(aim=="enemy"){
                must(!a.contains("at"),"invalid_aim","请指定 target");
                auto* t=target();
                must(t->side==1-s,"invalid_aim","请选择可见敌人");
                pos=t->p;aimed=t->id;
            }else{
                must(!a.contains("target"),"invalid_aim","该技能无需 target");
                if(aim=="point"||(aim=="optional_point"&&a.contains("at")))pos=at();
                else must(!a.contains("at"),"invalid_aim","该技能无需坐标");
            }
            if(e->aimKind()!=AimKind::None&&pos!=World::invalid)can(game.skillIssue(*e,pos,aimed));
            if(game.use(e->id,pos,aimed))return accepted(1);
            must(e->ready(),"not_ready","该单位尚未就绪");
            must(e->cooldown<=0,"cooldown","技能尚在冷却");
            must(!e->silenced(),"silenced","武器被封锁");
            if(magazine(e->kind)&&e->flight!=Flight::Ready)throw Issue("rearming",utf8(game.flightStatus(*e)));
            return accepted(0);
        }
        keys(a,{"cmd","units","at","mine","target","queue"});
        auto& handles=required(a,"units");
        must(handles.is_array()&&!handles.empty()&&handles.size()<=maxUnits,"invalid_group","units 需要 1 至 100 个有效编号");
        Group units;
        for(const auto& v:handles){
            auto id=lookup(s,number(v,1,INT_MAX,"units"),true)->id;
            must(std::find(units.begin(),units.end(),id)==units.end(),"duplicate_id","编组内有重复单位");
            units.push_back(id);
        }
        bool queue=flag(a,"queue");
        if(cmd=="undo"){
            keys(a,{"cmd","units"});
            return accepted(game.undoWaypoint(units));
        }
        auto op=std::find(std::begin(orders),std::end(orders),cmd);
        must(op!=std::end(orders),"unknown_command",cmd);
        Act type=Act(op-std::begin(orders));
        bool pointTarget=formationMove(type)||type==Act::Ground||(type==Act::Crush&&!a.contains("target"));
        bool unitTarget=type==Act::Board||type==Act::Attack||type==Act::Garrison||type==Act::Engineer||
                        type==Act::Follow||(type==Act::Crush&&!pointTarget);
        must(pointTarget||unitTarget||type==Act::Hold||type==Act::Mine||type==Act::Idle,"unknown_command",cmd);
        must(a.contains("at")==pointTarget&&a.contains("target")==unitTarget&&a.contains("mine")==(type==Act::Mine),
             "invalid_aim","目标参数与指令不符");
        must(!queue||(type!=Act::Board&&type!=Act::Idle),"invalid_queue","该命令不能排队");
        Order o{type};
        if(pointTarget)o.dest=at();
        if(unitTarget){
            auto* t=target();
            o.target=t->id;o.dest=t->p;
            if(type==Act::Board)must(t->side==s&&transport(t->kind),"invalid_transport","请选择己方运输工具");
        }
        if(type==Act::Mine){
            o.mine=oreIndex();o.dest=game.arena.mines[o.mine].p;
        }
        return accepted(game.give(units,o,queue));
    }
