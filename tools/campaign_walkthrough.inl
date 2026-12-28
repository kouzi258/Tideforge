// Record actual campaign play through the standard client, using its own mission clocks.
// Cuts only skip time. No scripted damage, forced kills or fabricated combatants.
void runCampaign(bool proof){
    preview=proof;previewDir="qa/campaign";
    if(preview)std::filesystem::create_directories(previewDir);
    app.autoRecord=false;app.edges=false;app.focused=true;
    app.quiet=true;app.masterMusic=0;mixer.musicLevel=0;
    auto requireResult=[](bool ok,const char* message){if(!ok)throw std::runtime_error(message);};
    auto clip=[&](int seconds,auto camera){
        app.move({-1,-1});
        for(int j=0;j<seconds*fps;j++){
            float t=float(j)/(seconds*fps-1);
            camera(t*t*(3-2*t),j);
            app.update(1.f/fps);
            frame(bound(std::min(j+1,seconds*fps-j)/7.f,0.f,1.f));
        }
    };
    auto cut=[&](int goal){
        app.speed=1;
        while(app.sim().frame<goal&&app.sim().winner<0)app.update(timeStep);
    };
    auto garrison=[&]{
        auto& h=app.sim().houses.at(1);
        requireResult(app.pointerCommand(h.p,h.id,Act::Move),"warehouse order failed");
    };
    app.chapterIndex=int(Chapter::Hold);app.campaignHub();
    clip(3,[](float,int){});
    for(int i:{2,3,4}){
        app.previewMission(i);app.paint=0;
        clip(2,[&](float t,int j){
            app.spin=.61f-t*.94f;app.pose=j>24;app.modelTurn=app.wall+1;
        });
    }
    app.apply({{},Op::Back},false);
    app.startCampaign(Chapter::Hold);
    chapter=L"02   /   港区阻击";headline=L"进驻货栈";
    caption=L"防空兵右键进驻，射程增加 3 格。选中建筑按 F 撤出。";
    clip(8,[&](float t,int j){
        app.setView({-22+8*t,2-5*t},22+8*t);
        if(j==0)garrison();
        if(j==197)app.choose({app.sim().houses.at(1).id});
    });
    requireResult(app.sim().houses.at(1).occupied==3,"missing warehouse garrison");
    app.choose({});cut(16*20+5);app.speed=0;
    headline=L"途中击落";caption=L"敌机正在投放。已跳伞的士兵仍能落地。";
    clip(8,[&](float t,int j){
        auto& c=*app.campaign;
        float x=c.flights.empty()?-6.f:app.sim().entities[c.flights.front().plane-1].p.x;
        app.setView({std::max(-6.f,x*.69f-4),-2.5f+3*t},22+6*t);
        if(j==136)caption=L"机上 3 人随飞机坠毁，另有 3 人已经跳伞。";
    });
    requireResult(app.campaign->lost[1]==3&&app.campaign->landed[1]==3,"partial interception changed");
    app.startCampaign(Chapter::Hold);
    garrison();
    for(auto& u:app.sim().entities)if(!u.side&&u.kind==K::Flak)
        app.sim().give(Group{u.id},{Act::Move,{9,4}});
    cut(15*20);app.speed=0;
    headline=L"提前拦截";caption=L"这次让防空车前移，争取在敌机投放前拦下它。";
    clip(6,[&](float t,int j){
        auto& c=*app.campaign;
        float x=c.flights.empty()?10.f:app.sim().entities[c.flights.front().plane-1].p.x;
        app.setView({std::max(9.f,x*.79f-1),-.4f+1.7f*t},24+6*t);
        if(j==121)caption=L"拦截成功，6 名敌军都没能跳伞。";
    });
    requireResult(app.campaign->lost[1]==6&&app.campaign->chutes.empty(),"early interception changed");
    app.startCampaign(Chapter::Strike);
    chapter=L"03   /   空桥反击";headline=L"燃油连爆";
    caption=L"选中装甲队，右键射击前沿防空塔旁的红色油桶。";
    auto& source=app.sim().houses.at(3);
    clip(7,[&](float t,int j){
        app.setView({7+10*t,1-4*t},19+14*t);
        if(j<24)app.move(app.view.project(source.p,1));
        if(j==23)requireResult(app.pointerCommand(source.p,source.id,Act::Move),"fuel attack");
        if(j==24)app.move({-1,-1});
        if(j==140)caption=L"命中后会引爆相邻油桶，爆炸范围内的友军也会受伤。";
    });
    requireResult(app.campaign->burned(app.sim())>=3&&app.campaign->brokenLine,"AA still operational");
    headline=L"选择落点";caption=L"按 Alt + V 指定空投点。沿南侧飞，避开北面的防空塔。";
    app.callFlight();
    constexpr P drop{33,6};
    clip(4,[&](float t,int j){
        app.setView({21+3*t,-6+3*t},17+2*t);
        if(j<80)app.move(app.view.project({33,-14+20*std::min(1.f,t*1.7f)}));
        if(j==80){app.issueTarget(drop,0);app.move({-1,-1});}
    });
    requireResult(!app.campaign->flights.empty(),"missing support flight");
    int dispatched=app.campaign->readyAt-Campaign::turnaround;
    app.pointerCommand({34,-6},0,Act::Advance);
    cut(dispatched+6*20);app.speed=0;
    headline=L"海燕空投";caption=L"每架运输机有 275 点耐久，沿航线依次放出 6 名乘员。";
    clip(10,[&](float t,int j){
        auto& c=*app.campaign;
        float x=c.flights.empty()?35.f:app.sim().entities[c.flights.front().plane-1].p.x;
        float slide=std::min(33.f,.78f*x+6);
        app.setView({slide,1+4.8f*t},26+7*t);
        if(j==167)caption=L"最后一名士兵着陆后，按 V 选中这批空降兵。";
        if(j==259)app.apply({{},Op::SelectLanding},false);
    });
    requireResult(app.campaign->landed[0]==6&&app.selected.size()==6,"drop failed");
    headline.clear();caption.clear();chapter.clear();
}
