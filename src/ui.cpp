#include "app.hpp"
#include "facility_ui.hpp"
#include "tactics.hpp"
#include <format>
#include <map>
#include <algorithm>

namespace forge {
void rankStar(Canvas& art,XY centre,float radius,RGB color){
    // Five overlapping triangles avoid seams at small HUD scales.
    XY p[]={{0,-1},{.95106f,-.30902f},{.58779f,.80902f},{-.58779f,.80902f},{-.95106f,-.30902f}};
    for(auto& point:p)point=centre+XY{point.x*radius,point.y*radius};
    art.circle(centre,.382f*radius,.382f*radius,color);
    for(int i=0;i<5;++i){
        auto midpoint=[&](int j){return XY{(p[i].x+p[j].x)*.5f,(p[i].y+p[j].y)*.5f};};
        art.triangle(p[i],midpoint((i+2)%5),midpoint((i+3)%5),color);
    }
}
namespace {
// A small, faction-specific silhouette is readable while cycling a mixed group.
// These are also used while an ability is cooling so the target does not move.
void abilityGlyph(Canvas& a,const Entity& u,XY p,RGB c,RGB bg){
    auto at=[&](float x,float y){return p+XY{x,y};};
    auto line=[&](float x,float y,float x1,float y1,float w=2.f){
        a.line(at(x,y),at(x1,y1),c,w);
    };
    auto tip=[&](float x,float y,float x1,float y1,float x2,float y2){
        a.triangle(at(x,y),at(x1,y1),at(x2,y2),c);
    };
    const K k=u.kind;
    if(k==K::Tank){
        line(-10,-4,6,-4);tip(4,-8,4,0,11,-4);
        line(10,4,-6,4);tip(-4,0,-4,8,-11,4);
    }else if(k==K::Hauler||k==K::MCV||u.aimKind()==AimKind::Fort){
        // A command beacon, a folded bunker and a yard share a foundation.
        line(-11,8,11,8);line(-7,6,-7,-2);line(7,6,7,-2);
        line(-11,0,0,-8);line(0,-8,11,0);
        if(k==K::Hauler){a.circle(p,2,2,c);line(0,0,0,6);}
        else{line(-3,6,-3,1);line(-3,1,3,1);line(3,1,3,6);}
    }else if(u.aimKind()==AimKind::Rush||u.aimKind()==AimKind::Dive){
        tip(-10,-10,3,0,-1,4);tip(-4,4,5,-5,7,7);
        line(8,-9,8,-5);line(-9,8,-5,8);line(8,8,11,11);
    }else if(k==K::Sentinel||k==K::Scout||k==K::Seeker||k==K::Frigate){
        a.circle(p,9,9,c,1.5f);a.circle(p,5,5,c,1.3f);
        tip(0,0,2,-10,10,-5);a.circle(at(-4,3),2,2,c);
    }else if(k==K::Medic||k==K::Tender||k==K::Mechanic){
        line(-10,0,10,0,6);line(0,-10,0,10,6);
        if(u.wing()){line(-10,10,-6,6);line(6,-6,10,-10);}
    }else if(k==K::Engineer){
        line(-7,-10,-7,11);line(-10,10,-4,10);
        a.fill({p.x-5,p.y-9,8,9},c);a.fill({p.x+3,p.y-6,7,9},c);
    }else if(transport(k)){
        line(-10,5,-10,10);line(10,5,10,10);line(-10,9,10,9);
        line(0,-10,0,-2,3);tip(-7,-3,7,-3,0,5);
    }else if(k==K::Sapper||(k==K::Mortar&&!u.wing())){
        a.circle(p,7,7,c);a.circle(at(-2,-2),2,2,bg);
        for(float d:{1.f,-1.f}){line(d*8,0,d*11,0);line(0,d*8,0,d*11);}
    }else if(k==K::Sub||k==K::Mariner){
        for(float y:{-4.f,4.f}){line(-8,y,4,y,3);tip(3,y-3,3,y+3,10,y);line(-11,y,-10,y);}
    }else if(k==K::Marksman||k==K::Rocket||k==K::Interceptor||k==K::Skyguard){
        a.circle(p,8,8,c,1.7f);a.circle(p,2,2,c);
        for(float d:{1.f,-1.f}){line(d*6,0,d*11,0);line(0,d*6,0,d*11);}
    }else if(!u.wing()&&(k==K::Hero||k==K::Siege||k==K::Flak||k==K::Gunship||k==K::Cutter)){
        line(-9,-6,0,-10);line(0,-10,9,-6);line(-9,-7,-7,4);
        line(9,-7,7,4);line(-7,3,0,10);line(7,3,0,10);line(0,-6,0,5);
    }else if(k==K::Gun||k==K::Bombard||k==K::Barrage||k==K::Bomber||
             k==K::Cruiser||k==K::Carrier||k==K::Mortar){
        for(float d:{-6.f,0.f,6.f}){
            float y=d==0?-10.f:-6.f;
            tip(d,y,d-2.7f,y+6,d+2.7f,y+6);
            line(d,y+5,d,y+12,3);line(d,y+14,d,y+16);
        }
    }else{
        tip(1,-11,-8,2,2,2);tip(-2,-2,8,-2,-3,11);
    }
}
std::wstring credits(int amount){
    auto s=num(amount);
    for(int i=int(s.size())-3;i>0;i-=3)s.insert(i,1,L',');
    return s;
}
std::wstring stateName(Entity& u,const Economy& p){
    if(u.transform>0)return u.kind==K::MCV?L"展开中":L"收起中";
    if(u.deploy>0)return L"部署中";
    if(u.disarmed>0)return L"电磁封锁";
    if(u.anchored)return L"信标展开 · 采矿暂停";
    if(u.committing())return u.order.type==Act::Dive?L"俯冲中":L"殉爆冲锋";
    if(u.order.type==Act::BuildFort)return u.channel>0?L"构筑工事":L"前往施工";
    if(u.order.type==Act::Unload)return u.lowering>0?L"卸载中":L"运送部队";
    if(u.order.type==Act::Engineer)return u.work>0?(u.order.originalSide!=u.side?L"接管中":L"抢修中"):L"前往作业";
    if(u.rooted>0)return L"履带受阻";
    if(u.redline()||u.stimulant>0)return L"突击中 · 易伤";
    if(u.bracedHull())return L"列阵护盾";
    if(u.shield>0)return L"护盾掩护";
    if(u.smoked)return L"烟幕掩护";
    if(u.repair)return L"结构维修中";
    if(u.slowed>0)return L"受压减速";
    if(u.marked>0)return L"被标记";
    if(u.kind==K::Tank&&u.alternate)return u.wing()?L"反甲导弹":L"短榴弹炮";
    if(u.kind==K::Hauler&&u.order.type==Act::Mine)return u.cargo?L"满载返厂":u.harvest>0?L"装矿中":L"前往金矿";
    if(u.skill>0)return u.kind==K::Rifle&&!u.wing()?L"架枪压制":u.kind==K::Scout&&!u.wing()?L"脉冲侦测":u.kind==K::Hauler?L"缓冲装甲":u.spec().action;
    if(u.hiddenSub())return L"隐蔽潜航";
    if(u.kind==K::Sub&&u.exposed>0)return L"位置暴露";
    if(building(u.kind)){
        if(!p.online()&&(tower(u.kind)||u.kind==K::Depot||superweapon(u.kind)))return L"缺电停机";
        if(!u.queue.empty())return u.readyKit()>=0?L"等待放置":u.kind==K::Base&&u.queue.size()>1?L"双栏预制中":L"生产中";
        return u.kind==K::Base?L"指挥就绪":tower(u.kind)?L"自动警戒":L"正常运转";
    }
    if(u.kind==K::Medic&&u.work>0)return L"治疗伤员";
    if(u.target)return L"交战中";
    constexpr const wchar_t* names[]={L"待命",L"行军",L"攻击移动",L"集火",L"驻守",L"碾压",L"采集",L"齐射",L"前往登乘",L"运送部队",L"工程作业",L"跟随支援",L"循环巡逻",L"前往驻扎",L"压制地面",L"构筑工事",L"冲锋",L"俯冲"};
    static_assert(std::size(names)==int(Act::Dive)+1);
    return names[int(u.order.type)];
}
}
void App::logo(XY p,float s){
    auto v=[&](float x,float y){return XY{p.x+s*x,p.y+s*y};};
    for(int j=0;j<2;j++){
        float y=.06f+j*.28f;
        art.line(v(.06f,y+.24f),v(.5f,y),gold,s*.14f);
        art.line(v(.50f,y),v(.94f,y+.24f),gold,s*.14f);
        art.triangle(v(.46f,y-.057f),v(.50f,y-.08f),v(.54f,y-.057f),gold);
        art.triangle(v(.46f,y-.057f),v(.5f,y+.03f),v(.54f,y-.057f),gold);
    }
    art.triangle(v(.19f,.719f),v(.81f,.719f),v(.5f,.96f),gold);
}
void App::zone(Rect r,Op op,int a,int b,std::wstring tip){
    buttons.push_back({r,op,a,b});
    if(r.contains(mouse))hint=std::move(tip);
}
void App::button(Rect r,std::wstring_view str,Op op,int a,bool active,std::wstring tip,float size){
    zone(r,op,a,0,std::move(tip));bool hot=r.contains(mouse);
    bool console=page==Page::Match&&!popup();
    art.fill(r,active?(hot?0xffdb86:gold):hot?0x284856:console?0x14303e:0x122936,.98f,4);
    if(!console||active||hot)art.stroke(r,active?0xffda8a:hot?cyan:0x385362,1,.93f,4);
    art.text(str,r.inset(2),size,active?ink:hot?0xffffff:0xd8e6e8,true,Align::Center);
}
void App::drawBar(){
    auto& g=sim();
    art.fill({0,0,w(),62},0x091823);
    art.line({0,61},{w(),61},0x3f5965);
    logo({19,13},35);
    art.text(L"铸潮",{65,6,84,47},26,paper,true);
    art.fill({139,17,1,28},trim);
    art.text(online?L"联机对战":campaign?campaign->name():lesson?L"新手教程":g.drill?L"演练场":g.blitz?L"巅峰决战":fullProtocols?L"协议演习":g.coast?L"海岸攻防":g.arsenal?L"超武决战":g.heroes?L"双雄前线":g.field?L"步兵前线":g.joint?L"海空前线":g.arena.large?L"双岬海峡":L"断潮湾",{158,10,98,42},19,gold,true);
    if(online){
        button({270,12,92,38},online->unread?L"消息 "+num(online->unread):L"聊天  O",Op::NetChat,0,chatting()||online->unread,L"打开聊天，Enter 发送，Esc 关闭");
        button({371,12,89,38},L"菜单",Op::Pause,0,false,L"Esc 或空格  ·  联机时战场持续运行");
    }else{
        button({270,12,77,38},speed==0?L"慢速":speed==1?L"常速":L"快速",Op::Speed,0,false,L"切换对局速度",15);
        button({357,12,103,38},L"暂停",Op::Pause,0,false,campaign?L"空格暂停，可从关内检查点重试":lesson?L"空格暂停，可重练当前任务":L"空格或 Esc 暂停，可在暂停菜单保存",15);
    }
    float right=w()-338;
    float x=right-205;
    if(!g.drill){
        const Entity* champion=g.first(0,K::Hero);
        if(champion||g.count(0,K::Hero,true)){
            bool live=champion!=nullptr;
            std::wstring tag=std::wstring(profile(K::Hero).shortName)+L"  Y   ";
            if(live)tag+=champion->cooldown>0?L"恢复":L"就绪";
            else tag+=g.count(0,K::Hero)?L"登乘":L"训练";
            button({473,12,119,37},tag,Op::FindHero,0,live&&champion->cooldown<=0,L"选中并定位英雄或载具   Y",14);
        }else art.text(factionName(g.factions[0]),{486,11,113,39},16,cyan,true);
    }
    bool vsScript=!online&&!lesson&&!campaign&&!spectator&&!g.drill&&arena::script(rivalMode);
    if(online){
        if(x>677)art.text(online->ping<0?L"同步中":num(online->ping)+L" ms",{601,12,72,37},14,online->ping>180?gold:good,true);
    }else if(vsScript||(!spectator&&g.noExhibition)){
        art.text(rivalName(rivalMode,difficulty),{608,12,143,37},15,0xffb48e,true);
    }else if(g.impossible()){
        Rect radio{606,12,154,37};
        bool live=radioVisible&&!g.expert.radio.empty()&&g.clock-g.expert.radio.back().when<6;
        art.fill(radio,radio.contains(mouse)?0x553033:live?0x5b2526:0x2c202a,1,4);
        art.stroke(radio,live?gold:0xc86456,1.22f,.93f,4);
        art.text(L"不可能",{615,12,53,37},14.5f,0xff9e84,true);
        art.line({670,21},{670,40},0xac6357);
        art.text(radioVisible?L"公屏  O":L"已收起  O",{674,12,82,37},13.8f,live?gold:paper,true,Align::Center);
        zone(radio,Op::Radio,0,0,L"O 收起或打开单机公屏。带定位符的消息可点击查看。");
    }
    if(x>((g.impossible()||vsScript)?865.f:online?773.f:697.f)){
        int seconds=int(g.clock);
        std::wstring timer=(seconds<600?L"0":L"")+num(seconds/60)+L":"+(seconds%60<10?L"0":L"")+num(seconds%60);
        if(duel&&duel->recording()&&!spectator)art.fill({x-97,28,7,7},0xff6659,1,3);
        art.text(timer,{x-92,12,72,38},17,paper,true,Align::Center);
        art.fill({x-13,22,1,17},trim);
    }
    if(x>(g.impossible()?773.f:615.f)){
        bool on=!quiet&&masterMusic>0;
        int tempo=audio&&audio->live()?audio->bpm():tempos[int(g.tension.mood)];
        Mood heard=audio&&audio->live()?audio->now():g.tension.mood;
        if(recording){heard=recording->playing();tempo=int(std::round(recording->tempo()));}
        for(int j=0;j<5;j++){
            float ht=on?8+13*std::abs(std::sin(wall*tempo*.037f+j*1.28f)):3;
            art.fill({x+float(j)*5,31-ht*.5f,3,ht},on?gold:subtle);
        }
        art.text(on?std::wstring(moodTitle[int(heard)]):L"静音",{x+32,11,52,40},15,on?gold:subtle,true);
        zone({x-6,7,93,47},Op::MusicToggle,0,0,L"点击切换动态配乐  ·  M");
    }
    button({right-103,12,87,37},L"设置",Op::Settings,0,false,L"调整选址方式、快捷键显示、音量和全屏");
    button({right+12,12,100,37},L"操作  F1",Op::Guide);
    button({right+119,12,100,37},L"图鉴  F3",Op::Archive);
    button({right+226,12,100,37},g.drill?L"重置 F4":L"T"+num(g.technology(0))+L" 科技 F10",g.drill?Op::Drill:Op::Tech);
}
void App::drawEconomy(float top){
    auto& g=sim();auto& p=g.sides[0];
    float x=w()-322;
    const int used=p.pop+p.reserved;
    auto readout=[&](int slot,const wchar_t* name,const std::wstring& value,RGB tint,std::wstring tip){
        Rect tile{x+104*slot,top,98,44};
        art.fill(tile,tile.contains(mouse)?0x1b3946:0x0c2532,.98f,3);
        art.text(name,{tile.x+6,top+1,90,16},11.8f,subtle,true);
        art.text(value,{tile.x+6,top+17,90,24},value.size()<=8?16.8f:value.size()<=10?14.4f:12.7f,tint,true);
        if(tile.contains(mouse))hint=std::move(tip);
    };
    if(g.drill){
        readout(0,L"演练",L"碾压",gold,L"右键指定目标");
        readout(1,L"武器",L"关闭",subtle,L"演练不使用武器");
        readout(2,L"已命中",num(p.crushed)+L" / 6",good,L"碾压目标");
        return;
    }
    if(g.blitz){
        readout(0,L"资金 / 电力",L"无限",gold,std::format(L"全科技   T3   ·   无需采矿发电。\n生产速度 ×{:.2f}，保留弹药和机位限制。",g.buildRate(K::Tank)));
        button({x+104,top,98,44},g.autoReinforce[0]?L"自动补兵":L"手动生产",Op::ToggleSupply,0,g.autoReinforce[0],
            L"Ctrl + R 切换。空闲工厂按开局编制补员，手动订单优先。\n兵营、重工、机场和船厂被毁后，相应兵种停止补充。",14);
    }else{
        int spare=p.power-p.used;
        readout(0,L"可用资金",L"$"+credits(p.cash),p.cash<150?danger:gold,
            L"可用资金  $"+credits(p.cash)+L"\n累计收入  "+credits(p.earned)+L"    累计支出  "+credits(p.spent));
        readout(1,spare<0?L"缺电 / 发电":L"用电 / 发电",num(p.used)+L" / "+num(p.power),
            spare<0?danger:spare<10?gold:good,std::wstring(spare<0?L"电力缺口  ":L"剩余电力  ")+num(std::abs(spare))+
            (spare<0?L"\n缺电会减慢生产，炮塔和机场补给停摆。":L""));
    }
    readout(2,L"人口 / 上限",num(used)+L" / "+num(maxUnits),used>=maxUnits?danger:cyan,
        L"已部署  "+num(p.pop)+L"    已预留  "+num(p.reserved)+L"\n剩余人口  "+num(std::max(0,maxUnits-used)));
}
void App::drawSelection(float x,float top){
    auto& g=sim();
    float span=306;
    art.fill({x-8,top-3,322,211},0x0d2431,1,5);
    art.line({x,top-3},{x+span,top-3},trim);
    auto* u=current();bool mine=u&&u->playerOwned();
    if(u&&(u->drum()||u->courier())){
        auto tint=u->drum()?gold:ownerColor(u->side);
        art.text(u->spec().name,{x,top,183,34},20,paper,true);
        art.text(num(int(std::ceil(u->hp)))+L" / "+num(u->maxHealth()),{x+183,top,123,34},16,tint,true,Align::Right);
        art.fill({x,top+40,span,6},trim);art.fill({x,top+40,span*u->ratio(),6},tint);
        art.text(u->drum()?L"爆炸半径  6.5 格":L"机上乘员    "+num(u->occupied)+L" / 6",{x,top+54,span,30},16,tint,true);
        art.text(u->drum()?L"选中部队，右键点射燃油桶。\n爆炸伤及地面友军，还能引爆附近油桶。":
                 u->side?L"防空兵、防空车和防空塔都能击落它。\n已跳伞的敌兵仍会落地。":L"沿预设航线自动投放乘员。\n按 V 选中已落地的增援。",
                 {x,top+91,span,100},15,subtle,false,Align::Left,1,true);
        return;
    }
    if(u&&civic(u->kind)){
        bool station=u->kind==K::Station;
        RGB mark=ownerColor(u->side);
        std::wstring owner=u->side<0?L"中立":u->side?L"敌方":L"己方";
        art.text(station||portBuilding(u->feature)?u->spec().name:u->fieldFort?L"临时野战堡":L"驻军楼",{x,top,186,34},21,paper,true);
        art.text(owner,{x+184,top,122,34},16,mark,true,Align::Right);
        art.fill({x,top+40,span,6},trim);art.fill({x,top+40,span*u->ratio(),6},mark);
        art.text(u->ratio()>.7f?L"结构稳固":u->ratio()>.3f?L"结构受损":L"即将坍塌",{x,top+49,155,26},14,u->ratio()>.3f?subtle:danger);
        art.text(station?u->supply()?g.blitz?L"视野哨站":L"定期收入":L"全图支援":g.houseSeats(*u)>0?L"仍有空位":L"驻军已满",{x+155,top+49,151,26},14,mark,true,Align::Right);
        if(u->fieldFort)art.fill({x,top+113,span*bound((u->expires-g.clock)/fortSeconds,0.f,1.f),2},gold);
        if(!station&&mine){
            for(int i=0;i<int(u->passengers.size());i++){
                auto& v=g.entities[u->passengers[i]-1];
                Rect tile{x+51.5f*i,top+77,48,35};
                art.fill(tile,0x172f40,1,3);art.portrait(v.kind,v.side+2*int(v.faction),tile);
                art.fill({tile.x,tile.bottom()-2,tile.w*v.ratio(),2},good);
            }
        }else art.text(station?L"工程师右键接管，摧毁后无法恢复":L"步兵右键驻扎，可在楼内射击",{x,top+78,span,31},14,subtle);
    }else if(u){
        Rect image{x,top+6,100,73};
        art.fill(image,0x1a3443,1,5);
        art.portrait(u->kind,u->side+2*int(u->faction),image.inset(1));art.stroke(image,trim,1,1,5);
        bool group=selected.size()>1;
        std::wstring portraitTip=L"查看装备模型与战术  ·  F3";
        if(!group&&u->promotes()){
            const int stars=u->stars(),cost=u->unitCost();
            if(mine||stars){
                art.fill({x+2,image.bottom()-21,96,19},ink,.89f,3);
                for(int i=0;i<3;++i)rankStar(art,{x+29+i*21,image.bottom()-12},8.3f,i<stars?gold:0x506677);
            }
            if(mine){
                portraitTip=L"尾刀战绩   "+credits(u->killValue)+L"    "+num(stars)+L" 星\n";
                if(stars<3){
                    const int next=rankThreshold(cost,stars+1),previous=rankThreshold(cost,stars);
                    float progress=float(u->killValue-previous)/(next-previous);
                    art.fill({x+3,image.bottom()-4,94,3},trim);
                    if(progress>0)art.fill({x+3,image.bottom()-4,94*progress,3},gold);
                    portraitTip+=L"再击毁价值 "+credits(next-u->killValue)+L" 的敌军可升 "+num(stars+1)+L" 星";
                }else portraitTip+=L"已满星，脱离战斗后可自行恢复";
                portraitTip+=L"\n仅最后一击累计敌军造价，助攻不计。\n一星 > 2 倍   二星 ≥ 3.5 倍   三星 ≥ 5 倍\n查看装备模型与战术  ·  F3";
            }
        }
        zone(image,Op::Archive,0,0,std::move(portraitTip));
        std::wstring name=group?std::wstring(L"编队  ·  ")+u->spec().shortName:(u->side?std::wstring(L"敌方 "):L"")+u->spec().name;
        float left=x+110;
        art.text(name,{left,top-1,198,30},18,u->side?danger:paper,true);
        if(group){
            std::array<int,kinds> total{};
            int pending=0;
            std::array<const wchar_t*,kinds> labels{};
            for(auto id:selected)if(auto* v=g.find(id);v&&!building(v->kind)){
                int slot=ix(v->kind);
                if(!total[slot]++)labels[slot]=v->spec().shortName;
                pending=std::max(pending,int(v->orders.size()));
            }
            int slot=0,types=int(std::count_if(total.begin(),total.end(),[](int i){return i!=0;}));
            for(int n=0;n<kinds&&slot<9;n++){
                int k=types>9?(ix(focusKind)+n)%kinds:n;
                if(!total[k])continue;
                float bw=types>4?63.f:93.f;
                int cols=bw>70?2:3;
                float dx=left+(slot%cols)*(bw+3),dy=top+32.f+(slot/cols)*25;
                auto title=std::wstring(labels[k])+L" "+num(total[k]);
                button({dx,dy,bw,22},title,Op::Narrow,k,K(k)==focusKind,L"点击只选此兵种  ·  Tab 切换技能组",
                       bw<70&&title.size()>5?10.8f:12.f);
                slot++;
            }
            if(types>9&&!pending)art.text(L"更多 · Tab",{x,top+82,109,25},12,cyan,true);
            if(pending>0)art.text(L"指令已追加",{x,top+80,110,24},13,cyan,true);
        }else{
            auto status=magazine(u->kind)?g.flightStatus(*u):superweapon(u->kind)?g.strategicStatus(*u):stateName(*u,g.sides[u->side]);
            art.text(status,{left,top+29,197,23},14.2f,u->disarmed>0?danger:cyan,true);
            float hp=bound(u->ratio(),0.f,1.f);
            art.fill({left,top+59,195,5},trim);
            art.fill({left,top+59,195*hp,5},hp<.3f?danger:hp<.58f?gold:mine?good:danger);
            auto pips=[&](int lit,int capacity,bool free){
                float step=112.f/capacity;
                if(mine)art.text(num(lit)+L" / "+num(capacity),{left+115,top+65,80,21},13,free?gold:cyan,true,Align::Right);
                for(int j=0;j<capacity;j++){
                    bool filled=j<lit;
                    art.fill({left+j*step,top+73,step-3,6},filled?(free?gold:cyan):trim);
                }
            };
            std::wstring stats=u->spec().summary;
            if(transport(u->kind)){
                pips(u->occupied,capacity(u->kind),true);
                stats=g.reservedSeats(*u)?L"正在登乘，请保持待命":u->occupied?L"载员就位    ·    F 选择卸载地点":u->kind==K::Lift?L"空舱   ·   步兵右键登机":L"空舱   ·   步兵或战车右键登艇";
            }else if(magazine(u->kind)){
                pips(u->rounds,u->roundLimit(),false);
                stats=u->servicing()?u->flight==Flight::Stranded?L"重建机场后可继续补给":L"补给后继续任务    ·    X 取消后续指令":u->spec().summary;
            }else if(u->kind==K::Airfield){
                pips(u->slots,hangarSlots,true);
                bool busy=std::any_of(g.entities.begin(),g.entities.end(),[&](auto& e){return e.alive&&e.home==u->id&&e.onPad();});
                stats=std::wstring(u->slots==hangarSlots?L"机位已满":L"机位可用")+(busy?L"    ·    跑道占用":L"    ·    跑道空闲");
            }else if(u->kind==K::Hero)stats=L"英雄    ·    免受常规碾压";
            else if(productionSite(u->kind)&&u->kind!=K::Refinery)stats=u->hasRally?(u->attackRally?L"新兵攻移集结    ·    X 撤旗":L"新兵移动集结    ·    A 改为攻移"):L"右键设旗   ·   右击编队栏自动增援";
            else if(u->kind==K::Refinery&&mine)
                stats=g.minerAt(u->rallyMine)?L"专属矿车作业中    ·    每车 250":L"矿车空缺    ·    可补造或派车接替";
            if(mine&&building(u->kind)&&u->kind!=K::Airfield){
                const int watts=g.powerDelta(u->side,u->kind);
                if(watts)art.text((watts>0?L"发电  +":L"用电  ")+num(std::abs(watts)),{left,top+66,194,21},13,
                                   watts>0?good:g.sides[u->side].online()?cyan:danger,true);
            }
            if(mine&&u->promotes()&&!transport(u->kind)&&!magazine(u->kind)){
                auto label=L"尾刀  "+credits(u->killValue);
                if(u->stars()<3)label+=L"  /  "+credits(rankThreshold(u->unitCost(),u->stars()+1));
                else label+=L"    满星";
                art.text(label,{left,top+66,196,21},13,u->killValue?gold:subtle,true);
            }
            if(u->capturedDesign)stats=std::wstring(L"缴获图纸   ·   ")+factionName(u->faction)+L"设计";
            art.text(stats,{x,top+88,span,23},13,u->capturedDesign?gold:subtle);
        }
    }else{
        art.text(L"等待指令",{x,top+6,span,30},20,paper,true);
        art.text(L"左键拖框选兵，右键移动或攻击。\n按住 Shift 追加指令。",{x,top+36,span,65},15,subtle,false,Align::Left,1,true);
    }
    if(u&&civic(u->kind)){
        if(mine&&u->kind==K::House)button({x,top+117,span,38},L"撤出全部驻军     F",Op::Activate,0,false,fieldHint(u->kind,u->faction),15);
        else art.text(u->kind==K::Station?u->supply()?g.blitz?L"无限资源  ·  提供视野":u->claimed?L"每 5 秒 +30":L"首占 +500    每 5 秒 +30":u->service==Service::Hospital?L"全图步兵持续恢复生命":L"全图车辆持续恢复耐久":L"攻破建筑可迫使驻军撤出",{x,top+117,span,38},14,subtle,false,Align::Center);
    }else if(mine&&building(u->kind)){
        const bool last=keepsInPlay(u->kind)&&g.holdingCount(0)==1;
        const auto proceeds=g.blitz?std::wstring(L"拆除无返款"):L"回收  $"+credits(u->saleValue());
        const bool weapon=superweapon(u->kind);
        const bool base=u->kind==K::Base;
        const bool special=weapon||base;
        if(special){
            button({x,top+117,150,38},weapon?g.strategicStatus(*u)+L"  F":L"收起基地   F",Op::Activate,0,
                   weapon&&g.powered(*u)&&u->cooldown<=0,fieldHint(u->kind,u->faction),14);
            if(weapon)art.fill({x,top+151,150*(1-u->cooldown/cooldownFor(u->kind,u->faction)),3},cyan);
        }else{
            art.fill({x,top+117,150,38},0x163340,.94f,4);
            art.text(u->repair?L"正在维修  ·  F 停止":u->ratio()<1?L"结构受损  ·  F 维修":L"结构完好",
                     {x,top+117,150,38},14,u->repair?good:u->ratio()<1?gold:subtle,true,Align::Center);
        }
        if(!(base&&g.legacy)){
            Rect info{x+156,top+117,150,38};
            art.text(last?L"最后据点":proceeds,info,14,last?danger:gold,true,Align::Center);
            if(info.contains(mouse))hint=std::wstring(last?L"出售最后据点会战败。\n":L"")+
                L"在小地图下选择出售或维修，再点建筑。"+(base?L"\n出售指挥部不会返还基地车。":L"");
        }
    }else if(mine){
        bool aiming=mode==Mode::Salvo||mode==Mode::Engineering||mode==Mode::Landing;
        bool cooling=u->cooldown>0&&u->kind!=K::Hauler;
        std::wstring title=u->spec().action;
        if(!g.blitz&&u->aimKind()==AimKind::Fort&&!cooling)title+=L"  $"+num(fortPrice);
        if(u->kind==K::Tank&&u->alternate)title=L"切回穿甲主炮";
        if(u->anchored)title=L"收起信标 · 恢复采矿";
        if(u->committing())title=L"突击已锁定";
        if(u->order.type==Act::BuildFort)title=L"野战堡施工中";
        const bool abort=u->committing()||u->order.type==Act::BuildFort;
        const bool service=u->servicing()&&selected.size()==1;
        if(service)title=g.flightStatus(*u);
        else if(u->transform>0)title=L"部署切换中";
        else if(abort)title+=L"  ·  取消";
        else if(aiming)title=L"选取目标  ·  "+title;
        if(selected.size()>1)title=std::wstring(u->spec().shortName)+L" · "+title;
        Rect act{x,top+117,span,38};
        const bool locked=selected.size()==1&&(u->disarmed>0||cooling||service||u->transform>0);
        const bool active=abort||aiming||(u->kind==K::MCV&&!locked);
        const bool over=act.contains(mouse);
        // Order and geometry are stable during cooldown and targeting.
        RGB mark=active?ink:locked?subtle:u->wing()?0xffad74:cyan;
        RGB back=active?gold:over?0x244859:0x173747;
        art.fill(act,back,.99f,4);
        art.stroke(act,over?paper:active?gold:mark,1,over?1.f:.54f,4);
        abilityGlyph(art,*u,{x+20,act.y+18},mark,back);
        const bool countdown=locked&&cooling&&!abort&&!service&&u->disarmed<=0;
        float keyW=countdown?41.f:25.f;
        Rect key{act.right()-keyW-7,act.y+6,keyW,24};
        art.fill(key,active?ink:locked?0x102631:mark,1,3);
        art.text(abort?L"X":countdown?L"冷却":locked?L"–":L"F",key,countdown?12.f:15.f,
                 active?gold:locked?subtle:ink,true,Align::Center);
        art.text(title,{x+39,act.y,key.x-x-43,36},title.size()>16?12.5f:14.5f,
                 active?ink:locked?subtle:paper,true,Align::Center);
        zone(act,abort?Op::Stop:Op::Activate,0,0,abort?L"中止当前行动  ·  X":fieldHint(u->kind,u->faction));
        if(u->flight==Flight::Loading)art.fill({x,top+151,span*bound(u->resupply/serviceTime(u->kind),0.f,1.f),3},good);
        else if(u->order.type==Act::BuildFort)art.fill({x,top+151,span*bound(u->channel/fortWork,0.f,1.f),3},good);
        else if(countdown)art.fill({x,top+151,span*bound(1-u->cooldown/std::max(.1f,cooldownFor(u->kind,u->faction)),0.f,1.f),3},cyan);
    }else{
        art.fill({x,top+117,span,38},0x1b3544,1,4);
        auto text=u?L"弱点   "+std::wstring(tactic(u->kind,u->faction).threat):L"选中己方单位可使用技能";
        art.text(text,{x,top+117,span,38},13.5f,u?gold:subtle,false,Align::Center);
    }
    if(u&&civic(u->kind)){
        art.text(u->kind==K::Station?L"工程师完成接管后离队":L"建筑倒塌时驻军受伤并撤出",{x,top+163,span,36},13,cyan,true,Align::Center);
    }else if(mine&&tower(u->kind)&&u->kind!=K::Sam){
        button({x,top+163,151,36},L"强攻地面  Alt A",Op::Ground,0,mode==Mode::Ground,L"Ctrl + 右键直接向地点开火",13.5f);
        button({x+157,top+163,149,36},L"自动警戒  X",Op::Stop,0,u->order.type!=Act::Ground,L"取消强制攻击目标，恢复自动射击",13.5f);
    }else if(mine&&productionSite(u->kind)){
        if(u->kind==K::Refinery){
            art.text(g.minerAt(u->rallyMine)?L"专属矿车作业中  ·  每趟 250":L"矿车空缺  ·  请补充矿车",{x,top+163,215,36},13.2f,cyan);
            button({x+218,top+163,88,36},L"定位金矿",Op::ShowMine,u->rallyMine,false,L"查看这座精炼厂的专属金矿",13);
        }else{
            button({x,top+163,103,36},L"攻移集结 A",Op::Advance,0,mode==Mode::Advance,L"在战场或小地图左键设旗，新兵沿途主动接战",13);
            button({x+108,top+163,70,36},L"撤旗 X",Op::Stop,0,false,L"撤销集结旗，有增援编队时恢复自动会合",13);
            if(u->reinforce)
                button({x+183,top+163,123,36},L"增援 "+num(u->reinforce%10)+L" 队",Op::Recall,u->reinforce,false,
                       L"新兵自动编入此队，集结旗优先。\n单击召回，右键解除这条产线。",13);
            else art.text(L"右击编队栏增援",{x+180,top+163,126,36},13,subtle,true,Align::Center);
        }
    }else if(mine&&building(u->kind)){
        bool ready=finished()!=nullptr;
        button({x,top+163,151,36},ready?L"部署建筑  Enter":L"提前选址  Enter",Op::PlaceNext,0,ready,
            L"预制中也能选址，确认后返回原视角。\nCtrl + Enter 主建筑，Shift + Enter 防御。",13.5f);
        button({x+157,top+163,149,36},L"撤单  Ctrl + 退格",Op::UndoBuy,0,false,g.blitz?L"撤销最新一笔订单。需要停产可关闭自动补兵。":L"撤销最新一笔生产订单并退款，包括其他生产建筑",13);
    }else{
        constexpr const wchar_t* commands[]={L"攻移 A",L"巡逻 P",L"强攻",L"碾压 G",L"驻守 D",L"停止 X"};
        constexpr Op actions[]={Op::Advance,Op::Patrol,Op::Ground,Op::Crush,Op::Hold,Op::Stop};
        constexpr Mode modes[]={Mode::Advance,Mode::Patrol,Mode::Ground,Mode::Crush,Mode::Normal,Mode::Normal};
        constexpr const wchar_t* hints[]={
            L"指定地点，沿途接战。Shift 连点可追加。",L"沿途接敌，抵达后折返。Shift 连点形成环线。",
            L"Alt + A 后左键选点，也可 Ctrl + 右键。持续开火，X 停止。榴弹、舰炮、集束火箭和航空炸弹会误伤友军。",
            L"矿车、坦克、基地车和防空车可碾压。普通移动也有效。",L"原地还击，不继续追赶",L"停止并清空队列。退格撤销最后一个路点。"};
        for(int i=0;i<6;i++)button({x+i*51.6f,top+163,48,36},commands[i],actions[i],0,mode!=Mode::Normal&&mode==modes[i],hints[i],11.8f);
    }
}
void App::drawAside(){
    auto& g=sim();auto& p=g.sides[0];float x=w()-322,span=306;
    art.fill({x-16,62,338,h()-62},0x0a1d29);
    art.line({x-16,62},{x-16,h()},trim);
    if(g.drill){
        drawEconomy(77);
        drawSelection(x,152);
        drawDrill(x);
        return;
    }
    const float economy=(g.arena.north?296.f:miniMap().bottom())+48,tabY=economy+51;
    const float gridTop=tabY+39,selectionY=h()-214;
    const float gridHeight=selectionY-12-gridTop;
    drawEconomy(economy);
    drawSelection(x,selectionY);
    constexpr const wchar_t* tabs[]={L"建筑 B",L"防御",L"步兵 I",L"战车 U",L"海军 J",L"空军 K"};
    constexpr int tabId[]={0,5,4,1,2,3};
    bool troops=production==1&&infantryTab;
    bool defense=production==4;
    for(int i=0;i<6;i++){
        int id=tabId[i];
        button({x+i*51.6f,tabY,48,33},id==5?L"防御 ⇧B":tabs[i],id==5?Op::DefenseTab:id?Op::TrainTab:Op::BuildTab,id,id==(troops?4:defense?5:production),
            id==5?(g.arena.north?L"防御建筑   Shift + B    本关禁止超级武器":L"防御建筑   Shift + B    围墙、防御塔与超级武器"):id?L"点击生产，Shift 批量，右键取消一个。\nCtrl 加栏目键可轮选产线，F4 重复上次生产。":L"点击预制，再点提前选址。Ctrl + H 轮选基地。",12.4f);
    }
    auto list=productionItems();
    const bool vessels=production==2||production==3;
    for(int i=0;i<int(list.size());i++){
        K k=list[i];
        const Rule& t=profile(k);
        auto* kit=orderedKit(k);
        const bool ready=kit&&kit->readyKit(k)>=0;
        const auto* restricted=g.restriction(0,k);
        const auto need=restricted?K::None:g.missing(0,k);
        auto preferred=preferredFactory(k);
        auto* maker=g.producer(0,k,preferred);
        auto why=g.requirement(0,k,preferred);
        bool running=false;float ratio=0;
        int queued=0;
        for(auto& b:g.entities)if(b.alive&&b.playerOwned()){
            int index=0;
            for(auto& task:b.queue){
                if(task.kind==k){
                    ++queued;
                    if(!index||b.kind==K::Base){running=true;ratio=std::max(ratio,task.fraction);}
                }
                ++index;
            }
        }
        bool highlight=ready||k==placement||k==K::Hero;
        const bool wide=((vessels||defense)&&i==6)||k==K::Hero||k==K::Bombard;
        const bool compact=gridHeight<192;
        const int columns=compact&&list.size()>9?4:3;
        const int rows=(int(list.size())+columns-1)/columns;
        float bw=(span-5*(columns-1))/columns;
        float ch=(gridHeight-5*(rows-1))/rows;
        int col=i%columns;
        const bool broad=wide&&!col;
        float cardWidth=broad?span:wide?span-col*(bw+5):bw;
        Rect box{x+col*(bw+5),gridTop+(i/columns)*(ch+5),cardWidth,ch};
        bool deployed=k==K::Hero&&g.count(0,K::Hero);
        bool hot=box.contains(mouse),lock=!why.empty()&&!running&&!deployed;
        RGB tierColor=superweapon(k)?0xd2a3ff:tier(k)==3?gold:cyan;
        const bool readyToPay=g.blitz||p.cash>=t.cost;
        const int power=g.powerDelta(0,k);
        bool outage=power<0&&p.power-p.used<-power;
        const std::wstring tag=restricted?(k==K::Carrier?L"配发":L"禁用"):g.blitz?(k==K::Plant||k==K::Refinery||k==K::Hauler?L"停用":L"免费"):L"$"+num(t.cost);
        bool gated=restricted||need!=K::None||!maker||(k==K::Hero&&deployed)||(superweapon(k)&&g.count(0,k));
        RGB priceColor=ready||deployed?gold:running?cyan:readyToPay&&!gated?0xffce77:!readyToPay&&!gated?0xf5a086:subtle;
        auto topEdge=ready?gold:k==placement?good:cyan;
        art.fill(box,ready?0x3c3626:hot?0x244455:gated?0x102430:0x173340,1,5);
        if(highlight||hot||running)art.stroke(box,ready?gold:hot?cyan:running?good:0x6c7287,hot?1.6f:1.1f,1,5);
        auto keyLabel=productionKey(i);
        if(compact){
            Rect portrait{box.x+1,box.y+1,std::min(29.f,box.w*.34f),box.h-2};
            art.portrait(k,livery(0),portrait,gated?.48f:1.f);
            if(ctrl||i<3||showKeys||hot){
                auto chord=!ctrl&&i>=3;
                Rect badge{box.x+1,box.y+1,chord?30.f:14.f,14};
                art.fill(badge,ctrl?gold:ink,.93f,2);
                art.text(chord?keyLabel:keyLabel.substr(keyLabel.size()-1),badge,chord?9.4f:10.8f,ctrl?ink:cyan,true,Align::Center);
            }
            const float tx=portrait.right()+1;
            const std::wstring cost=ready?L"部署":queued?L"×"+num(queued):tag;
            art.text(t.shortName,{tx,box.y,box.right()-tx,box.h*.5f},11.6f,gated?subtle:paper,true,Align::Center);
            art.text(cost,{tx,box.y+box.h*.5f-2,box.right()-tx,box.h*.5f},11.8f,priceColor,true,Align::Center);
            if(running)art.fill({box.x+2,box.bottom()-3,(box.w-4)*ratio,2.5f},topEdge);
        }else{
            Rect picture=wide?Rect{x+5,box.y+1,98,box.h-2}:Rect{box.x+5,box.y+1,box.w-10,ch-23};
            art.portrait(k,livery(0),picture,gated?.43f:lock?.75f:1.f);
            if(building(k))facilityMark(art,k,{box.x+12,box.y+12},18);
            else if(tier(k)>1)for(int n=1;n<tier(k);++n){
                XY a{box.x+10,box.y+3+n*5.f};
                art.line(a+XY{-3.3f,2.7f},a,tierColor,1.8f);
                art.line(a,a+XY{3.3f,2.7f},tierColor,1.8f);
            }
            if(wide){
                art.text(t.name,{x+106,box.y+1,167,27},15.5f,gated?subtle:paper,true);
                art.text(tag,{x+106,box.bottom()-29,62,22},14.2f,priceColor,true);
                if(ready||deployed||need!=K::None||queued)
                    art.text(ready?L"选址":deployed?L"定位 Y":need!=K::None?L"需"+std::wstring(profile(need).shortName):L"在产 "+num(queued),
                        {x+169,box.bottom()-29,130,22},12.8f,ready?gold:subtle,true);
            }else{
                std::wstring label=t.shortName;
                if(label.size()>4)label=label.substr(0,4);
                std::wstring cardPrice=ready?L"部署":queued&&!building(k)?L"×"+num(queued):tag;
                float labelSize=label.size()>3?11.7f:13.1f;
                art.text(label,{box.x+6,box.bottom()-23,51,20},labelSize,gated?subtle:paper,true);
                art.text(cardPrice,{box.x+53,box.bottom()-23,40,20},12.5f,priceColor,true,Align::Right);
            }
            if(running)art.fill({box.x+3,box.bottom()-3,(box.w-6)*ratio,2.5f},topEdge);
            if(ctrl||i<3||hot||showKeys){
                std::wstring textKey=keyLabel;
                if(ctrl&&!textKey.empty())textKey=textKey.substr(textKey.length()-1);
                float keyW=textKey.size()==1?18.f:38.f;
                Rect badge{box.right()-keyW-3,box.y+3,keyW,16};
                art.fill(badge,ctrl?gold:0x081b2a,.94f,3);
                art.text(textKey,badge,textKey.size()==1?12.f:10.2f,ctrl?ink:cyan,true,Align::Center);
            }else if(gated&&!deployed){
                XY at{box.right()-11,box.y+11};
                art.circle(at,3,3,subtle,1.35f,.8f);
                art.fill({at.x-4.5f,at.y,9,6},subtle,.9f,1);
            }
        }
        std::wstring tip=keyLabel+L"    "+t.name+(g.blitz?L"   /   无限资源":L"   /   造价 "+credits(t.cost));
        tip+=L"   ·   "+num(int(std::ceil(t.seconds/g.buildRate(k))))+L" 秒";
        if(!g.blitz&&k==K::Refinery)tip+=L"\n在标记地基建造。每座金矿一辆车，标准每 10 秒收入 250。";
        if(power)tip+=std::wstring(power>0?L"\n增加供电  ":L"\n消耗电力  ")+num(std::abs(power))+L"    建成后余电  "+num(p.power-p.used+power);
        if(queued&&!g.blitz)tip+=L"\n已下单  "+num(queued)+L"    已付  "+credits(queued*t.cost);
        tip+=L"\n"+std::wstring(t.summary);
        if(!building(k)||superweapon(k))tip+=L"\nF   "+std::wstring(t.action);
        if(!g.blitz&&tier(k)>1)tip+=tier(k)==2?L"\n前置   研究所":L"\n前置   研究所与实验室";
        if(outage)tip+=L"\n建成后会缺电，建议先建发电站。";
        else if(!building(k))tip+=L"\n注意   "+std::wstring(tactic(k,force(0)).threat);
        if(deployed)tip+=L"\n已部署，点击选中并定位。";
        else if(k==K::Hero&&why.empty())tip+=L"\n每方限一位，可以重新招募。";
        else if(ready)tip+=L"\n已就绪，左键选址部署。";
        else if(kit)tip+=L"\n再点或按同键提前选址，完工自动部署。";
        else if(!why.empty())tip+=L"\n"+why;
        if(restricted)tip=std::wstring(t.name)+L"   /   逆潮夺港\n"+restricted;
        else tip+=!building(k)?L"\n左键生产，右键撤单。按住 Shift 每次 5 个。":
            k==K::Wall?L"\n预制完成后拖动连建。右键撤单。":
            directBuild?L"\n下单即选址，Esc 保留已付订单。":L"\n左键预制，再点可提前选址。右键撤单。";
        if(kit&&maker&&maker->lane(k)<0)tip+=L"\nShift + 左键可在空闲基地另下一单。";
        zone(box,deployed?Op::FindHero:Op::Buy,ix(k),0,tip);
    }
    drawQueue();
    drawMini();
}
void App::drawQueue(){
    auto& g=sim();auto& p=g.sides[0];
    auto* u=current();bool mine=u&&u->playerOwned();
    const bool vessels=production==2||production==3;
    auto strip=commandStrip();
    float x=strip.x,y=strip.y;
    Entity* hq=mine&&u->kind==K::Base?u:g.first(0,K::Base);
    const float efficiency=p.online()?(g.hasProtocol(0,ProtocolId::Grid)?1.2f:1.f):.38f;
    auto seconds=[&](const Work& job){
        return profile(job.kind).seconds*std::max(0.f,1-job.fraction)/(g.buildRate(job.kind)*efficiency);
    };
    struct Ticket {Entity* site;const Work* job;int eta;};
    std::vector<Ticket> tickets;
    for(auto& b:g.entities)if(b.alive&&b.playerOwned()&& &b!=hq){
        float total=0;
        for(auto& job:b.queue){
            // A yard runs its two lanes at once. A factory trains in order.
            total=(b.kind==K::Base?0:total)+seconds(job);
            tickets.push_back({&b,&job,int(std::ceil(total))});
        }
    }
    float sw=std::min(148.f,strip.w*.206f);
    auto showLane=[&](bool defenseLane){
        const K laneKey=defenseLane?K::Sam:K::Plant;
        int slot=hq?hq->lane(laneKey):-1;
        Rect tile{x+(defenseLane?sw+4:0),y,sw,46};
        bool over=tile.contains(mouse);
        RGB accent=defenseLane?0xc3a2ff:cyan;
        art.fill(tile,over?0x214556:ink,slot<0?.86f:.98f,4);
        art.stroke(tile,over?accent:trim,1,.8f,4);
        art.text(slot>=0&&pinned(hq->queue[slot].receipt)?L"已选址":defenseLane?L"防御":L"主建筑",{tile.x+8,y+2,65,18},12.4f,accent,true);
        if(slot<0){
            art.text(hq?L"空闲":L"待展开",{tile.x+8,y+19,70,23},13.5f,subtle,true);
            art.text(defenseLane?L"⇧ B":L"B",{tile.right()-54,y+6,46,32},14,over?paper:subtle,true,Align::Right);
            zone(tile,defenseLane?Op::DefenseTab:Op::BuildTab,defenseLane?5:0,0,
                 defenseLane?L"Shift + B    防御建筑可与主建筑同时预制":L"B    每座指挥部能同时预制一座主建筑和一座防御建筑");
            return;
        }
        auto& order=hq->queue[slot];auto& spec=profile(order.kind);
        bool ready=order.fraction>=1;
        int eta=int(std::ceil(seconds(order)));
        std::wstring costInfo=g.blitz?L"右键取消":L"右键取消，退还 "+credits(spec.cost);
        art.text(spec.shortName,{tile.x+8,y+19,sw-12,21},13.7f,paper,true);
        art.text(ready?L"部署":hq->silenced()?L"封锁":!p.online()?L"缺电":num(eta)+L" 秒",{tile.right()-52,y+2,44,18},
                 12.6f,ready?gold:p.online()?accent:danger,true,Align::Right);
        art.fill({tile.x+4,tile.bottom()-4,tile.w-8,3},trim);
        art.fill({tile.x+4,tile.bottom()-4,(tile.w-8)*order.fraction,3},ready?gold:accent);
        if(over||ready)art.stroke(tile,ready?gold:accent,1.2f,.88f,4);
        zone(tile,Op::Cancel,hq->id,order.receipt,(ready?L"左键部署":order.kind==K::Wall?L"左键定位指挥部":
            pinned(order.receipt)?L"已选址，左键重新选址":L"左键提前选址，完工自动部署")+std::wstring(L"\n")+costInfo);
    };
    showLane(false);showLane(true);
    const int jobs=int(tickets.size());
    int lastPage=std::max(0,jobs-1)/pageOrders;
    queuePage=std::min(queuePage,lastPage);
    float base=x+sw*2+9;
    float room=strip.right()-base;
    if(lastPage){
        const auto pageText=num(queuePage+1)+L" / "+num(lastPage+1);
        button({base,y,23,46},L"‹",Op::QueuePage,-1,false,L"上一页   Page Up   "+pageText,19);
        button({strip.right()-23,y,23,46},L"›",Op::QueuePage,1,false,L"下一页   Page Down   "+pageText,19);
        base+=26;room-=52;
    }
    float step=std::min(room*.25f,110.f);
    for(int n=0;n<pageOrders&&n+queuePage*pageOrders<jobs;n++){
        auto [b,job,eta]=tickets[n+queuePage*pageOrders];auto& t=profile(job->kind);float f=job->fraction;
        Rect tile{base+(n%4)*step,y+(n/4)*24.f,step-3,22};
        art.fill(tile,tile.contains(mouse)?0x324a55:0x102b37,.96f,3);
        if(f>0)art.fill({tile.x,tile.bottom()-2,tile.w*f,2},f>=1?gold:good);
        bool site=building(job->kind),plan=site&&(f>=1||job->kind!=K::Wall);
        std::wstring status=f>=1?(site?L"部署":L"待出"):b->silenced()?L"封锁":
            site&&pinned(job->receipt)?L"已选址":num(eta)+L"s";
        float need=14+12.7f*std::wstring_view(t.shortName).size()+10.5f*status.size();
        if(tile.w>=need){
            art.text(t.shortName,{tile.x+4,tile.y,tile.w-8,22},12.7f,paper,true);
            art.text(status,{tile.x,tile.y,tile.w-5,22},11.6f,b->silenced()?danger:f>=1?gold:cyan,true,Align::Right);
        }else art.text(t.shortName,tile,12.7f,paper,true,Align::Center);
        auto tip=std::wstring(b->spec().name)+L"   /   "+t.name;
        if(f>=1)tip+=site?L"    预制完成":L"    等待出口空闲";
        else if(b->silenced())tip+=L"    封锁中，暂停生产";
        else tip+=L"    预计 "+num(eta)+L" 秒后完成";
        tip+=plan?(pinned(job->receipt)?L"\n左键改址":f>=1?L"\n左键部署":L"\n左键提前选址"):L"\n左键定位产线";
        tip+=g.blitz?L"，右键撤单":L"，右键撤单退还 "+credits(t.cost);
        zone(tile,Op::Cancel,b->id,job->receipt,tip);
    }
    if(!jobs&&vessels){
        bool sea=production==2;
        button({base,y,148,46},sea?L"全选海军  F7":L"全选空军  F8",Op::ChooseArm,production,false,L"选中并定位这支部队",14);
        if(mine&&transport(u->kind)&&!g.lastLanding.empty())
            button({base+152,y,146,46},L"登陆部队   V",Op::SelectLanding,0,false,L"选中最近卸载的幸存部队",14);
        else button({base+152,y,146,46},sea?L"定位船厂":L"定位机场",Op::Port,production,false,L"定位对应生产设施，右键设置集结点",14);
    }
    x=15;
    int supply=0;bool hospital=false,repairBay=false;
    for(auto& e:g.relays)if(e.alive&&!e.side&&!e.contested){
        supply+=e.supply();hospital|=e.service==Service::Hospital;repairBay|=e.service==Service::Workshop;
    }
    int operating=0;
    for(auto& e:g.entities)if(e.playerOwned()&&e.ready()&&e.kind==K::Refinery){
        auto* h=g.minerAt(e.rallyMine);if(h&&!h->anchored)++operating;
    }
    Rect overview{x,y+5,246,36};
    art.fill(overview,ink,.9f,4);art.stroke(overview,trim,1,.93f,4);
    if(g.blitz){
        art.text(L"1 装甲  2 步兵  3 空军  4 海军  5 火炮",overview,12.5f,cyan,true,Align::Center);
        if(overview.contains(mouse))hint=L"数字键选中，连按两次定位。Ctrl + 数字重编。\n新兵按出厂建筑编入 1–4 队。右键队标可改绑集结。";
        return;
    }
    art.text(L"采矿 "+num(operating),{x+9,y+5,62,36},13.3f,operating?gold:subtle,true);
    art.text(L"补给 "+num(supply),{x+74,y+5,59,36},13.3f,supply?paper:subtle,true);
    art.text(L"医院",{x+129,y+5,46,36},13.3f,hospital?good:0x7c96a2,true,Align::Center);
    art.text(L"汽修厂",{x+175,y+5,60,36},13.3f,repairBay?0xffb576:0x7c96a2,true,Align::Right);
    if(overview.contains(mouse))
        hint=L"正常运转预计每分钟收入  "+credits(operating*1500+supply*360)+
            L"\n派工程师接管中立设施，医院和汽修厂全图生效。\n对局目标    清除敌方建筑、防御塔和基地车。围墙和野战堡不计。";
}
void App::drawDrill(float x){
    auto& g=sim();auto* u=current();
    bool own=u&&u->playerOwned();
    if(own&&(u->kind==K::Tank||u->kind==K::Hauler)){
        std::wstring ability=u->kind==K::Tank?L"演练 · 液压突进":L"演练 · 缓冲装甲";
        ability+=u->cooldown>0?L"   恢复中":L"    F";
        button({x,269,306,39},ability,Op::Activate,0,u->cooldown<=0,L"演练专用。实战中使用阵营技能。");
        if(u->cooldown>0)art.fill({x,305,306*(1-u->cooldown/cooldowns[ix(u->kind)]),3},cyan);
    }else{
        art.fill({x,269,306,39},0x1b3544,1,4);
        art.text(own?L"基地车演练期间保持车形":L"左键选择蓝方车辆",{x,269,306,39},15,subtle,true,Align::Center);
    }
    button({x,317,150,39},L"指定碾压   G",Op::Crush,0,mode==Mode::Crush,L"左键指定目标或地面");
    button({x+156,317,150,39},L"停止   X",Op::Stop);
    art.line({x,378},{x+306,378},trim);
    art.text(L"目标判定",{x,392,152,29},18,paper,true);
    art.text(own?std::wstring(u->spec().shortName):L"未选中己方",{x+148,392,158,29},15,cyan,true,Align::Right);
    int row=0;
    // Keep each training target in the list even after it has been crushed.
    std::vector<const Entity*> targets;
    for(const auto& e:g.entities)if(e.side)targets.push_back(&e);
    std::stable_sort(targets.begin(),targets.end(),[](const Entity* a,const Entity* b){
        return a->p.z<b->p.z;
    });
    for(const Entity* target:targets){
        const auto& e=*target;
        float y=428+row++*39.f;
        art.fill({x,y,306,35},0x18323f,1,4);
        art.portrait(e.kind,livery(1),{x+2,y+1,69,33},e.alive?1.f:.4f);
        art.text(e.spec().shortName,{x+76,y,64,35},15,paper,true);
        art.text(armorNames[int(e.spec().armor)],{x+133,y,80,35},13,subtle);
        bool ok=own&&u->canCrush(e);
        art.text(!e.alive?L"已碾压":!own?L"—":ok?L"可碾压":L"需绕行",{x+216,y,77,35},14,!e.alive||!own?subtle:ok?good:danger,true,Align::Center);
    }
    art.line({x,665},{x+306,665},trim);
    art.text(L"同级车辆无法互相碾压",{x,680,306,30},16,gold,true);
    art.text(L"矿车可压步兵，遇轻甲会绕行。坦克按 F 突进可压轻甲，基地车能压重甲。\n右键目标或右侧圆圈，观察实际路线。",{x,716,306,106},15,subtle,false,Align::Left,1,true);
    button({x,h()-67,150,44},L"返回主菜单",Op::Confirm,1);
    button({x+156,h()-67,150,44},L"重置演练    F4",Op::Drill,0,true);
}
void App::drawModels(){
    if(missionModel>=0){drawMissionModels();return;}
    auto& t=profile(model);float x=w()-344;
    art.fill({0,0,w(),62},ink);
    logo({20,15},32);
    art.text(L"铸潮    /    装备图鉴",{72,6,320,48},22,paper,true);
    for(int i=0;i<2;i++)button({352.f+i*139,11,132,40},factionName(Faction(i)),Op::ViewFaction,i,int(archiveFaction)==i,L"Tab 对照另一阵营",16);
    art.text(L"Tab 切换阵营",{650,13,182,36},14,subtle);
    if(campaign)button({w()-324,11,148,40},L"战役图鉴",Op::MissionModel);
    button({w()-163,11,141,40},L"返回    Esc",Op::Back);
    art.fill({x-24,62,368,h()-62},0x0d202c);art.line({x-24,62},{x-24,h()},trim);
    art.text(factionName(archiveFaction),{x,89,175,27},15,gold,true);
    art.text(tier(model)==3?L"研究所 + 实验室":tier(model)==2?L"研究所":L"基础科技",{x+103,89,218,27},14,tier(model)==3?0xdfb3ff:cyan,true,Align::Right);
    art.text(t.name,{x,121,327,49},31,paper,true);
    art.text(t.summary,{x,173,329,31},15,subtle);
    auto line=[&](int i,const wchar_t* label,const wchar_t* value){
        float dy=222.f+42*i;art.text(label,{x,dy,89,36},14,subtle,true);
        art.text(value,{x+86,dy,233,36},16,paper,true,Align::Right);
        art.line({x,dy+39},{x+318,dy+39},trim,1,.7f);
    };
    line(0,L"来源",model==K::Base?L"基地车展开":t.factory==K::None?L"特殊部署":profile(t.factory).name);
    line(1,L"防护",armorNames[int(t.armor)]);
    bool otherWeapon=model==K::Tank&&pose;
    auto armament=otherWeapon?(archiveFaction==Faction::Gale?L"反甲导弹":L"短榴弹炮"):hitNames[int(t.hit)];
    line(2,model==K::Tank?L"当前武器":L"主武器",armament);
    line(3,L"作战环境",building(model)?model==K::Shipyard?L"水面部署":landOnly(model)?L"陆地部署":L"水陆部署":
        flying(model)?L"空中":ship(model)?L"海上":amphibious(model)?L"水陆两栖":L"陆地");
    const auto* command=otherWeapon?L"切回穿甲主炮":model==K::Hauler&&pose?L"收拢施工信标":t.action;
    art.text(L"战场 F    "+std::wstring(command),{x,421,320,36},20,cyan,true);
    art.text(fieldHint(model,archiveFaction),{x,467,317,101},16,paper,false,Align::Left,1,true);
    art.line({x,575},{x+316,575},trim);
    art.text(L"战术判断",{x,596,318,34},18,gold,true);
    if(t.hit!=Hit::None){
        std::wstring strong,weak;
        for(int i=0;i<armorCount;++i){
            auto type=weaponFor(model,Armor(i),archiveFaction);
            if(model==K::Tank&&pose)type=archiveFaction==Faction::Gale?Hit::ATGM:Hit::HE;
            int value=type==Hit::None?0:damageTable[int(type)][i];
            if(value>=100&&strong.size()<20){if(!strong.empty())strong+=L" · ";strong+=armorNames[i];}
            if(value<=45&&weak.size()<20){if(!weak.empty())weak+=L" · ";weak+=armorNames[i];}
        }
        art.text(L"优先目标",{x,643,318,24},14,good,true);
        art.text(strong.empty()?L"协同友军集火":strong,{x,672,319,44},15,paper,false,Align::Left,1,true);
        art.text(L"不宜正面交战",{x,720,318,24},14,danger,true);
        art.text(weak.empty()?L"留意对手武器及射程":weak,{x,749,319,51},15,subtle,false,Align::Left,1,true);
    }else{
        std::wstring advice=superweapon(model)?L"建成后位置公开。断电、封锁或失去科技会打断引导，优先保护电厂和实验室。":
            transport(model)?L"运输工具被摧毁时载员也会损失。先检查岸防，卸载后按 V 快速选中登陆部队。":
            building(model)?L"保护供电，分散布置。相邻的高价值建筑容易被同一轮齐射击中。":
            L"不要单独迎战。用作战部队掩护行动，优先选择掩体或避开敌方火力的路线。";
        art.text(advice,{x,645,316,126},16,subtle,false,Align::Left,1,true);
    }
    button({x,h()-76,318,46},L"打开游戏外手册   ·   查看详细参数",Op::Manual);
    button({20,83,130,39},paint?L"红队涂装":L"蓝队涂装",Op::Paint);
    button({161,83,100,39},pitch>1.4f?L"斜俯视":L"俯视",Op::Angle);
    if(variantAvailable()){
        std::wstring label=infantry(model)?L"作战姿态":model==K::Hauler?L"展开信标":model==K::Tank?L"换装武器":
            model==K::Siege?L"展开组件":transport(model)?L"载员外观":L"旋转炮塔";
        button({272,83,126,39},label+L"  F",Op::Pose,0,pose,L"仅预览模型，不改变战场命令。",15);
    }
    float leftArea=w()-368;
    Rect guide{19,h()-303,leftArea-38,54};
    art.fill(guide,0x0d202c,.95f,4);
    const auto& advice=tactic(model,archiveFaction);
    float column=guide.w*.52f;
    art.text(L"用法",{guide.x+16,guide.y,54,54},14,cyan,true);
    art.text(advice.use,{guide.x+69,guide.y,column-80,54},14,paper,true,Align::Left,1,true);
    art.fill({guide.x+column,guide.y+13,1,28},trim);
    art.text(L"威胁",{guide.x+column+18,guide.y,54,54},14,gold,true);
    art.text(advice.threat,{guide.x+column+69,guide.y,guide.w-column-81,54},14,paper,true,Align::Left,1,true);
    art.fill({0,h()-238,leftArea,238},0x091923);
    for(int i=0;i<4;i++)button({18.f+i*92,h()-228,85,33},branchNames[i],Op::ShowArm,i,album(model)==i,L"",14);
    art.text(L"拖动旋转    滚轮缩放    ←  →  切换",{395,h()-228,leftArea-420,33},14,subtle,false,Align::Right);
    auto gallery=catalogue(album(model),true);
    bool singleRow=gallery.size()<=7;
    const int columns=singleRow?int(gallery.size()):int((gallery.size()+1)/2);
    float stride=(leftArea-30)/columns;
    for(int i=0;i<int(gallery.size());i++){
        K k=gallery[i];bool active=k==model;
        Rect cell{18+(i%columns)*stride,h()-183+float(i/columns)*87,stride-6,singleRow?168.f:81.f};
        art.fill(cell,active?0x344443:cell.contains(mouse)?0x213e4c:0x142c38,1,4);
        art.stroke(cell,active?gold:trim,active?2.f:1.f,1,4);
        art.portrait(k,livery(paint),{cell.x,cell.y,cell.w,cell.h-(singleRow?34:22)});
        art.text(singleRow&&stride>=129?profile(k).name:profile(k).shortName,{cell.x,cell.bottom()-(singleRow?37:26),cell.w,singleRow?30.f:23.f},singleRow?14.5f:13.f,
            active?gold:paper,true,Align::Center);
        zone(cell,Op::ShowModel,ix(k));
    }
}
void App::drawOverlay(){
    art.fill({0,0,w(),h()},0x02111b,.73f);
    if(online&&(overlay==Overlay::Pause||overlay==Overlay::Return||overlay==Overlay::End)){drawOnlineOverlay();return;}
    if(campaign&&overlay==Overlay::End){drawMissionEnd();return;}
    if(lesson&&overlay==Overlay::End){drawTutorialEnd();return;}
    if(overlay==Overlay::Tech){drawTech();return;}
    if(overlay==Overlay::Protocols){drawProtocolTree();return;}
    if(overlay==Overlay::Save||overlay==Overlay::ReplaceSave){drawSaveDialog();return;}
    bool help=overlay==Overlay::Help,settings=overlay==Overlay::Settings,end=overlay==Overlay::End,pause=overlay==Overlay::Pause;
    float width=help?758.f:settings?530.f:495.f,height=help?840.f:settings?613.f:pause?586.f:end?475.f:300.f;
    Rect box{(w()-width)/2,(h()-height)/2,width,height};
    art.fill(box,0x0c202e,1,8);art.stroke(box,0x456677,1.41f,1,8);
    art.fill({box.x+33,box.y+25,42,4},gold);
    float x=box.x+33,y=box.y+40,span=box.w-66;
    auto& g=sim();
    auto title=help?(commandHelp?L"战术指挥速查":L"战场操作指南"):settings?L"操作与视听":end?(g.winner==Game::simultaneousDraw?L"平局":g.winner==0?L"作战胜利":L"阵地失守"):pause?L"战场已暂停":
        overlay==Overlay::Restart?L"重新开始对局？":L"返回主菜单？";
    art.text(title,{x,y,span,54},30,paper,true);y+=73;
    if(help){
        button({box.right()-239,box.y+45,206,42},commandHelp?L"基础规则    Tab   ›":L"战术指挥    Tab   ›",Op::HelpTab);
        using Line=std::pair<const wchar_t*,const wchar_t*>;
        constexpr Line shortcuts[]={
            {L"切换生产栏",L"B 建筑，I 步兵，U 战车，J 海军，K 空军。切栏时仍选中前线部队。"},
            {L"快速生产",L"第一行按 Q、W、E。例如依次按 B W 预制精炼厂，按 U W 生产坦克。"},
            {L"后续卡片",L"按住 Ctrl 查看键位。第 4 到 10 张依次按 Ctrl + A S D Z X C T。"},
            {L"批量与撤单",L"Shift 加左键造 5 个，Shift 加右键撤 5 个。Ctrl + 退格撤回最新一单。"},
            {L"产线与补兵",L"Ctrl 加 I / U / J / K 轮选产线。F4 重复上次单位订单，Shift + F4 补 5 个。"},
            {L"提前选址",L"Enter 或再按同键选址，Alt 吸附。Ctrl + Enter 主建筑，Shift + Enter 防御。"},
            {L"快速选兵",L"双击选屏内同类，Ctrl 单击选全图同类。英文句号选待命战力，F2 全选作战单位。"},
            {L"保存编队",L"Ctrl + 数字保存或替换，支持 1 到 9 和 0。单击下方空位也能建队。"},
            {L"召回与定位",L"按数字选队，连按两次定位。Shift + 数字临时加选，Alt + 数字只看位置。"},
            {L"调整成员",L"Ctrl + Shift + 数字追加，Ctrl + Alt + 数字清空。右键队标也能追加。"},
            {L"生产增援",L"选兵营、工厂、船坞或机场，右键队标绑定。再次右键解除。新兵自动入队。"},
            {L"集结旗",L"生产建筑右键设旗，按 A 再左键设攻移旗。旗帜优先，X 撤旗后可自动会合。"},
            {L"强制移动",L"右键移动、攻击或跟随。Alt + 右键只指定地点，忽略点击处的单位和矿床。"},
            {L"行军路线",L"Shift + 右键追加指令。退格撤回最后一个待执行路点，X 或 S 停止并清空。"},
            {L"巡逻 P",L"按 P 后左键指定折返点，沿途接战。按住 Shift 连点多个位置，形成巡逻环线。"},
            {L"作战指令",L"A 攻击移动，G 碾压，均支持 Shift 连点。D 驻守，F 技能，Tab 换兵种。"},
            {L"战术地图 L",L"左键拖动镜头，滚轮缩放。可下达移动、集火、采矿、集结和定点技能。"},
            {L"战况定位",L"F5 定位易主或遇袭点，H 回基地，Ctrl + H 轮选基地，T 查看全图。"},
            {L"分兵指挥",L"F6 陆军，F7 海军，F8 空军，Y 选英雄，V 选择最近卸载的部队。"},
            {L"协议  F9",L"方向键选协议，回车学习。左侧图标或 Alt + Q / W / E / R / T 选技，右键取消。"}
        };
        constexpr Line rows[]={
            {L"胜负",L"清除敌方正式建筑、防御塔和基地车。围墙、野战堡、矿车及占领的中立设施不计。"},
            {L"建造与生产",L"B 主建筑，Shift+B 防御，两栏可同时建造。I 步兵，U 战车，J 海军，K 空军。"},
            {L"选址与订单",L"再按同键或 Enter 提前选址。下方订单左键查看，右键撤单。可在设置中开启下单即选址。"},
            {L"对手与录像",L"对手选择可切换全力 AI 和脚本 Bot。遭遇战默认录制，主菜单按 L 重看实战。"},
            {L"英雄 Y",L"建成实验室后兵营招募。镇澜按 F 开盾，流萤按 F 后点空地突袭。"},
            {L"机场",L"截击机和轰炸机占固定翼机位，弹尽返航。缺电暂停装填。"},
            {L"协议与科技",L"局内 F9 学协议，战损加快升级。F10 查科技，失去前置会自动退单退款。"},
            {L"超级武器",L"Z 区域打击，C 脉冲塔，再点战场或小地图。断电、封锁、打掉前置可打断引导。"},
            {L"中立设施",L"工程师右键接管。补给站提供资金，医院和汽修厂分别为全图步兵和车辆恢复生命。"},
            {L"运输突袭",L"陆军右键登艇，步兵右键登机。选载具按 F 指定登陆点，V 选最近卸载的部队。"},
            {L"工程兵",L"右键敌方设施接管，右键己方建筑抢修，完成后消耗。靠近磁雷自动拆除。"},
            {L"海岸驻军",L"步兵右键驻军楼。选楼按 F 撤出。英雄、工程师能游泳过海。"},
            {L"框选",L"左键拖框，Shift 加选，双击选同类。Alt 拖框可带上矿车与基地车。"},
            {L"炮击残影",L"远程炮兵可自动炮击残影。右键指定残影，Ctrl + 右键强攻地面，X 停火。"},
            {L"进攻与晋级",L"A 攻移，G 碾压，D 驻守，X 停止。尾刀按敌军造价升星，悬停头像查看。"},
            {L"海陆开局",L"基地车按 F 展开，矿车按 F 延伸建造。经沙滩下海，精炼厂建在金矿旁的金色地基。"},
            {L"单位技能",L"F 使用技能，地面目标再点左键。X 停止。海堤步兵和侦察车 Shift+F 用副技能。"},
            {L"编队",L"Ctrl + 数字保存编队，数字召回，连按定位。按 Tab 查看指挥速查。"},
            {L"镜头",L"鼠标移至窗口或屏幕外沿平移。中键拖动，滚轮缩放，H 回基地，T 看全图。"},
            {L"系统",L"空格暂停后 F2 保存。M 配乐，N 音效，F3 图鉴和手册，F11 全屏。"}
        };
        static_assert(std::size(rows)==std::size(shortcuts));
        for(auto [label,body]:commandHelp?std::span(shortcuts):std::span(rows)){
            if(std::wstring_view(label)==L"系统"){
                if(campaign)body=campaign->north?L"Alt+G 定位目标，Alt+J 执行战术指令。夺港后 Alt+V 请求空投。暂停后按 F2 返回检查点。":L"Alt+G 定位目标，反击时用 Alt+V 选空投点，V 选择空降队。暂停后按 F2 读检查点。";
        else if(lesson)body=L"空格暂停后按 F2 重练本步。M 配乐，N 音效，F11 全屏。";
                if(online)body=L"O 打开聊天，Enter 发送，Esc 关闭。联机时打开菜单不会暂停战场。";
            }
            art.text(label,{x,y,111,32},15,gold,true);
            art.text(body,{x+116,y,span-114,32},14.4f,paper);
            art.line({x,y+31},{x+span,y+31},trim,1,.63f);y+=32;
        }
        button({x,box.bottom()-76,span,46},L"知道了",Op::Back,0,true);
    }else if(settings){
        auto level=[&](std::wstring_view name,float ratio,Op op){
            art.text(name,{x,y,95,42},16,paper,true);
            button({x+105,y,42,40},L"−",op,-1);
            art.fill({x+163,y+17,167,6},trim,1,3);art.fill({x+163,y+17,167*ratio,6},gold,1,3);
            button({x+346,y,42,40},L"+",op,1);
            art.text(ratio<.01f?L"静音":ratio>.7f?L"高":ratio>.35f?L"中":L"低",{x+393,y,71,40},16,paper,true,Align::Right);y+=56;
        };
        level(L"配乐",quiet?0:masterMusic,Op::Music);level(L"音效",masterSfx,Op::Fx);
        button({x,y,225,42},quiet?L"启用配乐  M":L"配乐静音  M",Op::MusicToggle);
        button({x+238,y,226,42},masterSfx>0?L"音效静音  N":L"启用音效  N",Op::EffectsToggle);
        y+=55;button({x,y,225,42},full?L"恢复窗口    F11":L"切换全屏    F11",Op::Fullscreen);
        button({x+238,y,226,42},edges?L"边缘滚动    开":L"边缘滚动    关",Op::Edges);
        y+=57;
        button({x,y,225,42},directBuild?L"下单即选址    开":L"下单即选址    关",Op::DirectBuild,0,directBuild,
            L"预制建筑后立即选择位置，围墙除外。\n关闭时可按 Enter 或再点同一张卡选址。");
        button({x+238,y,226,42},showKeys?L"常显生产键位    开":L"常显生产键位    关",Op::ShowKeys,0,showKeys,
            L"在每张生产卡上显示快捷键。关闭时按住 Ctrl 查看。");
        art.text(L"F4 重复生产上个单位，Ctrl 加栏目键轮选产线。",{x,y+47,span,29},14,subtle);
        y+=89;
        art.text(audio&&audio->live()?L"岸线脉冲   /   实时分层配乐":L"音频输出未启用",{x,y,span,29},16,gold,true);
        art.text(L"配乐随建设、接敌、交火与战场形势自动变化",{x,y+35,span,25},14,subtle);
        art.text(display.gpu(),{x,y+65,span,22},13,subtle);
        button({x,box.bottom()-72,span,44},L"返回",Op::Back,0,true);
    }else if(pause){
        if(campaign)art.text(std::wstring(L"危港行动   /   ")+campaign->name(),{x,y,span,31},16,subtle);
        else if(lesson)art.text(L"断潮湾   /   新手教程",{x,y,span,31},16,subtle);
        else art.text((g.blitz?L"巅峰决战   /   ":fullProtocols?L"协议演习   /   ":g.coast?L"海岸攻防   /   ":g.heroes?L"双雄前线   /   ":g.field?L"步兵前线   /   ":g.arsenal?L"超武决战   /   ":g.joint?L"海空前线   /   ":g.arena.large?L"双岬海峡   /   ":L"断潮湾   /   ")+std::wstring(g.drill?L"碾压演练":rivalName(rivalMode,difficulty)),{x,y,span,31},16,subtle);
        y+=31;
        art.text(campaign?L"战役检查点仅在本关内保留，本关不录像。":lesson?L"每步自动设检查点，离开教程后清除。":g.drill?L"演练不录像":duel&&duel->recording()?L"●  正在录像    返回菜单或结束对局时保存":autoRecord?L"本局无法录制":L"本局已关闭录像",{x,y,span,25},14,duel&&duel->recording()?cyan:subtle);
        y+=45;button({x,y,span,54},L"继续战斗    空格",Op::Resume,0,true,L"",18);
        y+=69;button({x,y,span,46},campaign?L"返回检查点    F2":lesson?L"重练本步    F2":L"保存战局    F2",campaign?Op::RetryMission:lesson?Op::LessonUndo:Op::SaveList);
        y+=57;button({x,y,span,46},L"操作指南",Op::Guide);
        y+=57;button({x,y,span,46},L"操作与视听",Op::Settings);
        y+=57;button({x,y,span,46},L"重新开始",Op::Restart);
        y+=57;button({x,y,span,46},L"返回主菜单",Op::Menu);
    }else if(end){
        art.text(std::wstring(g.winner==Game::simultaneousDraw?L"双方同时失去最后据点":g.winner==0?L"敌方建筑、防御塔与基地车已全部清除":L"我方已无建筑、防御塔或基地车"),
                 {x,y,span,39},18,subtle);
        y+=63;
        for(int side=0;side<2;side++){
            Rect line{x,y+side*54.f,span,47};art.fill(line,0x183645,1,4);
            art.text(side?rivalName(rivalMode,difficulty):L"我方",{line.x+16,line.y,174,47},15,ownerColor(side),true);
            art.text(factionName(g.factions[side]),{line.x+116,line.y,span-136,47},17,paper,true,Align::Right);
        }
        if(duel&&!duel->failed()&&!duel->path().empty()){
            button({x,box.bottom()-142,141,46},L"观看本局",Op::WatchPlayer,1,true);
            button({x+149,box.bottom()-142,136,46},L"本局战报",Op::PlayerReview,1);
            button({x+293,box.bottom()-142,136,46},L"录像目录",Op::PlayerFolder);
        }else art.text(autoRecord?L"本局未能录制":L"录像已关闭",{x,box.bottom()-142,span,46},15,subtle);
        button({x,box.bottom()-81,201,48},L"回主菜单",Op::Confirm,1);
        button({x+216,box.bottom()-81,213,48},L"再来一局",Op::Confirm,0,true);
    }else{
        art.text(campaign?L"当前关卡进度和临时检查点将被清除。":L"当前对局进度会被清空。",{x,y,span,45},17,subtle);
        button({x,box.bottom()-87,201,48},L"取消",Op::Back);
        button({x+216,box.bottom()-87,213,48},L"确认",Op::Confirm,0,true);
    }
}
void App::drawTooltip(){
    if(hint.empty()||drag!=Drag::None||popup())return;
    int lines=int(std::count(hint.begin(),hint.end(),L'\n'))+1;
    float width=lines>1?373.f:std::min(406.f,36+float(hint.size())*15);
    if(lines==1&&hint.size()>24)lines=2;
    float height=24.f+lines*24;
    float x=mouse.x+19;
    if(mouse.x>w()-390)x=w()-356-width;
    Rect r{bound(x,9.f,w()-width-7),bound(mouse.y+18,9.f,h()-height-12),width,height};
    art.fill(r,0x07151e,.974f,5);art.stroke(r,0x537585,1,1,5);
    art.text(hint,r.inset(10),14.5f,paper,false,Align::Left,1,true);
}
}
