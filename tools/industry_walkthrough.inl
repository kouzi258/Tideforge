// Native capture with one continuous three-site takeover and a separate
// base opening. Only the engineers and the approach positions are staged.
void runIndustry(bool proof){
    prepareClip(proof,"qa/industry/film");
    app.largeMap=false;app.difficulty=-1;app.mist=false;
    app.start();
    {
        auto& g=app.sim();g.begin();g.messages.clear();app.toast.clear();
        const auto initial=g.sides[0].cash;
        auto take=[&](int index,const wchar_t* title,const wchar_t* info,const wchar_t* action){
            auto& node=g.relays[index];
            const auto initialSupply=g.sides[0].seaIncome;
            P position=g.littoral.nearest(node.p+P{index==1?-5.f:5.f,2});
            Id agent=g.spawn(0,K::Engineer,position);
            g.refresh();g.visibility();app.choose({agent});
            app.setView(node.p+P{0,1},41);
            XY target=app.view.project(node.p,node.spec().height*.42f);
            const XY startPoint=app.view.project(position,1.f);
            part(7,title,info,action,[&](int i){
                glide(i,5,24,startPoint,target);
                if(i==25)pressAt(target,true);
                if(i==54)app.move({-1,-1});
                if(node.side==0&&app.current()!=&node)app.choose({node.id});
                if(i>40)app.setView(node.p+P{0,1},41.f+(i-41)*.029f);
            });
            requireClip(node.side==0&&!g.find(agent)&&node.claimed,"engineer takeover");
            requireClip(g.sides[0].seaIncome>=initialSupply+firstSupply,"first occupation prize");
        };
        take(2,L"内陆补给站",L"工程师右键接管，需要 4 秒。每站首次占领可得 500，易手后不重复发放。",L"断潮湾  /  1 座陆站  ·  2 座海站");
        take(0,L"北部海域",L"工程师可以游到海上。占领后，每座补给站每 5 秒提供 30 资金。",L"海陆同价    /    每站每分钟 360");
        take(1,L"南部海域",L"这是最后一座补给站。海上站还能维修附近友舰，摧毁后将永久消失。",L"工程师接管    /    首占奖励合计 1,500");
        const int after=g.sides[0].seaIncome;
        app.choose({});app.fit();highlightStations=true;
        part(5,L"三座补给站全占",L"三站分别计时，每 5 秒合计获得 90。医院与汽修厂提供全图恢复。",L"持续收入    /    每分钟 1,080",[&](int){});
        highlightStations=false;
        requireClip(g.sides[0].seaIncome==after+3*supplyPayment&&g.sides[0].cash==initial+g.sides[0].seaIncome,"three-station ledger");
    }
    app.start();
    {
        auto& g=app.sim();g.begin();
        auto base=g.first(0,K::MCV)->id;requireClip(g.use(base),"MCV deployment");
        for(int i=0;i<65;++i){g.tick();g.sounds.clear();}
        auto* post=g.find(base);
        auto& mine=g.arena.mines[0];
        const P centre=(mine.pad+mine.p)*.5f;
        app.choose({base});app.setView(centre+P{3,9},24);app.production=0;
        XY card=locateButton(Op::Buy,ix(K::Refinery));
        part(7,L"一个基地，两栏并行",L"开局有 4,400。花 2,500 预制精炼厂，同时在防御栏预制一座防空塔。",L"主建筑  B    /    防御  Shift + B",[&](int i){
            glide(i,3,22,card+XY{-218,-80},card);
            if(i==23)pressAt(card);
            if(i==53){combine(SDLK_LSHIFT,SDLK_B,L"Shift + B    防御");card=locateButton(Op::Buy,ix(K::Sam));}
            glide(i,57,80,lastPress,card);
            if(i==81)pressAt(card);
            if(i==90)app.move({-1,-1});
        });
        requireClip(post->queue.size()==2&&post->queue[0].fraction>0&&post->queue[1].fraction>0,"parallel jobs");
        for(int i=0;i<120&&post->readyKit(K::Refinery)<0;++i){g.tick();g.sounds.clear();}
        requireClip(post->readyKit(K::Refinery)>=0,"refinery ready");
        keyPress(SDLK_B);app.setView(centre+P{1,2},34);
        card=locateButton(Op::Buy,ix(K::Refinery));
        XY foundation=app.view.project(mine.pad);
        int cash=g.sides[0].cash;
        part(15,L"一座金矿，一辆矿车",L"点金色地基放下精炼厂。矿车随厂出动，每 10 秒交矿 250，正常运转每分钟 1,500。",L"固定地基    /    海陆金矿同价",[&](int i){
            if(i==6)pressAt(card);
            glide(i,8,32,card,foundation);
            if(i==33)pressAt(foundation);
            if(i==40)app.move({-1,-1});
            if(i==78)if(auto* ref=g.first(0,K::Refinery))app.choose({ref->id});
            if(i>=84)app.setView(centre+P{1,2},34.f+std::min(i-84,174)*.045f);
        },true);
        requireClip(g.count(0,K::Hauler)==1&&g.sides[0].cash==cash+Ore::value&&g.sides[0].earned==250,"first ore payment");
    }
    requireClip(frames==48*fps,"industry duration");
}
