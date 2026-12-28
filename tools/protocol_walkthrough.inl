// Recorded by the native game. Each chapter resets the map, and only the
// combat fixtures after chapter two start with advanced doctrines unlocked.
void runProtocols(bool proof){
    prepareClip(proof,"qa/v11/film");
    using D=ProtocolId;
    constexpr Faction sea=Faction::Seawall, gale=Faction::Gale;
    app.difficulty=-1;app.mist=false;app.largeMap=true;
    auto scene=[&](Faction who,bool advanced=false)->Game&{
        app.player=who;app.enemy=rival(who);
        app.start(false,true,advanced);
        auto& g=app.sim();g.difficulty=-1;g.begin();
        app.choose({g.first(0,K::Base)->id});app.production=0;
        app.view.elevation=.85f;g.messages.clear();app.toast.clear();
        app.move({-10,-10});return g;
    };
    auto prep=[&](std::initializer_list<D> choices){
        auto& g=app.sim();g.protocols[0].merit=protocolThresholds.back();
        for(auto id:choices)requireClip(g.learnProtocol(0,id),"invalid fixture branch");
        g.messages.clear();
    };
    auto unit=[&](int s,K k,P p,float wait=.14f,float hp=1.f){
        auto& g=app.sim();Id id=g.spawn(s,k,p);auto& u=*g.find(id);
        u.yaw=u.turret=s?pi:0;u.shot=wait;u.hp*=hp;return id;
    };
    auto focus=[&](P p,float zoom,const Group& ids,int tab=1){
        auto& g=app.sim();g.refresh();g.visibility();
        app.choose(ids);app.production=tab;app.setView(p,zoom);
    };
    auto dispatch=[&](int i,int initFrame,int commit,D what,P at,bool useIcon=false){
        if(i<initFrame||i>commit+10)return;
        int num=0;
        while(num<5&&supportKey(app.player,num)!=what)++num;
        requireClip(num<5,"missing protocol shortcut");
        if(i==initFrame){
            if(useIcon)pressAt(locateButton(Op::ProtocolAim,int(what)));
            else{
                std::wstring title=L"Alt + ";
                title+=wchar_t(L'A'+supportKeys[num]-SDLK_A);
                combine(SDLK_LALT,supportKeys[num],title.c_str());
            }
            requireClip(app.mode==Mode::Protocol&&app.supportId==what,"protocol shortcut");
        }
        XY target=app.view.project(at);
        glide(i,initFrame,commit-4,useIcon?lastPress:target+XY{-146,-93},target);
        if(i==commit){
            auto& t=app.sim().protocols[0];int prev=t.casts;
            pressAt(target);
            requireClip(app.mode==Mode::Normal&&prev+1==t.casts,"support not cast");
        }
        if(i==commit+10)app.move({-10,-10});
    };
    auto fire=[&](int i,int initFrame,int commit,P at){
        XY target=app.view.project(at);
        if(i==initFrame)keyPress(SDLK_F,L"F    选择落点");
        glide(i,initFrame,commit-3,target+XY{-153,-92},target);
        if(i==commit)pressAt(target);
        if(i==commit+9)app.move({-10,-10});
    };
    const P mid{-85,5};
    {
        auto& g=scene(sea,true);
        P base=g.arena.bases[0];
        XY dock=app.protocolDock().center(),node{},learn{};
        part(7,L"战地协议   /   海堤工业",L"建筑上方的标识与建造栏一致。点击小地图上方的协议栏，开局就能学习一项。",L"实机演示  ·  部队和部分点数预置",[&](int i){
            app.setView(base+P{.7f,-1.5f},15.4f+.017f*std::min(70,i));
            glide(i,29,68,{634,468},dock);
            if(i==70){pressAt(dock);node=locateButton(Op::ProtocolPick,3);}
            glide(i,73,103,dock,node);
            if(i==104){pressAt(node);learn=locateButton(Op::ProtocolLearn,0);}
            glide(i,129,155,node,learn);
            if(i==160)pressAt(learn);
            if(i==168)app.move({-10,-10});
        });
        requireClip(!app.popup()&&g.hasProtocol(0,D::Aviation)&&!g.protocols[0].points(),"first aviation point");
    }
    {
        auto& g=scene(sea);
        requireClip(g.learnProtocol(0,D::Hull),"armor");
        // Reach the mid-game via ordinary passive income. A five-second
        // clip cannot cross the next threshold without actual casualties.
        for(int i=0;i<130*20;++i){g.tick();g.sounds.clear();}
        const int before=g.protocols[0].lossMerit;
        requireClip(!g.protocols[0].points()&&g.protocols[0].merit+5*protocolPerSecond<protocolThresholds[1],"mid-game protocol timing");
        g.messages.clear();Group team;
        for(int j=0;j<4;j++){
            float z=-5.7f+3.85f*j;
            team.push_back(unit(0,j==0?K::Scout:K::Tank,mid+P{-4.2f,z},.1f+.17f*j,j<2?.095f:.74f));
            unit(1,j==3?K::Scout:K::Tank,mid+P{4.1f,z},.33f+.41f*j);
            for(int s=0;s<2;s++){
                unit(s,K::Rifle,mid+P{s?2.95f:-2.95f,z+1.33f},.17f*j);
                unit(s,j==0?K::Marksman:K::Rocket,mid+P{s?6.4f:-6.4f,z-.5f},.43f+.35f*j);
            }
        }
        unit(0,K::Gun,mid+P{-10,2},.8f);
        unit(1,K::Gun,mid+P{10,-2},.5f);
        focus(mid,37,team,1);
        part(5,L"中盘交火   /   战损加速",L"注意左下角。部队被敌人击毁时，协议经验会立即增加，攒满一段便获得新点数。",L"曳光弹  ·  穿甲炮  ·  反甲火箭",[&](int i){
            app.setView(mid+P{-1.3f+.012f*i,1.35f},37.5f-.028f*i);
        });
        requireClip(g.protocols[0].points()>0&&g.protocols[0].lossMerit>before,"expected points from real losses");
    }
    auto front=[&](Faction f){
        scene(f);
        Group line;
        for(int j=0;j<4;j++){
            float z=-5.65f+3.7f*j;
            line.push_back(unit(0,j%2?K::Tank:K::Siege,mid+P{-6.f+.51f*(j%2),z},.18f+.37f*j));
            unit(1,j==1?K::Siege:K::Tank,mid+P{6.f+.66f*(j%2),z},.42f+.22f*j);
            for(int s=0;s<=1;++s)unit(s,j%2?K::Rifle:K::Rocket,mid+P{s?4.2f:-4.f,z+1.3f},.26f+.44f*j);
        }
        unit(0,K::Gun,mid+P{-10.5f,-3.5f},.49f);
        unit(1,K::Gun,mid+P{10,-4.2f},1.07f);
        unit(1,K::Barrage,mid+P{11,4.1f},.36f);
        focus(mid+P{0,1.34f},31,line,1);
        app.sim().give(line,{Act::Advance,mid+P{6,0}});
    };
    {
        front(sea);
        prep({D::Hull,D::Dome,D::EMP,D::Recovery,D::Swarm});
        part(7,L"岸防工程   /   守住阵线",L"先给前排撑起穹顶，再用静电潮汐锁住对方装甲。最后呼叫维修蜂群接手抢修。",L"左侧图标  ·  左键确定落点",[&](int i){
            dispatch(i,5,31,D::Dome,mid+P{-4,0},true);
            dispatch(i,51,73,D::EMP,mid+P{7,0});
            dispatch(i,134,153,D::Swarm,mid+P{-2,0});
        });
    }
    {
        auto& g=scene(sea);
        const P ocean{34,-146};
        Id ship=unit(0,K::Cruiser,ocean+P{-10,0},5.f);
        for(int s=0;s<2;++s){
            float sign=s?1.f:-1.f;
            unit(s,K::Frigate,ocean+P{6*sign,-5.6f},.12f+s*.38f);
            unit(s,K::Sub,ocean+P{5.5f*sign,5.f},.93f+s*.42f);
        }
        unit(1,K::Cruiser,ocean+P{8,.5f},.44f);
        unit(1,K::Cutter,ocean+P{9,6},2.f);
        focus(ocean+P{0,1.6f},31,{ship},2);
        app.view.elevation=.72f;
        part(5,L"舰炮齐射   /   水面交火",L"看水下鱼雷拖出的航迹。大口径炮弹越过舰艏，在海面炸起水柱。",L"F    舷侧齐射",[&](int i){
            fire(i,12,34,ocean+P{7,.5f});
            if(i>45)app.setView(ocean+P{.02f*(i-45),1.6f},31+.025f*(i-45));
        });
        requireClip(g.find(ship)&&g.find(ship)->cooldown>0,"naval barrage");
    }
    {
        auto& g=scene(gale,true);
        g.protocols[0].merit=protocolThresholds[2];
        app.setView(g.arena.bases[0]+P{1,-2.35f},16.4f);
        XY pick{};
        part(6,L"战地协议   /   岚翼联邦",L"战斗会在配点时暂停。连续学习同一条路线，解锁突击战团的破阵空降。",L"F9    打开协议树     Enter    学习",[&](int i){
            if(i==49){keyPress(SDLK_F9);pick=locateButton(Op::ProtocolLearn,0);}
            glide(i,56,83,{520,312},pick);
            for(int at:{87,115,148})if(i==at)pressAt(pick);
            if(i==156)app.move({-10,-10});
        });
        requireClip(g.hasProtocol(0,D::Drop)&&!app.popup(),"drop unlocked");
    }
    {
        front(gale);
        prep({D::Pursuit,D::Frenzy,D::Drop,D::Racks,D::Flare});
        auto& g=app.sim();
        part(6,L"突击战团   /   里应外合",L"赤线突击能加速推进，但会让部队更容易受伤。将空降队投到对方炮兵身后。",L"Alt + Q    突击     Alt + W    空降",[&](int i){
            dispatch(i,3,21,D::Frenzy,mid+P{-4.7f,0});
            dispatch(i,40,66,D::Drop,mid+P{10,0},true);
            if(i>78)app.setView(mid+P{.038f*(i-78),1.34f},31+.026f*(i-78));
        });
        requireClip(std::any_of(g.entities.begin(),g.entities.end(),[](auto& u){return u.reinforcement;}),"squad landed");
    }
    {
        auto& g=scene(gale);
        Id id=g.first(0,K::Bomber)->id;
        auto* plane=g.find(id);
        plane->p=mid+P{-8,0};plane->shot=3;plane->yaw=0;
        for(int j=-2;j<=2;j++){
            unit(1,j==0?K::Siege:K::Tank,mid+P{3.f+j*3.73f,-.5f*j});
            unit(1,j%2?K::Rocket:K::Rifle,mid+P{2.55f+j*3.73f,-.5f*j+2});
        }
        prep({D::Racks});
        focus(mid+P{0,0},37,{id},3);
        int count=0;
        part(5,L"裂羽挂架   /   扩展弹舱",L"升级后，岚翼轰炸机的技能从三枚扩展到五枚。弹舱清空后，飞机自动回场补给。",L"F    轰炸机主动技能",[&](int i){
            fire(i,7,32,mid+P{3,-.2f});
            count=std::max(count,int(std::count_if(g.shots.begin(),g.shots.end(),[&](auto& b){return b.from==id&&b.ammo==Hit::Bomb;})));
            if(i>42)app.setView(mid+P{std::min(3.4f,.045f*(i-42)),0},37+.028f*(i-42));
        });
        requireClip(count>0&&g.find(id)->flight==Flight::Return,"bomber strike or automatic return failed");
    }
    {
        scene(gale);
        prep({D::Racks,D::Flare,D::Run,D::Bounty,D::Mines});
        Group spotters;
        for(int j=-3;j<=3;++j){
            P center=mid+P{j*3.72f,-j*.88f};
            unit(1,j%2?K::Tank:K::Gun,center,5.8f,.63f);
            unit(1,j%2?K::Rocket:K::Rifle,center+P{-.47f,-2.3f},5.2f);
            unit(1,K::Rifle,center+P{.61f,2.6f},5.2f);
        }
        for(int j=0;j<2;++j)spotters.push_back(unit(0,K::Scout,mid+P{-9.5f+j*4.f,-2.25f-j*.9f},4));
        focus(mid+P{0,.6f},31,spotters,1);
        part(7,L"制空猎群   /   掠火走廊",L"红框标出可能受伤的友军。右键取消，先撤侦察车，再向敌阵连投七枚炸弹。",L"Alt + R    指定轰炸中心",[&](int i){
            const auto cross=app.view.project(mid),escape=app.view.project(mid+P{-6,-15.65f});
            if(i==5)combine(SDLK_LALT,SDLK_R,L"Alt + R");
            glide(i,5,19,cross-XY{120,36},cross);
            if(i==41){
                pressAt(cross,true);
                requireClip(app.mode==Mode::Normal&&!app.sim().protocols[0].casts,"cancelled bombing");
            }
            glide(i,42,53,cross,escape);
            if(i==54){pressAt(escape,true);stamp(L"右键    撤离",17);}
            dispatch(i,63,85,D::Run,mid);
            if(i==117)for(auto id:spotters){
                auto e=app.sim().find(id);
                requireClip(e&&e->p.z<mid.z-7.5f,"scout still in blast zone");
            }
            if(i>85)app.setView(mid+P{.016f*(i-85),.6f},31+.024f*(i-85));
        },true);
    }
}
