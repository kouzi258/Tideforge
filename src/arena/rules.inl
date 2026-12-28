constexpr const char* hits[]={"Rifle","Auto","Rocket","Cannon","HE","Flak","Missile","AntiShip","Naval","Torpedo",
    "Depth","ATGM","Bomb","Crush","Precision","Salvo","Drone","Orbital","Mine","Arc","Rail","Ion","None"};
constexpr const char* armors[]={"Cloth","Light","Heavy","Super","Concrete","Fort","Boat","Hull","Submerged","Air","ArmoredAir","Wall"};
static_assert(std::size(hits)==damageKinds+1&&std::size(armors)==armorCount);
const char* aiming(K k,Faction f){
    if(k==K::Engineer)return "structure";
    auto key=aimedSkill(k,f);
    if(key==AimKind::Rush||key==AimKind::Dive)return "enemy";
    if(key==AimKind::Fort||key==AimKind::Flare)return "optional_point";
    if(transport(k)||globalSkill(k)||aimsAtPoint(k,f))return "point";
    return "self";
}
const char* serviceCode(Service type){
    return type==Service::Supply?"supply":type==Service::Hospital?"hospital":"workshop";
}
J mineralTable(const Arena& a){
    J out=J::array();
    for(auto& m:a.mines)out.push_back({{"mine",out.size()},{"at",point(m.p)},{"sea",a.shore(m.p)<0},
                                      {"radius",quant(m.r)},{"value",m.value},{"pad",point(m.pad)},
                                      {"load",point(m.loadPoint())},{"unload",point(m.unloadPoint())}});
    return out;
}
J economy(const Economy& e){
    return {{"cash",e.cash},{"earned",e.earned},{"spent",e.spent},{"power",e.power},{"used",e.used},{"online",e.online()},
            {"pop",e.pop},{"reserved",e.reserved},{"kills",e.kills},{"losses",e.losses},{"crushed",e.crushed},{"sea_income",e.seaIncome},{"supply_income",e.seaIncome}};
}

