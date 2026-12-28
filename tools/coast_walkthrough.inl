// The opening uses the shipped coastal preset. Isolated demonstrations
// start with the stated forces. All recorded movement, work and damage
// are performed by the normal simulation at its native tick rate.
void runCoast(bool proof){
    prepareClip(proof,"qa/v08/film");
    app.largeMap=true;app.mist=false;
    auto setShot=[&](P p,float zoom){app.setView(p,zoom);app.move({-1,-1});};
    auto select=[&](Entity& e){app.choose({e.id});};
    auto aimAt=[&](P p,bool right=true,float y=0){pressAt(app.view.project(p,y),right);};
    auto setup=[&](P at,float zoom,Faction side=Faction::Seawall)->Game&{
        app.player=side;app.enemy=rival(side);
        app.start();
        auto& g=app.sim();g.difficulty=-1;g.entities.clear();g.begin();
        for(int s:{0,1}){
            g.spawn(s,K::Base,g.arena.bases[s]);
            for(auto p:{P{-28,11},P{-30,2},P{-28,19}})g.spawn(s,K::Plant,g.arena.home(s,p*(s?-1.f:1.f)));
        }
        app.choose({});g.refresh();g.visibility();
        setShot(at,zoom);return g;
    };
    auto scene=[&](Game& g,int side,K k,P p)->Entity&{
        auto* e=g.find(g.spawn(side,k,p));g.refresh();g.visibility();return *e;
    };
    {
        app.apply({{},Op::Setup},false);
        auto intro=locateButton(Op::Coast,0);
        part(5,L"海岸攻防",L"从 F8 进入实战预设。接下来的分段演练展示新规则和操作。",L"铸潮    /    0.11.2    ·    F8",[&](int i){
            glide(i,14,48,intro+XY{150,-104},intro);
            if(i==49){pressAt(intro);app.sim().difficulty=-1;stamp(L"F8   海岸攻防");}
            if(i==77)app.move({-1,-1});
        });
        auto& g=app.sim();
        requireClip(g.coast&&g.arena.large,"coast entry");
        keyPress(SDLK_T);
        part(5,L"双岬海峡",L"战区面积扩大到原来的四倍。十五座矿分布在大陆、海面和中途岛上。",L"600 × 416    /    T  全图",[&](int i){
            if(i>=65){
                float t=bound((i-65)/64.f,0.f,1.f);t=t*t*(3-2*t);
                setShot(g.arena.mines[9].p*t,1.92f+12.8f*t*t);
            }
        });
        auto& hq=*g.first(0,K::Base);select(hq);
        int old=g.count(0,K::Wall);
        P origin=World::invalid;
        for(int z=-12;z<=19&&origin==World::invalid;z++)for(int x=-12;x<=18;x++){
            auto p=hq.p+P{float(x),float(z)};
            auto line=g.wallPlan(p,p+P{8,0});
            if(std::all_of(line.begin(),line.end(),[&](P q){return !g.offshore(q)&&g.site(0,K::Wall,q).empty();})){
                origin=p;break;
            }
        }
        requireClip(origin!=World::invalid,"wall site");
        setShot(origin+P{4,2},28);
        XY wall{};
        part(7,L"围墙与防御工事",L"预制完成后按住左键拖出一排。每段 50 资金，能挡住士兵，机枪无法击穿。",L"Shift + B    /    左键拖动",[&](int i){
            if(i==0){combine(SDLK_LSHIFT,SDLK_B,L"Shift + B");wall=locateButton(Op::Buy,ix(K::Wall));}
            glide(i,1,24,wall+XY{-220,54},wall);
            if(i==25||i==71)pressAt(wall);
            if(i==72)setShot(origin+P{4,2},32);
            auto p=app.view.project(origin),q=app.view.project(origin+P{8,0});
            glide(i,74,96,p+XY{125,90},p);
            if(i==97){app.click(SDL_BUTTON_LEFT,false);stamp(L"按住左键");}
            glide(i,98,143,p,q);
            if(i==158){app.release(SDL_BUTTON_LEFT);stamp(L"松开确认");}
            if(i==184)app.move({-1,-1});
        });
        requireClip(g.count(0,K::Wall)==old+5,"wall construction");
    }
    {
        auto& g=setup({-193,26},34);
        auto& m=scene(g,0,K::MCV,{-185,26});
        auto& scout=scene(g,0,K::Scout,{-183,22});
        auto& hero=scene(g,0,K::Hero,{-183,30});
        auto& repair=scene(g,0,K::Mechanic,{-181,33});
        app.choose({m.id,scout.id,hero.id,repair.id});
        P offshore{-203,26};
        part(8,L"穿过沙滩",L"基地车、侦察车与维修车可以涉海。英雄和工程师也能直接下水。",L"岸边机动    /    右键移动",[&](int i){
            if(i==14)g.give(Group{scout.id,hero.id,repair.id},{Act::Move,{-212,16}});
            if(i==23){select(m);aimAt(offshore);}
            if(i==48)app.move({-1,-1});
            if(i>60)app.setView(m.p+P{-2,0},36);
        });
        requireClip(m.seaborne&&hero.seaborne&&scout.seaborne&&repair.seaborne,"amphibious crossing");
        select(m);setShot(m.p,44);
        part(5,L"海上指挥部",L"选择空旷水面展开。兵营、重工厂和机场保留在陆地，船厂仍需海面。",L"基地车    /    F  展开",[&](int i){
            if(i==15)keyPress(SDLK_F,L"F   展开基地");
            if(i==105)keyPress(SDLK_B,L"B   建筑");
        });
        requireClip(m.kind==K::Base,"offshore HQ");
    }
    {
        auto& g=setup({-220,54},32,Faction::Gale);
        const auto& district=g.arena.mines[7];
        auto& refinery=scene(g,0,K::Refinery,district.pad);
        auto& miner=scene(g,0,K::Hauler,district.unloadPoint());
        requireClip(g.give(Group{miner.id},{Act::Mine,district.p,0,7})==1,"sea mine order");
        for(int i=0;i<40;i++){g.tick();g.sounds.clear();}
        select(miner);
        part(10,L"海上金矿",L"精炼厂建在配套地基上。矿车在金矿与精炼厂之间往返，陆矿、海矿收入相同。",L"一矿一车    /    10 秒 +250",[&](int i){
            if(i==10)app.move(app.view.project(district.p,1.f));
            if(i==56)app.move({-1,-1});
            if(i>175)app.setView(P{-220,54}+P{bound((i-175)*.042f,0.f,4.f),0},33.f);
        });
        requireClip(g.sides[0].earned==Ore::value&&refinery.seaborne,"sea mining delivery");
    }
    {
        auto& g=setup({0,-116},38);
        auto& station=g.relays[0];
        setShot(station.p,38);
        auto& eng=scene(g,0,K::Engineer,station.p+P{12,0});
        scene(g,0,K::Frigate,station.p+P{-7,5});
        select(eng);app.production=1;app.infantryTab=true;
        part(8,L"工程师占领补给站",L"靠近后作业 4 秒，成功后消耗一名工程师。补给站被摧毁后永久消失。",L"首占 +500    /    每 5 秒 +30",[&](int i){
            if(i==12)aimAt(station.p,true,1.3f);
            if(i==38)app.move({-1,-1});
            if(station.side==0&&app.current()!=&station)select(station);
        });
        requireClip(station.side==0,"offshore capture");
    }
    {
        auto& g=setup({-146,15},42);
        auto& house=g.houses[0];
        Group infantry;
        for(int i=0;i<6;++i)infantry.push_back(scene(g,0,i==0||i==5?K::Rocket:K::Rifle,house.p+P{-10.f+(i%2)*2.f,-2.f+(i/2)*2.f}).id);
        app.choose(infantry);app.production=1;app.infantryTab=true;
        part(7,L"街角火力点",L"每座中立楼房可驻扎 6 名步兵，驻军会向附近的敌人开火。选中楼房按 F 撤出。",L"右键进驻    /    F 撤离",[&](int i){
            if(i==10)aimAt(house.p,true,1);
            if(i==27)app.move({-1,-1});
            if(i==93){
                requireClip(house.passengers.size()==6,"garrison seating");
                select(house);
                for(int j=0;j<3;j++)scene(g,1,K::Rifle,house.p+P{9.f,j*1.6f-1.6f});
            }
            if(i==166)keyPress(SDLK_F,L"F   撤出");
        });
        requireClip(house.passengers.empty(),"evacuation");
    }
    {
        auto& g=setup({-74,6},29);
        auto& tower=scene(g,0,K::Bastion,{-83,3});
        auto& rail=scene(g,0,K::Citadel,{-86,10});
        for(int i=0;i<6;i++)scene(g,0,K::Wall,{-79.f,float(i*2+1)});
        select(tower);app.production=4;
        Group assault;
        for(int j=0;j<5;j++)
            assault.push_back(scene(g,1,j==1?K::Siege:K::Tank,{-56.f+j%2*3.f,1.f+j*2.8f}).id);
        g.give(assault,{Act::Advance,{-83,5}});
        part(7,L"纵深防御",L"T2 双联炮台压制装甲，T3 磁轨要塞能打到 26 格外。重型防线需要充足供电。",L"防御建筑    /    T2 · T3",[&](int i){
            if(i==78)select(rail);
            app.setView({-71.f-std::min(i*.026f,5.f),6.f},28+i*.018f);
        });
        requireClip(rail.lastFire>0&&tower.lastFire>0,"fortifications did not fire");
    }
    {
        auto& g=setup({86,10},25,Faction::Gale);
        auto& cannon=scene(g,0,K::Bombard,{65,10});
        auto& own=scene(g,0,K::Hauler,{106,11});
        scene(g,1,K::Refinery,{115,9});
        for(int j=0;j<5;j++)scene(g,1,K::Wall,{109,float(6+j*2)});
        select(cannon);app.production=1;app.infantryTab=false;
        P point{109,10};
        part(7,L"远距离破墙",L"射程 46 格，近身有 10 格盲区。注意墙旁的己方矿车，爆炸会造成一半友伤。",L"Ctrl + 右键    /    X 停火",[&](int i){
            if(i==0){
                app.key(SDLK_LCTRL,true,false);aimAt(point);app.key(SDLK_LCTRL,false,false);
                stamp(L"Ctrl + 右键");
            }
            if(i>27){
                float t=bound((i-27)/31.f,0.f,1.f);t=t*t*(3-2*t);
                app.setView({86.f+22.f*t,10},25.f+18.f*t);
                app.move({-1,-1});
            }
            if(i==180)keyPress(SDLK_X,L"X   停火");
        });
        requireClip(cannon.lastFire>0&&own.ratio()<1,"bombardment splash");
    }
    {
        auto& g=setup({-63,10},47,Faction::Gale);
        auto& tank=scene(g,0,K::Hauler,{-72,10});
        for(int i=0;i<3;++i)scene(g,1,K::Rifle,{-66.f+2.f*i,10});
        select(tank);app.production=1;
        part(5,L"越过步兵防线",L"矿车碾压等级 1。注意车体越过目标时的起伏，步兵倒地后保留 3 秒。",L"右键移动    /    行进碾压",[&](int i){
            if(i==7)aimAt({-56,10});
            if(i>=18){app.move({-1,-1});app.setView({std::min(-61.f,tank.p.x+3),10},50);}
        });
        requireClip(g.sides[0].crushed>=2,"ram demo");
    }
    {
        auto& g=setup({-74,12},39);
        auto& field=scene(g,0,K::Airfield,{-80,12});
        scene(g,0,K::Academy,{-90,8});
        scene(g,0,K::Lab,{-90,16});
        auto& jet=scene(g,0,K::Interceptor,{-75,11});
        scene(g,0,K::Bomber,{-85,20});
        select(field);app.production=3;
        part(4,L"跑道与机位",L"每座机场分配 5 个固定翼机位，排队生产时即预留。直升机、运输机不占机位。",L"K 空军    /    机位 2 → 5",[&](int i){
            if(i==20||i==39||i==58)pressAt(locateButton(Op::Buy,ix(K::Interceptor)));
            if(i==84)app.move({-1,-1});
        });
        requireClip(field.slots==5,"slots");
        select(jet);setShot({-73,10},37);
        for(int j=0;j<3;j++)scene(g,1,K::Lift,{-66.f+1.2f*j,7.f+3.5f*j});
        bool empty=false,landed=false,reloaded=false;
        part(6,L"截击机拦截",L"每架携带 4 发高伤害导弹。最后一发离架后，飞机会自动寻找可用机场。",L"截击机    /    4 发导弹",[&](int i){
            empty|=!jet.rounds;
            if(i>112)app.setView({-73.f-bound((i-112)*.11f,0.f,7.f),11},37);
        });
        requireClip(empty,"missile use");
        setShot(field.p,48);
        part(6,L"补给后再出动",L"截击机装填 4 秒，轰炸机补给 6 秒。缺电会暂停装填，恢复后继续执行命令。",L"作战补给    /    铸潮 0.11.2",[&](int i){
            landed|=jet.onPad();
            reloaded|=jet.rounds==magazine(jet.kind);
            if(i>96)app.setView(field.p,48-(i-96)*.15f);
        },true);
        requireClip(landed&&reloaded,"airfield turn-around");
    }
    requireClip(frames==90*fps,"duration");
}
