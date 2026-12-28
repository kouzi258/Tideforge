#include "game.hpp"
#include "tactics.hpp"
#include <nlohmann/json.hpp>
#include <windows.h>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <iostream>
#include <iterator>

using namespace forge;
namespace {
std::wstring weapon(K k,Faction f){
    const auto& t=rule(k,f);
    if(t.hit==Hit::None)return L"—";
    return std::wstring(hitNames[int(t.hit)])+L" "+std::to_wstring(t.baseDamage)+(twinGun(k,f)?L" × 2":L"");
}
std::wstring requirement(K k){
    switch(k){
        case K::Base:return L"基地车展开";
        case K::Academy:case K::Factory:case K::Shipyard:case K::Airfield:return L"精炼厂";
        case K::Depot:return L"重工厂";
        case K::Lab:case K::Bastion:return L"研究所";
        case K::Citadel:case K::Orbital:case K::Pulse:return L"研究所和实验室";
        default:return L"指挥部";
    }
}
#include "guide.inl"
std::string reference(){
    std::wostringstream out;
    out<<L"# 铸潮 0.11.6 · 装备参数表\n\n"
        L"数据由游戏规则生成。推荐打开[离线指挥官手册](指挥官手册.html)，可并排比较两个阵营、搜索技能并按护甲查看伤害。[对局指南](守势与突袭.md)和[平衡试验](守势与突袭-平衡测试.md)另列。\n\n"
        L"速度列为基础值，单位为格每秒。断潮湾地面与水面单位乘 1.14，飞机乘 1.08。双岬海峡地面单位乘 1.60，舰船乘 1.55，飞机乘 1.35。自带矿车的固定矿线按 10 秒一趟结算。时间按游戏秒计。费用后的时间是供电充足时的生产时间。武器列为未晋升单位的单发基础伤害，双炮以 × 2 标注。每座机场有 "<<hangarSlots<<L" 个固定翼机位。截击机带 "<<magazine(K::Interceptor)<<L" 发弹，装填 4 秒。轰炸机每次普攻或整组集束后降落装填 6 秒。往返、排队及起降时间另计。破折号表示没有常规武器或无需等待。\n\n";
    out<<L"## 尾刀晋级\n\n"
        L"最后一击归个人。累计击毁的敌军造价严格超过自身造价的 2 倍升一星，达到 3.5 倍升二星，达到 5 倍升三星。单次击毁可以跨级。造价 120 的步兵累计 240 仍为零星，累计 420 为二星，累计 600 为三星。\n\n"
        L"每星增加 11.5% 的基础伤害，降低 6.5% 的常规承伤。二星起射击间隔缩短 8%，三星在 4 秒未受击后每秒恢复 0.6% 最大生命。碾压仍只判断碾压等级。\n\n"
        L"计入敌方单位、付费建筑与一同阵亡的载员。展开的指挥部按基地车计，临时野战堡按建造费计。助攻、友伤、免费空降兵、中立设施、幸存的驻军不计。战地协议继续按时间和己方战损独立升级。\n\n";
    out<<L"## 矿区与中立设施\n\n"
        L"精炼厂 2500，一座金矿绑定一座精炼厂和一辆作业矿车。每次交矿 250，连续作业每分钟 1500。每座指挥部各有一栏主建筑和一栏防御建筑。\n\n"
        L"双人图有两座海上补给站、一座陆上补给站。首占每站得 500，之后每 5 秒得 30。海上站每 0.5 秒为 8 格内的己方舰船恢复 5。医院每秒为己方步兵恢复最大生命的 0.65%，汽修厂每秒为己方车辆恢复最大生命的 0.45%，全图生效，同类不叠加。\n\n";
    out<<L"## 战地协议\n\n"
        L"遭遇战中按 P 可进行满点演习。对局内按 F9 升级，点击左侧技能图标选择目标。下表冷却、持续与预警均以秒计。瞬发类只在结算帧生效。试排路线和计算战损经验请打开[战地协议手册](指挥官手册.html#protocols)。\n\n"
        L"普通开局初始一点，每秒获得 "<<protocolPerSecond<<L" 经验。各级累计经验";
    for(auto t:protocolThresholds)out<<L" "<<t;
    out<<L"。被敌方击毁时增加经验，主动牺牲、友伤和免费援军除外。未升级的基础数值列在装备表中。\n\n"
        L"| 阵营 | 分支 | 名称 | 前置 | 半径 | 冷却 | 预警 | 持续 | 作用 |\n| --- | --- | --- | --- | ---: | ---: | ---: | ---: | --- |\n";
    for(int n=0;n<protocolCount;n++){
        auto& d=protocolTable[n];
        out<<L"| "<<factionName(protocolFaction(ProtocolId(n)))<<L" | "<<protocolBranches[n/3]<<L" | "<<d.name
            <<L" | "<<(n%3?protocolTable[n-1].name:L"无")<<L" | "<<d.radius<<L" | "<<d.cooldown<<L" | "<<d.delay*timeStep
            <<L" | "<<(d.duration<=1?0:d.duration*timeStep)<<L" | "<<d.detail<<L" |\n";
    }
    out<<L"\n";
    constexpr const wchar_t* titles[]={L"建筑",L"陆军",L"海军",L"空军"};
    for(auto f:{Faction::Seawall,Faction::Gale}){
        for(int group=1;group<4;group++){
            out<<L"## "<<factionName(f)<<L" · "<<titles[group]<<L"\n\n"
                L"| 名称 | 等级 | 生产设施 | 资金 / 秒 | 生命 | 护甲 | 速度 | 视野 | 普攻 | 间隔 | 射程 |\n"
                L"| --- | --- | --- | ---: | ---: | --- | ---: | ---: | --- | ---: | ---: |\n";
            for(int level=1;level<=3;level++)for(K k:catalogue(group))if(tier(k)==level){
                auto& t=rule(k,f);
                out<<L"| "<<t.name<<L" | T"<<level<<L" | "<<rule(t.factory,f).shortName<<L" | "<<t.cost<<L" / "<<t.seconds
                    <<L" | "<<t.hp<<L" | "<<armorNames[int(t.armor)]<<L" | "<<t.speed<<L" | "<<t.sight
                    <<L" | "<<weapon(k,f);
                if(k==K::Bomber)out<<L" | 每轮返航 | "<<t.range;
                else if(t.hit!=Hit::None)out<<L" | "<<t.interval<<L" | "<<t.range;
                else out<<L" | — | —";
                out<<L" |\n";
            }
            out<<L"\n### "<<titles[group]<<L"技能与反制\n\n"
                L"| 名称 | F 技能 | 冷却秒数 | 效果 | 需要警惕 |\n"
                L"| --- | --- | ---: | --- | --- |\n";
            for(int level=1;level<=3;level++)for(K k:catalogue(group))if(tier(k)==level){
                auto& t=rule(k,f);
                out<<L"| "<<t.shortName<<L" | "<<t.action<<L" | ";
                if(cooldownFor(k,f))out<<cooldownFor(k,f);
                else out<<L"—";
                out<<L" | "<<t.hint<<L" | "<<tactic(k,f).threat<<L" |\n";
            }
            out<<L"\n";
        }
        out<<L"## "<<factionName(f)<<L" · 建筑与设施\n\n"
            L"指挥部由基地车展开。围墙可拖动铺设，其他建筑由指挥部预制。指挥部的陆地建造半径为 "<<buildRadius<<L" 格，海上为 "<<dockRadius<<L" 格。其他符合条件的建筑最多延伸 "<<extensionRadius<<L" 格，围墙不延伸。矿车展开后延伸 "<<relayReach<<L" 格，没有生产队列。电力列的正数表示供电，负数表示耗电。\n\n"
            L"| 名称 | 建造前置 | 资金 / 秒 | 生命 | 护甲 | 电力 | 占地 | 用途 |\n"
            L"| --- | --- | ---: | ---: | --- | ---: | --- | --- |\n";
        for(K k:facilities){
            auto& t=rule(k,f);
            out<<L"| "<<t.name<<L" | "<<requirement(k)<<L" | "<<t.cost<<L" / "<<t.seconds
                <<L" | "<<t.hp<<L" | "<<armorNames[int(t.armor)]<<L" | "<<(t.power>0?L"+":L"")<<t.power
                <<L" | "<<t.width<<L" × "<<t.depth<<L" | "<<t.hint<<L" |\n";
        }
        for(auto k:{K::Turret,K::Sam,K::Bastion,K::Citadel}){
            auto& t=rule(k,f);
            out<<L"\n"<<t.name<<L"的普攻为"<<weapon(k,f)<<L"，间隔 "<<t.interval<<L" 秒，射程 "<<t.range<<L" 格。\n";
        }
        out<<L"\n";
    }
    out<<L"\n## 陆地碾压\n\n"
        L"普通移动和指定碾压共用同一判定。只有移动方的当前碾压等级达到敌人被碾压等级时才可压过。地面单位的碾压等级始终低于自己的被碾压等级。\n\n"
        L"| 海堤工业 / 岚翼联邦 | 常态 | 副武器模式 | 被碾压等级 |\n"
        L"| --- | ---: | ---: | ---: |\n";
    for(K k:recruits)out<<L"| "<<rule(k).name<<L" / "<<rule(k,Faction::Gale).name<<L" | "<<crushLevelFor(k,false)<<L" | "<<crushLevelFor(k,true)<<L" | "<<crushThreshold(k)<<L" |\n";
    out<<L"\n## 伤害与护甲倍率\n\n"
        L"单位为百分比。0 表示免疫，100 表示基础伤害。实际伤害还受标记、烟幕、技能、晋升和爆心距离影响。高爆弹、火箭齐射、舰炮与航空炸弹的溅射对己方造成 50% 伤害。围墙对机枪免疫。磁雷基础伤害 460。电弧二次、三次命中分别保留 65% 和 40% 伤害。碾压另须通过等级、阵营、地面层和接触判定。\n\n"
        L"| 伤害类型 |";
    for(auto* name:armorNames)out<<L" "<<name<<L" |";
    out<<L"\n| --- |";
    for(int j=0;j<armorCount;j++)out<<L" ---: |";
    for(int i=0;i<damageKinds;i++){
        out<<L"\n| "<<hitNames[i]<<L" |";
        for(int value:damageTable[i])out<<L" "<<value<<L" |";
    }
    out<<L"\n\n## 自动切换武器\n";
    for(auto f:{Faction::Seawall,Faction::Gale})for(int j=0;j<kinds;j++){
        K k=K(j);
        for(int i=0;i<damageKinds;i++){
            if(rule(k,f).hit==Hit(i))continue;
            std::wstring targetsText;
            for(int h=0;h<armorCount;h++)if(weaponFor(k,Armor(h),f)==Hit(i)&&damageTable[i][h]){
                if(!targetsText.empty())targetsText+=L"、";
                targetsText+=armorNames[h];
            }
            if(!targetsText.empty())out<<L"\n- "<<rule(k,f).name<<L"对"<<targetsText<<L"改用"<<hitNames[i]
                <<L"，基础伤害 "<<rawDamage(k,Hit(i),f)<<L"。";
        }
    }
    out<<L"\n";
    return utf8(out.str());
}
bool process(const std::filesystem::path& path,const std::string& data,bool check){
    if(check){
        if(readGuideFile(path)!=data){
            std::wcerr<<L"Stale manual "<<path<<L". Rebuild with TideForgeGuide --write.\n";
            return false;
        }
        return true;
    }
    std::ofstream file(path,std::ios::binary);
    file<<data;file.close();
    return bool(file);
}
}
int wmain(int argc,wchar_t** argv)try{
    if(argc!=3&&argc!=7)return 2;
    auto mode=std::wstring_view(argv[1]);
    if(mode!=L"--check"&&mode!=L"--write")return 2;
    bool check=mode==L"--check";
    if(!process(argv[2],reference(),check))return 1;
    if(argc==7&&!process(argv[3],handbook(argv[4],argv[5],argv[6]),check))return 1;
    std::cout<<"Manual covers "<<kinds*2<<" entries, "<<damageKinds<<" damage types and "<<armorCount<<" armor classes.\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
