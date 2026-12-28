    int known(int s,Id id)const{
        auto* q=game.find(id);
        return q&&game.hasIntel(s,*q)?(cfg.human&&!s?id:book[s].handle(id)):0;
    }
    J lastSeen(int s)const{
        J seen=J::array();
        for(auto& item:game.memory[s])if(item.hidden&&!game.canSee(s,item.p))
            seen.push_back({{"kind",name(item.kind)},{"faction",sideName(item.faction)},
                            {"at",exactPoint(item.p)},{"seen_tick",item.seen}});
        return seen;
    }
    J record(int s,const Entity& e,bool full,bool world=false)const{
        auto handle=[&](Id id){return world||(cfg.human&&!s)?id:book[s].handle(id);};
        auto observed=[&](Id id){return world?id:known(s,id);};
        bool own=world||e.side==s;
        J out={{"id",handle(e.id)},{"kind",name(e.kind)},{"at",point(e.p)},
               {"hp",quant(e.hp)},{"max_hp",e.maxHealth()},{"ready",e.ready()}};
        if(keepsInPlay(e.kind))out["keeps_in_play"]=true;
        if(own&&!game.legacy){
            if(indirectFire(e.kind))out["auto_blind_fire"]=game.mist&&e.order.memory>=0;
            if(building(e.kind)&&!civic(e.kind)){
                out["can_sell"]=e.ready();out["sale_value"]=e.ready()&&!game.blitz?e.saleValue():0;
            }
        }
        if(e.seaborne)out["sea"]=true;
        if(e.kind==K::Station){
            out["service"]=serviceCode(e.service);
            if(e.supply()){
                out["first_claim_available"]=!e.claimed;
                if(own)out["income_in_ticks"]=std::max(0,e.nextIncome-game.frame);
            }
        }
        if(e.fieldFort)out["fort"]=true;
        if(e.anchored)out["anchored"]=true;
        if(e.alternate)out["alternate"]=true;
        if(e.stars())out["stars"]=e.stars();
        if(e.skill>0)out["active"]=timer(e.skill);
        if(e.shield>0)out["shield"]=timer(e.shield);
        if(e.disarmed>0)out["emp"]=timer(e.disarmed);
        if(e.slowed>0)out["slowed"]=timer(e.slowed);
        if(e.marked>0)out["marked"]=timer(e.marked);
        if(e.reinforcement)out["reinforcement"]=true;
        if(e.momentum>0)out["momentum"]=timer(e.momentum);
        if(e.stimulant>0)out["stimulant"]=timer(e.stimulant);
        if(e.smoked)out["smoke"]=true;
        if(e.rooted>0)out["rooted"]=timer(e.rooted);
        if(e.side>=0&&!civic(e.kind)&&e.faction!=game.factions[e.side])out["design"]=sideName(e.faction);
        if(!own){
            if(e.kind==K::House&&e.side<0&&game.garrisonRace)out["free_seats"]=game.houseSeats(e,s);
            // A marked unit can be tracked after it leaves sight. Support
            // needs vision at the actual coordinate returned on the wire.
            out["in_vision"]=game.canSee(s,{float(quant(e.p.x)),float(quant(e.p.z))});
            return out;
        }
        if(e.kind==K::Hauler)out["can_toggle_beacon"]=e.ready()&&game.relayIssue(e).empty();
        if(e.carrier)out["aboard"]=handle(e.carrier);
        if(e.expires>0)out["expires"]=quant(e.expires);
        if(e.transform>0)out["transform"]=timer(e.transform);
        if(e.deploy>0)out["deploy"]=timer(e.deploy);
        if(e.repair)out["repair"]=true;
        if(e.kind==K::Hauler)out["cargo"]=e.cargo;
        if(e.kind==K::Airfield)out["occupied_slots"]=e.slots;
        if(fixedWing(e.kind)){
            out["hangar"]=observed(e.hangar);
            if(magazine(e.kind)){
                out["capacity"]=e.roundLimit();
                if(e.kind==K::Bomber){
                    out["bombs"]=1+e.extraBombs();
                    out["special_bombs"]=e.burstCount();
                    if(e.order.type==Act::Salvo){
                        out["current_salvo"]=burstSize(e.kind)+e.extraAtLaunch;
                        out["bombs_pending"]=e.burst;
                    }
                }
                out["rounds"]=e.rounds;out["flight"]=flights[int(e.flight)];
                out["resupply"]=quant(e.resupply);
            }
        }
        if(!building(e.kind)||tower(e.kind)){
            out["order"]=orders[int(e.order.type)];
            if(e.order.mine>=0)out["mine"]=e.order.mine;
            if(!e.orders.empty())out["queued_orders"]=e.orders.size();
            if(auto id=observed(e.target))out["engaged"]=id;
            if(auto id=observed(e.order.target))out["target"]=id;
            if(full&&!e.order.target&&(formationMove(e.order.type)||e.order.type==Act::Ground||
                e.order.type==Act::Salvo||e.order.type==Act::Crush))out["dest"]=point(e.order.dest);
        }
        if(!building(e.kind)||superweapon(e.kind))out["cooldown"]=timer(e.cooldown);
        if(e.kind==K::Base||productionSite(e.kind)){
            auto& q=out["queue"]=J::array();
            for(const auto& w:e.queue){
                q.push_back({{"kind",name(w.kind)},{"progress",w.fraction>=1?1.:std::min(.999,quant(w.fraction))}});
                if(e.kind==K::Base)q.back()["lane"]=defensiveKit(w.kind)?"defense":"main";
            }
            if(e.kind==K::Refinery){
                out["rally_mine"]=e.rallyMine;out["mine"]=e.rallyMine;
                if(auto* truck=game.minerAt(e.rallyMine))out["worker"]=handle(truck->id);
                else out["worker"]=nullptr;
            }
            if(e.hasRally){
                out["rally"]=point(e.rally);out["advance_rally"]=e.attackRally;
                if(e.rallyMine>=0)out["rally_mine"]=e.rallyMine;
            }
        }
        if(transport(e.kind)||e.kind==K::House){
            out["passengers"]=J::array();
            for(auto i:e.passengers)out["passengers"].push_back(handle(i));
            out["free_seats"]=e.kind==K::House?game.houseSeats(e,world?std::max(0,e.side):s):capacity(e.kind)-e.occupied-game.reservedSeats(e);
        }
        if(full){
            out["moving"]=e.moving;
            out["facing"]=quant(e.yaw);out["shot_cd"]=timer(e.shot);out["xp"]=e.killValue;
            if(e.promotes()){
                out["kill_value"]=e.killValue;
                out["next_rank_value"]=e.stars()==3?J(nullptr):J(rankThreshold(e.unitCost(),e.stars()+1));
            }
            out["crush"]=e.crushLevel();out["resist"]=crushThreshold(e.kind);
            out["travel_speed"]=quant(game.speedOf(e));
            out["range"]=quant(e.range());out["layer"]=int(game.layer(e));
            if(e.kind==K::Engineer)out["work"]=quant(e.work);
            if(e.kind==K::Hauler)out["harvest"]=quant(e.harvest);
            if(superweapon(e.kind)){out["powered"]=game.powered(e);out["pending"]=game.pending(e.id)!=nullptr;}
            if(flying(e.kind))out["altitude"]=quant(e.altitude);
            if(e.kind==K::Sub)out["stealth"]=e.hiddenSub();
            if(e.kind==K::Hauler)out["refinery"]=observed(e.home);
            if(e.lastHit>=0)out["hit_ago"]=quant(game.clock-e.lastHit);
            if(e.lastFire>=0)out["fired_ago"]=quant(game.clock-e.lastFire);
        }
        return out;
    }

    void protocolStatus(J& v,int s)const{
        auto& t=game.protocols[s];
        J data={{"level",t.level()},{"points",t.points()},{"xp",t.merit},{"loss_xp",t.lossMerit},{"casts",t.casts},
                {"next_xp",t.level()==int(protocolThresholds.size())?J(nullptr):J(protocolThresholds[t.level()])},
                {"learned",J::array()},{"learnable",J::array()},{"ready",J::array()},{"cooldowns",J::object()}};
        for(int n=0;n<protocolsPerSide;++n){
            auto id=protocolAt(game.factions[s],n);
            auto& d=protocolSpec(id);
            if(!t.has(id)){
                if(!done()&&t.points()&&t.parent(id))data["learnable"].push_back(d.code);
                continue;
            }
            data["learned"].push_back(d.code);
            if(!d.active())continue;
            data["cooldowns"][d.code]=quant(t.remaining(id,game.frame)*timeStep);
            if(!done()&&game.protocolIssue(s,id).empty())data["ready"].push_back(d.code);
        }
        v["protocols"]=std::move(data);
        auto& fields=v["protocol_fields"]=J::array();
        for(auto& a:game.protocolFields){
            if(a.side!=s&&!visible(s,a.p))continue;
            auto& d=protocolSpec(a.id);
            int windup=a.begin+d.delay-game.frame;
            J field={{"id",d.code},{"side",a.side},{"at",point(a.p)},{"radius",quant(d.radius)},
                     {"delay",quant(std::max(0,windup)*timeStep)},{"remaining",quant((windup+d.duration)*timeStep)}};
            if(a.id==ProtocolId::Run){
                auto& projected=field["impacts"]=J::array();
                for(int i=0;i<corridorCount;++i)if(windup+i*4>0){
                    P drop=a.p+corridorOffset(game.arena.bases[a.side],a.p,i,a.side);
                    if(game.arena.inside(drop))projected.push_back({{"at",point(drop)},{"delay",quant((windup+i*4)*timeStep)}});
                }
            }
            fields.push_back(std::move(field));
        }
    }
    // Current visible head and up to two visible points of its short trail.
    // No serial/source, intended victim, hidden muzzle, end, age or flight time.
    // High explosive and naval projectiles share their visual silhouette.
    J visibleTrails(int s)const{
        J trails=J::array();
        for(const auto& f:game.effects){
            if(f.kind!=Fx::Fire||!friendlyFire(f.ammo)||f.life<=0)continue;
            const float age=game.clock-f.begin;
            if(age<0||age>=f.life)continue;
            const Trajectory path(f,game);
            const float span=traceSpan(f.ammo,norm(path.delta));
            J points=J::array();
            for(int step=0;step<=2;++step){
                float tail=float(step)*timeStep;
                if(tail>age+.00001f||tail>f.life*span)break;
                float t=std::max(0.f,(age-tail)/f.life);
                P pos=path.at(t);
                if(!game.canSee(s,pos)||!game.canSee(s,{float(quant(pos.x)),float(quant(pos.z))}))break;
                points.push_back(J::array({quant(pos.x),quant(pos.z),quant(path.height(t))}));
            }
            if(!points.empty()){
                const char* shape=f.ammo==Hit::Bomb?"bomb":f.ammo==Hit::Salvo?"salvo":"arc";
                trails.push_back({{"kind",shape},{"samples",std::move(points)}});
            }
        }
        return trails;
    }
    J observe(int s,const string& view){
        bool full=view=="full";
        const auto& map=game.arena;
        int reward=game.winner<0||game.winner==Game::simultaneousDraw?0:game.winner==s?1:-1;
        J v={{"ok",true},{"tick",game.frame},{"seconds",quant(game.clock)},{"limit_ticks",cfg.limit*ticksPerSecond},
            {"side",s},{"faction",sideName(game.factions[s])},{"enemy_faction",sideName(game.factions[1-s])},
            {"map",cfg.large?"strait":"bay"},{"home",point(map.bases[s])},{"enemy_home",point(map.bases[1-s])},
            {"opponent",cfg.rivalId},{"technology",game.technology(s)},{"economy",economy(game.sides[s])},{"holdings",game.holdingCount(s)},
            {"terminated",game.winner>=0},{"truncated",done()&&game.winner<0},{"reward",reward},
            {"result",!done()?"playing":reward==0?"draw":reward==1?"win":"loss"}};
        if(!game.joint)v["starting_cash"]=cfg.openingCash;
        if(!game.legacy)v["last_seen_buildings"]=lastSeen(s);
        if(game.blitz){
            v["blitz"]=true;v["auto_reinforce"]=game.autoReinforce[s];
            v["economy"]["unlimited"]=true;
        }
        if(done())v["final_economies"]=J::array({economy(game.sides[0]),economy(game.sides[1])});
        J mine=J::array(),enemy=J::array(),neutral=J::array();
        auto add=[&](const Entity& e){
            if(!game.hasIntel(s,e)&&!(e.carrier&&e.side==s))return;
            auto& list=e.side==s?mine:e.side<0?neutral:enemy;
            list.push_back(record(s,e,full));
            if(full&&e.kind==K::Station){
                auto* relay=game.objective(e.id);
                list.back()["capture_side"]=relay->occupant;
                list.back()["capture_work"]=quant(relay->progress);
                list.back()["contested"]=relay->contested;
            }
        };
        for(auto& e:game.entities)add(e);
        for(auto& obj:game.relays)add(obj);
        for(auto& obj:game.houses)add(obj);
        v["own"]=std::move(mine);v["enemy"]=std::move(enemy);v["neutral"]=std::move(neutral);
        v["mines"]=mineralTable(map);
        auto& available=v["trainable"]=J::array();
        if(!done())for(int i=0;i<kinds;++i)if(game.requirement(s,K(i)).empty())available.push_back(ids[i]);
        auto& warnings=v["warnings"]=J::array();
        for(auto& m:game.missions)warnings.push_back({{"side",m.side},{"kind",name(m.kind)},{"at",point(m.p)},
                        {"remaining",quant(std::max(0.f,m.start+m.duration-game.clock))}});
        if(full){
            v["trails"]=visibleTrails(s);
            auto& traps=v["traps"]=J::array();
            for(auto& m:game.traps)if(game.mineVisible(s,m))traps.push_back({{"at",point(m.p)},{"side",m.side}});
            auto& clouds=v["smoke"]=J::array();
            for(auto& m:game.smoke)if(m.side==s||visible(s,m.p))clouds.push_back({{"at",point(m.p)},{"remaining",quant(m.until-game.clock)}});
            auto& scans=v["scans"]=J::array();
            for(auto& m:game.scans)if(m.side==s)scans.push_back({{"at",point(m.p)},{"kind",name(m.kind)},{"remaining",quant(m.start+m.duration-game.clock)}});
        }
        if(game.impossible()&&!game.expert.radio.empty()&&!s){
            auto& chat=v["radio"]=J::array();
            for(const auto& line:game.expert.radio)if(game.clock-line.when<=20)chat.push_back({{"text",utf8(line.text)},{"seconds",quant(line.when)}});
        }
        protocolStatus(v,s);
        if(view=="summary")summarize(v);
        return v;
    }