J points(const auto& group){
    J out=J::array();
    for(auto p:group)out.push_back(point(p));
    return out;
}
J obstacles(const auto& group){
    J out=J::array();
    for(auto& r:group)out.push_back({{"at",point(r.p)},{"w",quant(r.w)},{"h",quant(r.h)}});
    return out;
}
J mapData(const Arena& a,bool geometry){
    J out={{"id",a.large?"strait":"bay"},{"half_x",a.halfX},{"half_z",a.halfZ},{"bases",points(a.bases)},
           {"ports",points(a.ports)},{"mines",mineralTable(a)},{"stations",J::array()},{"towns",points(a.towns)}};
    auto& services=out["facilities"]=J::array();
    for(int i=0;i<int(a.stations.size());++i){
        if(a.facility(i)==Service::Supply)out["stations"].push_back(point(a.stations[i]));
        bool offshore=a.shore(a.stations[i])<0;
        services.push_back({{"service",serviceCode(a.facility(i))},{"at",point(a.stations[i])},
                            {"sea",offshore},{"armor",offshore?"Hull":"Concrete"}});
    }
    if(geometry){
        out["ridges"]=obstacles(a.ridges);out["shoals"]=obstacles(a.shoals);out["islands"]=obstacles(a.islands);
    }
    return out;
}
char cell(const Game& g,P p){
    if(g.grid.onLand(p))return g.arena.beach(p)?'b':'L';
    if(g.water.onLand(p))return g.arena.beach(p)?'s':'W';
    return g.littoral.onLand(p)?'a':'#';
}
J gridData(const Game& game,P center,int rx,int rz,int s=-1){
    auto& map=game.arena;
    int x0=std::max(-map.halfX,int(std::round(center.x))-rx),x1=std::min(map.halfX,int(std::round(center.x))+rx);
    int z0=std::max(-map.halfZ,int(std::round(center.z))-rz),z1=std::min(map.halfZ,int(std::round(center.z))+rz);
    J terrain=J::array(),vis=J::array(),land=J::array(),sea=J::array(),amph=J::array();
    J regions=J::array();
    for(int z=z0;z<=z1;++z){
        string row,sight,l,w,a;
        J spans=J::array();unsigned last=0;
        int runStart=x0;
        for(int x=x0;x<=x1;++x){
            P p{float(x),float(z)};
            row+=cell(game,p);
            unsigned region=game.grid.landRegion(p);
            if(region!=last){
                if(last)spans.push_back(J::array({runStart,x-1,last}));
                runStart=x;last=region;
            }
            if(s>=0)sight+=(s?game.opponentFog:game.fog)[World::id(x,z)]==2?'1':'0';
            else{
                l+=game.grid.onLand(p)?'1':'0';
                w+=game.water.onLand(p)?'1':'0';
                a+=game.littoral.onLand(p)?'1':'0';
            }
        }
        if(last)spans.push_back(J::array({runStart,x1,last}));
        regions.push_back(std::move(spans));
        terrain.push_back(row);
        if(s>=0)vis.push_back(sight);
        else{land.push_back(l);sea.push_back(w);amph.push_back(a);}
    }
    J out={{"origin",J::array({x0,z0})},{"width",x1-x0+1},{"height",z1-z0+1},{"terrain",std::move(terrain)},
           {"legend","z 按行递增，x 按列递增。L 陆，b 沙滩，W 水，s 近岸水，a 两栖，# 静态障碍。地形不包含建筑和部队。"}};
    out["land_regions"]=std::move(regions);
    out["region_legend"]="land_regions 每行依次为 [最小 x, 最大 x, 陆地连通区编号]，闭区间、绝对坐标。省略非陆地。只含地图地形。";
    if(s>=0)out["visible"]=std::move(vis);
    else{
        out["ground"]=std::move(land);out["water"]=std::move(sea);out["amphibious"]=std::move(amph);
    }
    return out;
}
J damageData(){
    J out=J::object();
    for(int h=0;h<damageKinds;++h){
        J vs=J::object();
        for(int i=0;i<armorCount;++i)vs[armors[i]]=damageTable[h][i];
        out[hits[h]]={{"name",utf8(hitNames[h])},{"percent",std::move(vs)},{"friendly_fire",friendlyFire(Hit(h))},
                      {"smoke_halves",smokeProtects(Hit(h))}};
    }
    return out;
}
J unitData(K k,Faction f,bool full){
    const auto& r=rule(k,f);
    J req=J::array();
    for(auto tech:prerequisites(k))if(tech!=K::None)req.push_back(name(tech));
    J j={{"kind",name(k)},{"name",utf8(r.name)},{"cost",r.cost},{"seconds",r.seconds},
         {"factory",name(r.factory)},{"tier",tier(k)},{"requires",std::move(req)},
         {"class",civic(k)?"objective":building(k)?"building":infantry(k)?"infantry":flying(k)?"aircraft":ship(k)?"ship":"vehicle"}};
    j["keeps_in_play"]=keepsInPlay(k);
    j["loss_xp"]=lossValue(k,r.cost);
    if(!building(k)&&r.cost>0)j["stars_xp"]=J::array({rankThreshold(r.cost,1),rankThreshold(r.cost,2),rankThreshold(r.cost,3)});
    if(!full)return j;
    J vs=J::object();
    for(int i=0;i<armorCount;++i){
        auto h=weaponFor(k,Armor(i),f);
        int dmg=baseHit(h,Armor(i),rawDamage(k,h,f))*(twinGun(k,f)?2:1);
        vs[armors[i]]={{"ammo",hits[int(h)]},{"direct",dmg}};
    }
    J ability={{"name",utf8(r.action)},{"hint",utf8(r.hint)},{"aim",aiming(k,f)}};
    if(!civic(k)){
        auto key=aimedSkill(k,f);
        ability["cooldown"]=quant(cooldownFor(k,f));ability["timer"]=quant(skillSeconds[ix(k)]);
        if(key!=AimKind::None){
            ability["reach"]=quant(skillReach(key));ability["blast"]=quant(impactSize(key));
        }else if(aimsAtPoint(k,f)){
            ability["min_range"]=quant(minSkillRange(k));ability["max_range"]=quant(maxSkillRange(k));
        }
        if(globalSkill(k)){
            ability["radius"]=quant(blastRadius(k));
            if(superweapon(k))ability["warning"]=quant(warnTime(k));
        }
    }
    j.update({{"faction",sideName(f)},{"description",utf8(r.summary)},{"power",r.power},{"hp",r.hp},
              {"width",quant(r.width)},{"depth",quant(r.depth)},{"height",quant(r.height)},
              {"speed",quant(r.speed)},{"speed_bay",quant(r.speed*travelFactor(k,false))},{"speed_strait",quant(r.speed*travelFactor(k,true))},{"sight",quant(r.sight)},{"armor",armors[int(r.armor)]},
              {"crush",crushLevelFor(k,false)},{"crush_active",crushLevelFor(k,true)},{"resist",crushThreshold(k)},
              {"amphibious",amphibious(k)},{"sea",afloat(k)},{"air",flying(k)},{"infantry",infantry(k)},
              {"military",militaryUnit(k)},{"transport_capacity",capacity(k)},{"airfield_slot",fixedWing(k)},
              {"magazine",magazine(k)},{"ability",ability},
              {"weapon",{{"blind_fire",indirectFire(k)},{"ammo",hits[int(r.hit)]},{"ground",hits[int(groundWeapon(k,f))]},
                         {"base_damage",r.baseDamage},{"interval",quant(r.interval)},{"min_range",quant(lowRange(k))},
                         {"range",quant(r.range)},{"guns",twinGun(k,f)?2:1},{"blast",quant(munitionRadius(k,r.hit))},
                         {"vs",std::move(vs)}}}});
    if(magazine(k))j["reload_seconds"]=quant(serviceTime(k));
    if(building(k)){
        j["placement"]=k==K::Shipyard?"water":landOnly(k)?"land":civic(k)?"map":"both";
        j["extends_land"]=quant(constructionRadius(k));j["extends_water"]=quant(constructionRadius(k,true));
    }
    if(k==K::Tank){
        bool wing=f==Faction::Gale;
        j["alternate"]={{"ammo",wing?"ATGM":"HE"},{"base_damage",tankCharge(wing)},{"interval",quant(tankCycle(wing))},{"range",quant(tankReach(wing))}};
    }
    if(transport(k)){
        j["passenger_cost"]=J::object();
        for(int n=0;n<kinds;++n)if(auto seats=seatCost(k,K(n)))j["passenger_cost"][ids[n]]=seats;
    }
    if(support(k)){
        j["assists"]=J::array();j["service_range"]=quant(serviceRange(k));
        for(int i=0;i<kinds;++i)if(assists(k,K(i)))j["assists"].push_back(ids[i]);
    }
    return j;
}
J roster(Faction f,bool full){
    J out=J::array();
    for(int n=0;n<kinds;++n)out.push_back(unitData(K(n),f,full));
    return out;
}
// Every duration in the wire protocol is in seconds unless named *_ticks.
J protocolData(){
    using D=ProtocolId;
    J out={{"thresholds",protocolThresholds},{"max_points",protocolThresholds.size()},
        {"passive_xp_per_second",protocolPerSecond},{"initial_points",1},
        {"loss_formula","单位经验 clamp(18 + floor(造价 × 0.22), 40, 240)，建筑取一半向下取整。只计敌方击毁，指挥部、基地车、围墙、中立设施、免费空降兵、出售、主动牺牲和友伤不计。"},
        {"learning","按列依次学习，可跨列，每项一点。主动协议需要目标地点，无需选中单位。"},
        {"nodes",J::array()}};
    for(int n=0;n<protocolCount;++n){
        D id=D(n);
        auto& spec=protocolSpec(id);
        J item={{"id",spec.code},{"name",utf8(spec.name)},{"summary",utf8(spec.summary)},{"detail",utf8(spec.detail)},
            {"faction",sideName(protocolFaction(id))},{"column",protocolSlot(id)/3+1},{"tier",n%3+1},
            {"branch",utf8(protocolBranches[n/3])},{"active",spec.active()},
            {"parent",n%3?J(protocolSpec(D(n-1)).code):J(nullptr)},{"cooldown",spec.cooldown},
            {"delay",quant(spec.delay*timeStep)},{"duration",quant(spec.duration*timeStep)},{"radius",quant(spec.radius)},
            {"requires_vision",spec.active()&&!spec.blind},{"land_only",id==D::Mines||id==D::Drop}};
        J& e=item["effect"];
        switch(id){
        case D::Hull:e={{"vehicle_ship_hp",1.18},{"includes_mcv",false}};break;
        case D::Dome:e={{"incoming",.55},{"prevents_crush",false}};break;
        case D::EMP:e={{"disable",5},{"remove_shields",true}};break;
        case D::Aviation:e={{"aircraft_hp",1.2},{"extra_interceptor_rounds",2},{"extra_bombs",1},{"additional_damage_fraction",.57},{"special_bombs",4}};break;
        case D::Survey:e={{"reveal",true},{"detect_submarines",true},{"detect_mines",true}};break;
        case D::Turnaround:e={{"rearm_speed",1.5},{"max_hp_healed",.18},{"requires_power",true}};break;
        case D::Recovery:e={{"own_unit_refund",.18}};break;
        case D::Swarm:e={{"heal_per_pulse",.0075},{"period",.5},{"clear_emp",true}};break;
        case D::Grid:e={{"extra_plant_power",15},{"production_speed_online",1.2}};break;
        case D::Pursuit:e={{"on_kill_seconds",6},{"speed",1.25},{"interval",.8},{"current_shot_cap",.4}};break;
        case D::Frenzy:e={{"speed",1.28},{"rate",1.32},{"incoming",1.36},{"clear_slow",true}};break;
        case D::Drop:e={{"population",4},{"units",J::array({"Rifle","Rocket","Rifle","Sapper"})}};break;
        case D::Racks:e={{"extra_interceptor_rounds",1},{"extra_bombs",2},{"additional_damage_fraction",.42},{"special_bombs",5}};break;
        case D::Flare:e={{"marked_incoming",1.2},{"reveal",true}};break;
        case D::Run:e={{"ammo","Bomb"},{"raw",280},{"count",corridorCount},{"spacing",quant(corridorStride)},{"period",.2},{"friendly_multiplier",.5},{"axis","home_to_target"}};break;
        case D::Bounty:e={{"enemy_unit_bounty",.12}};break;
        case D::Mines:e={{"count",5},{"arm_delay",1.35},{"max_mines",mineLimit}};break;
        case D::Reactor:e={{"ammo","HE"},{"raw",175},{"friendly_multiplier",.5}};break;
        default:break;
        }
        if(blitzAdvance(id)>0){
            auto view=protocolView(id,true);
            item["blitz"]={{"summary",utf8(view.summary)},{"detail",utf8(view.detail)},{"production_progress",blitzAdvance(id)}};
        }
        out["nodes"].push_back(std::move(item));
    }
    return out;
}
J constants(){
    J armor=J::object();
    for(int i=0;i<armorCount;++i)armor[armors[i]]=utf8(armorNames[i]);
    return {{"version",version},{"reference_version",referenceVersion},
            {"blitz",{{"unlimited",true},{"starting_population",43},{"technology",3},{"protocol_points",3},
                      {"production_rate",{{"seawall",Game::blitzRate(Faction::Seawall)},{"gale",Game::blitzRate(Faction::Gale)}}},{"reinforce_ticks",40},{"initial_cooldowns",{{"Pulse",48},{"Orbital",75}}}}},
            {"ticks_per_second",ticksPerSecond},{"action_limit",maxBatch},{"step_limit",maxAdvance},
            {"max_seconds",maxSeconds},{"starting_cash",minOpeningCash},{"starting_cash_max",maxOpeningCash},{"population",maxUnits},{"max_queue",10},
            {"victory",{{"objective","elimination"},{"counts","roster[].keeps_in_play"},{"excluded",J::array({"Wall","House","Station","Hauler"})},{"simultaneous","draw"}}},
            {"building_memory",{{"observation","last_seen_buildings"},{"unit_flag","weapon.blind_fire"},
                {"target","last_observed_position"},{"clear","reconnaissance"},{"stop","stop"}}},
            {"sell",{{"return_on_health",0.5},{"refund_queue",true},{"base_price","MCV"},{"blitz_refund",0}}},
            {"command_limit",3},{"hangar_slots",hangarSlots},{"low_power_production",.38},{"harvest_seconds",quant(loadTicks*timeStep)},
            {"delivery_seconds",quant(unloadTicks*timeStep)},{"mine_cycle_seconds",quant(cycleTicks*timeStep)},
            {"load_value",Ore::value},{"workers_per_mine",1},{"refinery_position","mines[].pad"},
            {"station_income",supplyPayment},{"station_period",quant(supplyTicks*timeStep)},{"supply_first_capture",firstSupply},
            {"hospital_infantry_per_second",.0065},{"workshop_vehicle_per_second",.0045},{"facility_stacking",false},
            {"base_lanes",J::array({"main","defense"})},{"house_seats",houseCapacity},
            {"site_gaps",{{"standard",quant(siteGap(K::Factory,K::Plant))},{"command_or_super",quant(siteGap(K::Base,K::Plant))},
                           {"tower",quant(siteGap(K::Plant,K::Turret))},{"wall",0},{"objective",2.4},{"beacon",2.8}}},
            {"base_reach",buildRadius},{"dock_reach",dockRadius},{"extension_reach",extensionRadius},{"hauler_reach",relayReach},
            {"fort",{{"hp",fortRule.hp},{"cost",fortPrice},{"seconds",fortWork},{"lifetime",fortSeconds},{"seats",3}}},
            {"veterancy",{{"basis","last_hit_cost"},{"thresholds",J::array({">2x",">=3.5x",">=5x"})},
                           {"credit","仅尾刀单位累计敌方造价。运输载员随车阵亡计入，指挥部按基地车，野战堡按建造费。免费援军、友伤与中立目标不计。"}}},
            {"xp_damage_per_star",.115},{"xp_reduction_per_star",.065},
            {"rules","清除全部敌方正式建筑、防御塔与基地车。围墙、野战堡、矿车与中立设施不计。同帧出局或超时平局。碾压需己方 crush >= 目标 resist，双方在陆地。direct 是基础直接命中总伤害，未计范围衰减、状态、拦截与特殊技能。"},
            {"armor",std::move(armor)}};
}
J actions(){
    return {
        {"reinforce","enabled | 巅峰决战，开启或关闭己方工厂的自动补员，默认开启"},
        {"unlock","protocol | 学习协议。检查 protocols.learnable，按列从上到下逐项解锁"},
        {"support","protocol, at | 向 [x,z] 施放已学习的主动协议，可用列表见 protocols.ready"},
        {"train","kind, actor? | 下单，建筑完工后还要 place。未指定生产者则自动挑选"},
        {"place","actor, at, kind? | 指定并行栏中已预制的建筑，省略 kind 放最先下单的就绪项。精炼厂必须用对应矿的 pad"},
        {"wall","actor, at, end | 沿主轴每两格放一段，最多 25 段，额外按段付费"},
        {"cancel","actor, index? | 取消订单并退款，默认索引 0"},
        {"rally","actor, at, advance? | 设集结点。Refinery 仅接受配套 mine，可安排空闲矿车"},
        {"clear_rally","actor | 清除集结点"},{"repair","actor | 开关建筑维修"},{"sell","actor | 出售已就绪的己方建筑，含指挥部。中立设施不可售，最后一个据点售出会战败"},
        {"use","actor, at? 或 target? | 按 F。self 不加参数，point 传 at，optional_point 可省略，enemy 与 structure 传 target。运输机/登陆艇传卸载点"},
        {"move","units, at, queue? | 移动"},{"advance","units, at, queue? | 沿途接敌"},{"patrol","units, at, queue? | 往返巡逻"},
        {"attack","units, target, queue? | 攻击已知目标"},{"ground","units, at, queue? | 强制对地，可误伤"},
        {"crush","units, at 或 target, queue? | 碾压"},{"mine","units, mine, queue? | 派一辆矿车到已有己方精炼厂且空缺的金矿"},
        {"board","units, target | 登上己方运输工具"},{"garrison","units, target, queue? | 步兵驻扎"},
        {"engineer","units, target, queue? | 工程师占领或修复"},{"follow","units, target, queue? | 支援单位跟随"},
        {"hold","units, queue? | 原地警戒"},{"stop","units | 停止并清空队列"},{"undo","units | 撤销末尾路径点"}
    };
}
J queryRules(const J& a){
    keys(a,{"section","kind","faction","map"});
    auto section=str(a,"section","constants");
    auto f=parseFaction(str(a,"faction","seawall"));
    if(section=="protocols")return {{"protocols",protocolData()}};
    if(section=="constants")return {{"constants",constants()}};
    if(section=="unit")return {{"unit",unitData(parseKind(a,true),f,true)}};
    if(section=="roster")return {{"roster",roster(f,false)}};
    if(section=="damage")return {{"damage",damageData()}};
    if(section=="actions")return {{"actions",actions()}};
    if(section=="map")return {{"map",mapData(battlefield(Config(a).large),false)}};
    throw Issue("unknown_section",section);
}
