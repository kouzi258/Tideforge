    // A bounded context view for model turns. All IDs still refer to the
    // same contacts as the full observation. No mutable "last seen" cache.
    void summarize(J& obs)const{
        J groups=J::object(),queues=J::array();
        for(const char* key:{"own","enemy","neutral"}){
            J team=J::object();
            std::map<string,P> sum;
            for(auto& e:obs.at(key)){
                auto k=e.at("kind").get<string>();
                auto& group=team[k];
                group["ids"].push_back(e.at("id"));
                sum[k]+=P{e.at("at")[0].get<float>(),e.at("at")[1].get<float>()};
                if(!e.at("ready").get<bool>())group["unready"].push_back(e.at("id"));
                if(e.at("hp").get<double>()<.45*e.at("max_hp").get<double>())group["wounded"].push_back(e.at("id"));
                if(e.contains("order")&&e.at("order")=="stop"&&!e.contains("engaged"))group["idle"].push_back(e.at("id"));
                if(e.contains("engaged"))group["engaged"].push_back(e.at("id"));
                if(e.contains("queue")&&!e.at("queue").empty()){
                    queues.push_back({{"actor",e.at("id")},{"head",e.at("queue").front()},{"length",e.at("queue").size()}});
                }
            }
            for(auto& [k,value]:team.items()){
                value["center"]=point(sum.at(k)/float(value.at("ids").size()));
            }
            groups[key]=std::move(team);
            obs.erase(key);
        }
        obs["groups"]=std::move(groups);
        obs["production"]=std::move(queues);
        obs.erase("mines"); // Static public data, available through arena_rules/map.
    }
    J listUnits(int s,const J& a)const{
        keys(a,{"match","side","team","ids","kind","near","radius","limit","offset"});
        auto team=str(a,"team","own");
        must(team=="own"||team=="enemy"||team=="neutral","unknown_team",team);
        int owner=team=="own"?s:team=="enemy"?1-s:-1;
        std::set<int> filter;
        if(a.contains("ids")){
            auto& given=a.at("ids");
            must(given.is_array()&&!given.empty()&&given.size()<=100,"invalid_group","需要 1..100 个编号");
            for(auto& id:given)filter.insert(number(id,1,INT_MAX,"ids"));
        }
        auto k=a.contains("kind")?parseKind(a,true):K::None;
        auto origin=a.contains("near")?position(a.at("near"),game.arena):game.arena.bases[s];
        auto radius=integer(a,"radius",1,1000,1000);
        auto limit=integer(a,"limit",1,64,16);
        auto firstRow=integer(a,"offset",0,1000000,0);
        std::vector<const Entity*> units;
        auto visit=[&](const Entity& e){
            if(e.side!=owner||(!game.hasIntel(s,e)&&!(e.carrier&&e.side==s)))return;
            if(k!=K::None&&e.kind!=k)return;
            if(!filter.empty()&&!filter.contains(book[s].handle(e.id)))return;
            if(close(origin,e.p,float(radius)))units.push_back(&e);
        };
        for(auto& e:game.entities)visit(e);
        for(auto& e:game.houses)visit(e);
        for(auto& e:game.relays)visit(e);
        std::stable_sort(units.begin(),units.end(),[&](auto* x,auto* y){return norm2(x->p-origin)<norm2(y->p-origin);});
        J list=J::array();
        for(int i=firstRow;i<std::min(firstRow+limit,int(units.size()));++i)list.push_back(record(s,*units[i],true));
        return {{"tick",game.frame},{"team",team},{"total",units.size()},{"units",std::move(list)}};
    }
    J inspect(int s,int actor){
        auto& u=*lookup(s,actor,true);
        J contacts=J::array();
        auto visit=[&](const Entity& t){
            if(t.side!=1-s||!game.hasIntel(s,t))return;
            float gap=t.gap(u.p);
            bool canAttack=game.eligible(u,t);
            auto ammo=u.weapon(t.spec().armor);
            J info={{"id",book[s].handle(t.id)},{"kind",name(t.kind)},{"at",point(t.p)},{"gap",quant(gap)},
                    {"hp",quant(t.hp)},{"in_range",gap>=lowRange(u.kind)&&gap<=u.range()},
                    {"ammo",hits[int(ammo)]},{"direct",canAttack?u.directHit(t):0},{"can_hit",canAttack},
                    {"can_crush",u.canCrush(t)}};
            if(u.kind==K::Engineer)info["capture_possible"]=game.engineerIssue(u,t).empty();
            if(u.aimKind()==AimKind::Rush||u.aimKind()==AimKind::Dive)
                info["valid_aim"]=game.skillIssue(u,t.p,t.id).empty();
            contacts.push_back(std::move(info));
        };
        for(auto& t:game.entities)visit(t);
        for(auto& t:game.houses)visit(t);
        for(auto& t:game.relays)visit(t);
        std::stable_sort(contacts.begin(),contacts.end(),[](auto& l,auto& r){return l.at("gap")<r.at("gap");});
        auto count=contacts.size();
        while(contacts.size()>24)contacts.erase(contacts.end()-1);
        J out={{"tick",game.frame},{"unit",record(s,u,true)},{"ability",unitData(u.kind,u.faction,true).at("ability")},
               {"targets",std::move(contacts)},{"visible_total",count},
               {"note","最多 24 个最近的可见敌军。direct 是当前一次直接命中的估算，范围、弹道、装填、攻击间隔和拦截仍需单独考虑。"}};
        if(u.kind==K::Base||productionSite(u.kind)){
            auto& allowed=out["trainable"]=J::array();
            for(int i=0;i<kinds;++i)if(rule(K(i)).factory==u.kind&&game.producer(s,K(i),u.id)==&u&&game.requirement(s,K(i),u.id).empty())
                allowed.push_back(ids[i]);
        }
        return out;
    }
