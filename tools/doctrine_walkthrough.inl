// All actions use the shipped game code at its normal simulation rate.
// After the opening, each chapter uses an explicitly staged training force.
void runDoctrine(bool proof){
    prepareClip(proof,"qa/v09/film");
    app.largeMap=true;app.mist=true;
    constexpr auto sea=Faction::Seawall, gale=Faction::Gale;
    const P axis{140,26};
    auto shot=[&](P p,float zoom){app.setView(p,zoom);app.move({-1,-1});};
    auto setup=[&](Faction side,bool fog=false)->Game&{
        app.player=side;app.enemy=rival(side);app.mist=fog;
        app.start();
        auto& g=app.sim();g.difficulty=-1;g.entities.clear();
        for(int s:{0,1}){
            g.spawn(s,K::Base,g.arena.bases[s]);
            for(auto p:{P{-28,11},P{-30,2},P{-28,19}})g.spawn(s,K::Plant,g.arena.home(s,p*(s?-1.f:1.f)));
            g.spawn(s,K::Refinery,g.arena.home(s,P{-20,12}*(s?-1.f:1.f)));
        }
        g.begin();app.choose({});g.refresh();g.visibility();return g;
    };
    auto unit=[&](int owner,K kind,P where)->Entity&{
        auto& g=app.sim();auto& e=*g.find(g.spawn(owner,kind,where));
        e.shot=120;e.yaw=e.turret=owner?pi:0.f;
        g.refresh();g.visibility();return e;
    };
    auto focus=[&](Entity& u,P at,float zoom){app.choose({u.id});shot(at,zoom);};
    auto target=[&](int i,P aim,int at=15,int end=49){
        XY to=app.view.project(aim);
        if(i==at)keyPress(SDLK_F,L"F");
        glide(i,at,end,to+XY{-191,-121},to);
        if(i==end+1){pressAt(to);stamp(L"左键确认",22);}
        if(i==end+15)app.move({-1,-1});
    };
    {
        const auto menuPoint=locateButton(Op::Setup,0);
        XY startPoint{};
        part(4,L"守势与突袭",L"从基地车开局，看 AI 如何应对步兵。随后用预置部队演练技能。",L"铸潮    /    实机演练    ·    0.11.2",[&](int i){
            glide(i,5,27,menuPoint+XY{184,-79},menuPoint);
            if(i==28){pressAt(menuPoint);startPoint=locateButton(Op::Begin,0);}
            glide(i,42,79,menuPoint,startPoint);
            if(i==80){pressAt(startPoint);app.sim().difficulty=-1;}
            if(i==92)app.move({-1,-1});
        });
        requireClip(app.page==Page::Match,"opening");
        part(5,L"从基地车开始",L"展开指挥部，预制发电站。先按空格暂停，再按 F2 选择存档位。",L"海堤工业    /    F 展开基地",[&](int i){
            if(i==11)keyPress(SDLK_F,L"F    展开");
            if(i==119)keyPress(SDLK_Q,L"Q    发电站");
        });
        auto* hq=app.sim().first(0,K::Base);
        requireClip(hq&&!hq->queue.empty()&&hq->queue.front().kind==K::Plant,"opening production");
    }
    {
        // A paid attack against the same impossible opponent used in skirmishes.
        app.largeMap=false;app.difficulty=3;app.player=sea;app.enemy=gale;app.mist=true;
        app.start();auto& match=app.sim();TestPilot pilot(1);
        requireClip(match.use(match.first(0,K::MCV)->id),"skirmish opening");
        while(match.frame<95*20){pilot.decide(match,match.frame);match.tick();match.sounds.clear();}
        app.accum=0;app.timeOfDay=match.clock;
        app.choose(match.military(0));shot({20,-10},24);
        int lastFrame=-1;bool wallSeen=false;
        part(9,L"对手把墙筑在集结点外",L"蓝军步兵压境，红方 AI 调用指挥部预制围墙，保留出兵通道。",L"断潮湾    /    脚本进攻 · 不可能 AI",[&](int i){
            if(match.frame!=lastFrame){lastFrame=match.frame;pilot.decide(match,lastFrame);}
            float t=bound((i-30)/130.f,0.f,1.f);t=t*t*(3-2*t);
            app.setView({20+9*t,-10-5*t},24+7*t);
            for(auto& b:match.entities)if(b.alive&&b.side&&b.kind==K::Wall&&match.visible(b.p))wallSeen=true;
        });
        requireClip(match.brain.wallRuns&&wallSeen,"AI screen not visible");
        app.largeMap=true;
    }
    {
        auto& g=setup(sea);
        auto& truck=unit(0,K::Hauler,axis+P{-6,5});
        auto& foot=unit(0,K::Rifle,axis+P{-5,0});
        auto& tank=unit(0,K::Tank,axis+P{4,4});
        unit(0,K::Scout,axis+P{0,-7});
        auto& guard=unit(0,K::Siege,axis+P{1,7});
        focus(truck,truck.p,38);
        part(6,L"把建造范围带去前线",L"矿车停下采矿，架起施工信标。建筑仍由后方指挥部预制。",L"两军通用    /    F 展开与收拢",[&](int i){
            if(i==26)keyPress(SDLK_F,L"F    施工信标");
            if(i>45)app.setView(truck.p,38-19*bound((i-45)/100.f,0.f,1.f));
        });
        requireClip(truck.anchored&&g.first(0,K::Base)->queue.empty(),"relay orders");
        focus(foot,axis,35);
        part(6,L"在路口修一座野战堡",L"选定一片空地，完工才扣费。施工的步兵会自动进驻，到期后撤出。",L"海堤工业    /    岸防步兵",[&](int i){
            target(i,axis);
            if(i==156&&g.houses.back().fieldFort)app.choose({g.houses.back().id});
        });
        requireClip(g.houses.back().fieldFort&&g.houses.back().passengers.size()==1,"fort entry");
        focus(guard,axis+P{0,4},38);
        part(5,L"磐岳列阵",L"超重坦克驻车，为身边的车辆和步兵提供护盾。移动会收起盾阵。",L"海堤工业    /    F 列阵护盾",[&](int i){
            if(i==27)keyPress(SDLK_F,L"F    列阵");
            if(i==90){unit(1,K::Tank,axis+P{12,4}).shot=0;tank.shot=0;}
        });
        requireClip(guard.bracedHull()&&tank.shield>0,"guard formation");
        auto& group=unit(1,K::Rifle,axis+P{9,2});
        unit(1,K::Rifle,axis+P{10,1});unit(1,K::Rifle,axis+P{11,2});
        focus(tank,axis+P{6,4},39);
        part(6,L"换弹拆散步兵群",L"砺石在穿甲主炮和短榴弹炮之间切换。榴弹会误伤，别贴着友军开炮。",L"海堤工业    /    F 换炮",[&](int i){
            if(i==24)keyPress(SDLK_F,L"F    榴弹炮");
            if(i==45)pressAt(app.view.project(group.p),true);
            if(i==59)app.move({-1,-1});
        });
        requireClip(tank.alternate&&(!group.alive||group.ratio()<1),"howitzer volley");
    }
    {
        auto& g=setup(sea,true);P p=axis+P{23,0};
        auto& scout=unit(0,K::Scout,axis);
        unit(1,K::Factory,p+P{4,-3});unit(1,K::Tank,p+P{2,3});unit(1,K::Siege,p+P{6,4});
        focus(scout,axis+P{10,0},24);
        requireClip(!g.visible(p),"flare staging");
        part(6,L"先看清雾里的目标",L"侦察车向迷雾发射照明弹，短暂照亮敌军集结区。",L"海堤工业    /    F 指定位置",[&](int i){
            target(i,p);
            if(i>68){
                float t=bound((i-68)/75.f,0.f,1.f);t=t*t*(3-2*t);
                app.setView(axis+P{10+14*t,0},24+9*t);
            }
        });
        requireClip(!g.scans.empty()&&g.visible(p),"flare visibility");
    }
    {
        auto& g=setup(gale);
        auto& hero=unit(0,K::Hero,axis+P{-5,0});
        auto& guard=unit(1,K::Siege,axis);
        auto& screen=unit(1,K::Tank,axis+P{0,5});
        unit(1,K::Tank,axis+P{0,-5});
        focus(hero,axis,39);
        requireClip(g.use(guard.id),"enemy guard formation");
        part(6,L"流萤切断盾阵",L"从侧翼突进，划过正在列阵的磐岳。守军失去护盾，后排趁机开火。",L"岚翼联邦    /    F 折光突袭",[&](int i){
            target(i,axis+P{5,0},31,76);
            if(i==105){hero.shot=0;unit(0,K::Tank,axis+P{-8,3}).shot=0;}
        });
        requireClip(!guard.bracedHull()&&!screen.shield&&hero.p.x>axis.x,"failed to cut shield");
    }
    {
        setup(gale);
        auto& t=unit(0,K::Tank,axis+P{-5,0});
        auto& armor=unit(1,K::Siege,axis+P{5,0});
        unit(0,K::Scout,axis+P{-6,5});unit(1,K::Tank,axis+P{6,-5});
        focus(t,axis,39);
        part(5,L"拉开距离打重甲",L"飞镰换上远射程反甲导弹。碰到敌军拦截网时，可以切回主炮。",L"岚翼联邦    /    F 切换导弹",[&](int i){
            if(i==23){keyPress(SDLK_F,L"F    导弹");t.shot=.95f;}
            if(i==42)pressAt(app.view.project(armor.p),true);
            if(i==70)app.move({-1,-1});
        });
        requireClip(t.alternate&&armor.ratio()<1,"guided attack");
    }
    {
        auto& g=setup(gale);
        auto& sapper=unit(0,K::Sapper,axis+P{-7,0});
        auto& prey=unit(1,K::Siege,axis+P{4,0});
        unit(1,K::Rifle,axis+P{3,-2});unit(1,K::Rifle,axis+P{3,2});
        focus(sapper,axis,42);
        part(5,L"火力来不及转向时",L"锁定敌车后冲锋，接触或被碾压都会引爆。抵达前按 X 可以中止。",L"岚翼联邦    /    F 殉爆冲锋",[&](int i){
            target(i,prey.p,20,60);
        });
        requireClip(!sapper.alive&&prey.ratio()<1,"sapper contact");
        Id airport=unit(0,K::Airfield,axis+P{-19,0}).id;
        auto& jet=unit(0,K::Interceptor,axis+P{-9,0});jet.home=jet.hangar=airport;
        g.refresh();g.visibility();focus(jet,axis+P{-1,0},36);
        part(5,L"雨燕最后一次俯冲",L"用整架截击机换一次对地或对舰攻击。余弹越多，爆炸威力越强。",L"岚翼联邦    /    F 决死俯冲",[&](int i){
            target(i,prey.p,20,64);
        });
        requireClip(!jet.alive&&!g.find(airport)->slots,"dive and release slot");
    }
    {
        auto& g=setup(gale);
        auto& mortar=unit(0,K::Mortar,axis+P{-7,0});
        auto& foam=unit(1,K::Mortar,axis+P{10,4});
        unit(1,K::Wall,axis+P{3,6});unit(1,K::Wall,axis+P{3,4});unit(1,K::Wall,axis+P{3,-6});unit(1,K::Wall,axis+P{3,-4});
        P breach=axis+P{3,0};focus(mortar,axis+P{1,0},35);
        part(7,L"封住缺口，再看反制",L"岚翼用燃烧弹封路。海堤迫击炮能扑灭地火，烟幕也会保护穿过的敌人。",L"短翅焚道弹    /    山雀泡沫烟幕",[&](int i){
            target(i,breach,10,39);
            if(i==135){
                requireClip(!g.zones.empty()&&g.use(foam.id,breach),"foam response");
                stamp(L"对方施放    泡沫烟幕",44);
            }
        });
    }
    auto strike=[&](Faction side,K weapon,int seconds,const wchar_t* name,const wchar_t* note,bool last=false){
        auto& g=setup(side);bool strong=weapon==K::Orbital;
        unit(0,K::Academy,{115,-28});unit(0,K::Lab,{124,-28});unit(0,K::Plant,{130,-28});
        auto& gun=unit(0,weapon,{122,-20});gun.cooldown=0;
        for(int i=-1;i<=1;i++)for(int j=-1;j<=1;j++){
            P p=axis+P{8.f*i,7.f*j};
            if(i==-1&&!j){unit(0,K::Tank,p);unit(0,K::Rifle,p+P{2,2});continue;}
            unit(1,i==j?K::Factory:K::Tank,p);
        }
        focus(gun,axis,strong?20.f:16.f);app.production=4;
        part(seconds,name,note,side==sea?L"海堤工业    /    战略支援":L"岚翼联邦    /    战略支援",[&](int i){
            target(i,axis,6,30);
            if(i==40)requireClip(g.pending(gun.id)!=nullptr,"superweapon not targeting");
            if(i>43){
                float t=bound((i-43)/(fps*warnTime(weapon)),0.f,1.f);
                app.setView(axis,(strong?20.f:16.f)+(side==gale&&strong?3:6)*t);
            }
        },last);
        requireClip(!g.pending(gun.id)&&gun.cooldown>0,"superweapon not activated");
    };
    strike(sea,K::Pulse,7,L"静海复位",L"解除友军的封锁、减速和定身，同时让敌方机械和建筑停摆。");
    strike(gale,K::Pulse,7,L"风眼狂潮",L"敌军短暂失去行动能力。己方突击部队提速强攻，也更容易被击倒。");
    strike(sea,K::Orbital,9,L"穹顶聚焦",L"聚焦光束打击敌军。跟进到落点的友军会同时获得一层护盾。");
    strike(gale,K::Orbital,10,L"天火星落",L"先打穿中心，再用环形分弹封锁撤退路线。进入落区前注意第二轮爆炸。",true);
}
