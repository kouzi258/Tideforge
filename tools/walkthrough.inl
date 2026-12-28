// These shots drive the same input and rendering entry points as a live match.
bool guided=false,highlightStations=false;
int segment=0,clicked=-100,captionEnd=0;
float sectionTime=0;
XY lastPress{};
std::wstring keyText;
bool secondary=false;
void drawInstruction(){
    if(app.popup()){drawPointer();return;}
    auto& pen=app.art;
    float right=app.page==Page::Match?app.view.area.right()-16:width-28.f;
    float left=app.page==Page::Match?app.miniMap().right()+18:638.f;
    float length=std::min(849.f,right-left);
    if(highlightStations){
        // Label the live entities at their projected positions, including
        // the southern platform that would normally sit under the captions.
        for(auto& node:app.sim().relays)if(node.alive&&node.supply()){
            XY q=app.view.project(node.p,node.spec().height*.42f);
            const bool leftBank=node.p.z<0&&!node.seaborne;
            float dir=leftBank?-1.f:1.f;
            Rect label{q.x+(leftBank?-222.f:64.f),q.y-19,158,38};
            pen.circle(q,29,29,cyan,2.5f,.95f);
            pen.line({q.x+dir*29,q.y},{q.x+dir*64,q.y},cyan,2.4f);
            pen.fill(label,ink,.97f,5);
            pen.stroke(label,cyan,1.4f,.88f,5);
            pen.text(node.seaborne?(node.p.z<0?L"北部海域  +30":L"南部海域  +30"):L"内陆站  +30",
                     label,18.5f,paper,true,Align::Center);
        }
    }
    Rect strip{left+(right-left-length)*.5f,highlightStations?814.f:718.f,length,77};
    pen.fill(strip,0x071825,.97f,6);
    pen.stroke(strip,0x456171,1.2f,.96f,6);
    pen.fill({strip.x+2,strip.y+8,4,61},gold,1,2);
    pen.text((segment<10?L"0":L"")+num(segment),{strip.x+12,strip.y+1,54,72},26,gold,true,Align::Center);
    pen.line({strip.x+69,strip.y+12},{strip.x+69,strip.bottom()-13},trim,1.6f);
    pen.text(headline,{strip.x+88,strip.y+6,330,28},20.3f,paper,true);
    pen.text(chapter,{strip.right()-345,strip.y+7,326,27},16.8f,cyan,true,Align::Right);
    pen.text(caption,{strip.x+88,strip.y+36,strip.w-98,30},16.5f,0xc3d6d8,true);
    pen.fill({strip.x+12,strip.bottom()-5,(strip.w-24)*sectionTime,2.5f},gold,.85f);
    if(frames<captionEnd){
        float span=std::max(66.f,35.f+13*keyText.size());
        Rect stamp{strip.x+(length-span)/2,strip.y-45,span,36};
        pen.fill(stamp,ink,.98f,6);pen.stroke(stamp,cyan,1.3f,1,6);
        pen.text(keyText,stamp,17.5f,cyan,true,Align::Center);
    }
    drawPointer();
}
void drawPointer(){
    auto& pen=app.art;
    if(app.mouse.x>=0&&app.mouse.y>=0){
        XY p=app.mouse;
        if(frames-clicked<19){
            float t=(frames-clicked)/19.f;
            float r=12+22*t;
            pen.circle(lastPress,r,r,secondary?gold:good,3.f,1-t*.65f);
        }
        pen.triangle(p+XY{-1,-3},p+XY{1,26},p+XY{19,17},ink);
        pen.triangle(p+XY{1,1},p+XY{3,22},p+XY{16,16},paper);
        pen.line(p+XY{8,16},p+XY{14,28},ink,7.f);
        pen.line(p+XY{8,16},p+XY{14,28},paper,3.1f);
    }
}
void prepareClip(bool proof,const char* folder){
    guided=true;preview=proof;previewDir=folder;
    if(preview)std::filesystem::create_directories(previewDir);
    app.player=Faction::Seawall;app.enemy=Faction::Gale;app.largeMap=false;
    app.move({-10,-10});
}
void requireClip(bool ok,const char* reason){
    if(!ok)throw std::runtime_error("Segment "+std::to_string(segment)+" at "+std::to_string(frames/fps)+"s: "+reason);
}
template<class Action> void part(int seconds,const wchar_t* title,const wchar_t* note,const wchar_t* keys,Action action,bool last=false){
    ++segment;headline=title;caption=note;chapter=keys;captionEnd=0;
    int duration=seconds*fps;
    for(int i=0;i<duration;i++){
        sectionTime=float(i+1)/duration;
        action(i);
        app.update(1.f/fps);
        if(last&&duration-i<fps){
            float gain=(duration-i)/float(fps);
            mixer.musicLevel*=gain;mixer.effectsLevel*=gain;
        }
        frame(bound(std::min(i+1,duration-i)/6.f,0.f,1.f));
    }
    app.move({-10,-10});
}
void stamp(std::wstring keys,int length=32){keyText=std::move(keys);captionEnd=frames+length;}
void keyPress(SDL_Keycode k,std::wstring keys=L""){
    app.key(k,true,false);app.key(k,false,false);
    if(!keys.empty())stamp(keys);
}
void combine(SDL_Keycode modifier,SDL_Keycode k,const wchar_t* label){
    app.key(modifier,true,false);keyPress(k,label);app.key(modifier,false,false);
}
void glide(int i,int a,int b,XY from,XY to){
    if(i<a||i>b)return;
    float t=float(i-a)/(b-a);t=t*t*(3-2*t);
    app.move(from+(to-from)*t);
}
void pressAt(XY p,bool right=false){
    app.move(p);app.render();secondary=right;clicked=frames;lastPress=p;
    int mouseButton=right?SDL_BUTTON_RIGHT:SDL_BUTTON_LEFT;
    app.click(mouseButton,false);app.release(mouseButton);
}
XY locateButton(Op op,int value){
    app.render();
    for(auto& b:app.buttons)if(b.op==op&&b.a==value)return b.rect.center();
    throw std::runtime_error("Missing interface control "+std::to_string(int(op)));
}
void skipMatch(float t){
    app.recording=nullptr;
    while(app.sim().clock+.021f<t&&app.sim().winner<0)app.update(.05f);
    app.recording=&mixer;
    requireClip(app.sim().winner<0,"early end of battle");
}
void runOpponent(bool proof){
    prepareClip(proof,"qa/impossible");
    app.difficulty=1;app.mist=true;
    app.apply({{},Op::ChooseDifficulty},false);
    XY difficulty=locateButton(Op::Level,3);
    part(5,L"不可能难度",L"断潮湾的超武决战。以下片段来自同一局，蓝方未下达战斗指令。",L"实机节选     主菜单  /  F9",[&](int i){
        glide(i,0,23,difficulty+XY{195,-58},difficulty);
        if(i==24){pressAt(difficulty);stamp(L"不可能");}
        if(i==55)app.move({-1,-1});
        if(i==72)keyPress(SDLK_F9,L"F9");
    });
    auto& g=app.sim();auto& ai=g.expert;
    requireClip(g.impossible()&&g.arsenal,"wrong opening");
    skipMatch(23);keyPress(SDLK_H);app.setView(g.arena.bases[0],21);
    part(6,L"先侦察，再出手",L"岚翼联邦用预警机打开视野，再让超武瞄准密集目标。",L"敌军行动     远程打击",[&](int i){
        if(i==88)for(auto& b:g.missions)if(b.side){app.setView(b.p,23);break;}
    });
    skipMatch(40);app.setView({-25,10},24);
    part(7,L"优势确认",L"红方根据侦察和战损判定领先，收回进攻部队，暂时放过建筑。",L"公屏开启     O 可收起",[](int){});
    requireClip(ai.showing(),"opponent did not enter respite");
    skipMatch(58);app.setView({-31,9},29);
    part(5,L"留出重建时间",L"红方还有战斗力，但暂缓拆家。此时反攻它的基地会打断表演。",L"战局变化     公屏消息",[](int){});
    auto followRaid=[&]{
        auto* site=g.find(ai.prize);
        requireClip(site&&site->side==0&&g.find(ai.engineer),"no real raid in flight");
        app.setView(site->p+P{4.f,-1.f},34);
    };
    // This round the engineer reaches the airfield intact. Keep the
    // camera on the approach without exposing the infiltrator through fog.
    skipMatch(91.5f);followRaid();
    Id intruder=ai.engineer,airfield=ai.prize;
    requireClip(g.find(airfield)->kind==K::Airfield,"raid changed target");
    part(6,L"从侧翼接近",L"岚翼工程师绕过正面，从机场侧翼接近。进入蓝方视野之前，他的动向不可见。",L"机场     留意海岸侧翼",[&](int){
        auto* painter=g.find(intruder);
        auto* site=g.find(airfield);
        if(!site||!painter)return;
        auto watch=g.shown(*painter)?(painter->p+site->p)*.5f:site->p+P{9,-4};
        app.setView(watch,26);
    });
    followRaid();
    part(8,L"工程师上门",L"工程师需要在建筑旁连续作业 4 秒。守方可以在变色前截住他。",L"渗透     接管机场",[](int){});
    requireClip(ai.captures&&g.find(airfield)&&g.find(airfield)->side==1,"no engineering operation");
    keyPress(SDLK_F8);skipMatch(105.5f);app.setView(ai.square,31);
    bool watched=false;
    part(8,L"步兵列阵",L"27 名步兵各自走到指定位置，仍会受伤。点击公屏下方的按钮可定位。",L"实兵站位     可被打断",[&](int i){
        if(!watched&&ai.parades){
            pressAt(locateButton(Op::RadioLook,0));watched=true;
        }
        if(i==61)app.move({-1,-1});
        if(i==123&&app.radioVisible)keyPress(SDLK_O,L"O    收起公屏");
    });
    requireClip(watched,"missing formation");
    if(!app.radioVisible)keyPress(SDLK_O);
    skipMatch(115);
    part(8,L"缴获图纸",L"红方用自己的军费仿建海堤机场。建筑保留海堤外形，换上红色涂装。",L"公屏     点击消息看位置",[&](int){
        if(ai.copyId){
            auto* replica=g.find(ai.copyId);
            if(replica&&app.current()!=replica){
                app.choose({replica->id});app.setView(replica->p,35);
            }
        }
    });
    requireClip(ai.replicas&&g.find(ai.copyId)&&g.find(ai.copyId)->kind==K::Airfield,"missing copied airfield");
    skipMatch(124.6f);app.setView(g.arena.bases[0],22);
    part(6,L"电磁压制",L"冷却结束后，红方朝玩家基地释放脉冲，封锁范围内的机械和建筑。",L"脉冲塔     预警 4 秒",[&](int){
        for(auto& b:g.missions)if(b.exhibition&&b.kind==K::Pulse){app.setView(b.p,20);break;}
    });
    requireClip(ai.enemyShots>0,"no show pulse");
    skipMatch(130.9f);
    auto* workshop=g.find(ai.trialPlant);
    requireClip(ai.replicas>=1&&workshop&&workshop->kind==K::Airfield&&workshop->capturedDesign,"no copied airfield");
    app.choose({workshop->id});
    P rallyPoint=workshop->hasRally?workshop->rally:workshop->p+P{-6,-4};
    app.setView((workshop->p+rallyPoint)*.5f,44);
    part(5,L"用缴获的机场造直升机",L"岚翼在自家仿建蓝方机场，花钱生产红色涂装的海堤直升机。",L"缴获图纸     试产",[&](int){
        if(auto* unit=g.find(ai.trialUnit);unit&&g.shown(*unit)&&app.current()!=unit){
            requireClip(unit->side==1&&unit->kind==K::Gunship&&unit->faction==app.player&&g.shown(*unit),"wrong helicopter");
            app.choose({unit->id});
        }
        if(auto* unit=g.find(ai.trialUnit);unit&&g.shown(*unit))
            app.setView(workshop->p*.46f+unit->p*.54f,40);
    });
    requireClip(ai.trialUnit&&app.current()==g.find(ai.trialUnit),"foreign helicopter not deployed");
    keyPress(SDLK_F8);skipMatch(182.0f);app.setView(g.arena.bases[1],19);
    int losses=g.sides[1].losses;
    part(10,L"瞄准自家",L"岚翼的天火星落瞄准自家，中心贯穿和外围分弹都会实际造成损失。",L"天火星落     引导预警",[&](int){
        if(ai.selfShots)app.setView(ai.broadcast,23.5f);
    });
    requireClip(ai.selfShots&&g.sides[1].losses>losses,"missing home impact");
    skipMatch(197.1f);app.setView(g.arena.bases[0],24);
    part(6,L"重新进攻",L"表演有时间上限。公屏出现 GG 后，红方重新向指挥部推进。",L"不可能     恢复作战",[](int){},true);
    requireClip(ai.mode==Intent::Finish&&frames==80*fps,"timeline mismatch");
}
void runCommands(bool proof){
    prepareClip(proof,"qa/commands");
    app.difficulty=1;app.mist=true;app.start(false,true,false,true,true);
    auto& g=app.sim();g.difficulty=-1;
    auto* barracks=g.first(0,K::Barracks);auto* factory=g.first(0,K::Factory);
    auto* base=g.first(0,K::Base);auto* champion=g.first(0,K::Hero);
    part(8,L"快速生产",L"切到步兵栏批量训练，再切战车栏生产坦克。Ctrl 加退格只撤最新一笔。",L"I   /   Shift + Q      U   /   W",[&](int i){
        if(i==13)keyPress(SDLK_I,L"I    步兵");
        if(i==51)combine(SDLK_LSHIFT,SDLK_Q,L"Shift + Q    训练 5 名步兵");
        if(i==105)keyPress(SDLK_U,L"U    战车");
        if(i==137)keyPress(SDLK_W,L"W    主战坦克");
        if(i==189)combine(SDLK_LCTRL,SDLK_BACKSPACE,L"Ctrl + 退格    撤回坦克");
    });
    requireClip(!barracks->queue.empty()&&factory->queue.empty(),"production and refund");
    auto a=app.view.project({-29.8f,7.4f}),b=app.view.project({-14.3f,16.3f});
    part(8,L"框选与编号",L"拖框保存 1 队，按 F8 选空军保存 2 队。连按两次 1 返回陆军。",L"Ctrl + 1      F8      Ctrl + 2",[&](int i){
        if(i==6){app.render();app.move(a);app.click(SDL_BUTTON_LEFT,false);stamp(L"左键拖框");}
        glide(i,7,42,a,b);
        if(i==43)app.release(SDL_BUTTON_LEFT);
        if(i==56)app.move({-1,-1});
        if(i==66)combine(SDLK_LCTRL,SDLK_1,L"Ctrl + 1");
        if(i==108)keyPress(SDLK_F8,L"F8    选空军");
        if(i==140)combine(SDLK_LCTRL,SDLK_2,L"Ctrl + 2");
        if(i==184||i==190)keyPress(SDLK_1,L"1    1    定位陆军");
    });
    requireClip(app.squadInfo(1).size()>=12&&app.squadInfo(2).size()==2&&app.current()==champion,"save squads");
    app.setView({-26,10},28);
    auto producer=app.view.project(barracks->p,1);
    auto team=app.squadBox(1).center();
    auto flag=app.view.project({-11,5});
    int original=app.squadInfo(1).size();
    part(9,L"绑定增援",L"选兵营，右键 1 队，再训练新兵。按 A 左键设旗，新兵入队后沿途接敌。",L"右键队标      A + 左键",[&](int i){
        glide(i,0,18,producer+XY{162,52},producer);
        if(i==18){pressAt(producer);stamp(L"左键    兵营");}
        glide(i,26,62,producer,team);
        if(i==62){pressAt(team,true);stamp(L"右键    1 队");}
        if(i==77)app.move({-10,-10});
        if(i==91)combine(SDLK_LSHIFT,SDLK_Q,L"Shift + Q    训练 5 名步兵");
        if(i==136)keyPress(SDLK_A,L"A    攻移集结");
        glide(i,138,159,producer,flag);
        if(i==159)pressAt(flag);
        if(i==177)app.move({-1,-1});
        if(i==213)keyPress(SDLK_1,L"1    新兵已加入");
    });
    requireClip(barracks->reinforce==1&&barracks->attackRally&&app.squadInfo(1).size()>original,"rally flag");
    app.setView({-11,7},26);
    auto front=app.view.center;P spot=World::invalid;
    part(9,L"快速回建",L"前线按 B、Q 预制电站。完成后按 Enter 回基地，放置完自动返回前线。",L"B   /   Q      Enter      左键",[&](int i){
        if(i==6)keyPress(SDLK_B,L"B    建筑");
        if(i==26)keyPress(SDLK_Q,L"Q    预制发电站");
        if(i==69)keyPress(SDLK_A,L"A    指挥前线");
        if(i==95)pressAt(app.view.project({-13,5}));
        if(i==106)app.move({-1,-1});
        if(i==187){
            keyPress(SDLK_RETURN,L"Enter    回基地部署");
            requireClip(app.mode==Mode::Site,"plant not ready");
            for(int z=-12;z<=10&&spot==World::invalid;z++)for(int x=2;x<=18;x++){
                P p=base->p+P{float(x),float(z)};
                if(g.site(0,K::Plant,p).empty()){spot=p;break;}
            }
            requireClip(spot!=World::invalid,"site unavailable");
        }
        if(i>=187)glide(i,188,212,app.view.area.center(),app.view.project(spot));
        if(i==218){pressAt(app.view.project(spot));stamp(L"左键放置    自动返回");}
        if(i==224)app.move({-1,-1});
    });
    requireClip(app.mode==Mode::Normal&&close(front,app.view.center,.5f)&&app.current()==champion,"remote construction");
    app.setView({-19,6},21);
    std::array<P,4> route={P{-22,-1},P{-8,-9},P{-10,14},P{8,10}};
    part(10,L"小地图巡逻",L"按 P 后按住 Shift 连点。多点了一步可按退格撤销，保留其余路点。",L"L      P      Shift + 左键",[&](int i){
        if(i==12)keyPress(SDLK_L,L"L    战术地图");
        if(i==42){keyPress(SDLK_P,L"P    巡逻");app.key(SDLK_LSHIFT,true,false);}
        for(int j=0;j<4;j++){
            int at=83+j*37;
            XY prev=app.miniPoint(j?route[j-1]:champion->p),next=app.miniPoint(route[j]);
            glide(i,at-18,at,prev,next);
            if(i==at){pressAt(next);stamp(L"Shift + 左键    路点 "+num(j+1),22);}
        }
        if(i==206){app.key(SDLK_LSHIFT,false,false);app.move({-1,-1});}
        if(i==219)keyPress(SDLK_BACKSPACE,L"退格    撤回路点 4");
        if(i==268)keyPress(SDLK_L,L"L    收起地图");
    });
    requireClip(champion->order.type==Act::Patrol&&!app.largeRadar,"patrol circuit");
    part(8,L"攻击移动",L"同样的连续下令也可用于攻移。按 D 驻守后，部队会守住当前阵地。",L"A      Shift + 左键      D",[&](int i){
        if(i==9){keyPress(SDLK_1);keyPress(SDLK_1,L"1    1    回到队伍");app.setView(champion->p,23);}
        if(i==48){keyPress(SDLK_A,L"A    攻击移动");app.key(SDLK_LSHIFT,true,false);}
        auto center=app.view.center;
        if(i==84||i==130){pressAt(app.view.project(center+(i==84?P{-7,5}:P{-14,10})));stamp(L"Shift + 左键");}
        if(i==138){app.key(SDLK_LSHIFT,false,false);app.move({-1,-1});}
        if(i==187)keyPress(SDLK_D,L"D    原地驻守");
    });
    requireClip(champion->order.type==Act::Hold,"guards");
    keyPress(SDLK_H);
    for(int j=0;j<2;++j){
        auto where=g.destination(K::Tank,champion->p+P{7.f,3.f*j-1.5f},12);
        if(where!=World::invalid){
            auto id=g.spawn(1,K::Tank,where);g.visibility();
            g.give(Group{id},{Act::Advance,champion->p});
        }
    }
    part(8,L"遇袭回防",L"预设遭遇中，F5 直接定位受击位置。按 Y 选英雄，再按 F 开盾保护友军。",L"F5      Y      F",[&](int i){
        if(i==66){requireClip(g.contacts.front().recent(g.clock),"missing combat alert");keyPress(SDLK_F5,L"F5    定位遇袭");}
        if(i==113)keyPress(SDLK_Y,L"Y    镇澜");
        if(i==151){
            keyPress(SDLK_F,L"F    震荡壁垒");
            requireClip(champion->alive&&app.current()==champion&&champion->shield>0,"missing hero shield");
        }
    },true);
    requireClip(champion->alive&&app.current()==champion&&champion->shield>0,"end with shield");
    requireClip(frames==60*fps,"command timeline");
}
