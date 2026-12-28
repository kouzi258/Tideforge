#pragma once
#include "rules.hpp"
#include <bit>

namespace forge {
// Stable protocol codes are shared by the UI, replays and the two bot seats.
// Each column is a branch, read from its first tier to its third.
enum class ProtocolId : int {
    Hull,Dome,EMP, Aviation,Survey,Turnaround, Recovery,Swarm,Grid,
    Pursuit,Frenzy,Drop, Racks,Flare,Run, Bounty,Mines,Reactor, Count
};
constexpr int protocolCount=int(ProtocolId::Count),protocolsPerSide=9;
constexpr int protocolPerSecond=6;
inline constexpr std::array<int,5> protocolThresholds{0,900,2100,3600,5400};
struct ProtocolSpec{
    const char* code;
    const wchar_t* name;
    const wchar_t* summary;
    const wchar_t* detail;
    int cooldown=0;
    float radius=0;
    int delay=0,duration=0; // Simulation ticks, cooldown is in seconds.
    bool blind=false;
    constexpr bool active()const{return cooldown>0;}
};
inline constexpr ProtocolSpec protocolTable[]={
    {"hull",L"复层装甲",L"装甲与舰艇更耐打",L"为车辆和舰艇加装夹层装甲。已有单位保留当前生命比例，基地车除外。"},
    {"dome",L"镇浪穹顶",L"掩护区域内的友军",L"在可见区域撑开护盾，友军与建筑进入后减伤。离开护盾就会失去保护，无法防碾压。",58,9,0,170},
    {"blackout",L"静电潮汐",L"瘫痪载具与防御塔",L"短暂预警后，使范围内的敌方机械部队、塔和超武停火，清除其护盾。步兵不受影响。",86,10,36,1},
    {"aviation",L"远海航空",L"加固机体，扩充载荷",L"所有飞机获得加固机体。截击机增挂导弹，轰炸机追加投弹，完成本轮投放后仍需返航。"},
    {"survey",L"云隙侦察",L"穿透迷雾，搜寻潜艇",L"向任意水陆区域投放高空探测器，持续提供视野，识别潜艇和磁雷。",44,16,0,260,true},
    {"turnaround",L"快速整备",L"提速装填，修复战机",L"机场加快补弹，同时修复完成装填的战机。需要供电正常的机场。"},
    {"recovery",L"残材回运",L"损失部队返还军费",L"由敌人击毁的己方作战部队可回收部分造价。主动牺牲、友伤和免费援军除外。"},
    {"swarm",L"维修蜂群",L"持续抢修，解除封锁",L"向已探明的区域派遣维修机群。持续修复友方建筑与机械部队，并解除电磁封锁。",64,10,0,180},
    {"grid",L"并联电网",L"强供电，加速生产",L"提高每座电站的发电量。供电正常时加速预制和训练，断电时不提供速度加成。"},
    {"pursuit",L"猎杀接力",L"击杀后加速追击",L"部队击毁敌方作战单位后，短时加快移动与射击，并缩短当前装填。"},
    {"frenzy",L"赤线突击",L"加速冲锋，承受易伤",L"区域内的己方地面和海上战斗单位摆脱减速，提高移速、射速，但受到更多伤害。",49,9,0,160},
    {"drop",L"破阵空降",L"在敌后投入突击队",L"预警后空降步枪兵、火箭兵与爆破兵。需要可见的陆地和空余人口，空降兵阵亡不产生协议经验。",99,4,56,1},
    {"racks",L"裂羽挂架",L"扩展密集轰炸弹幕",L"轰炸机普攻向两侧追加小型炸弹，技能沿进攻方向延伸轰炸带。截击机多挂载一枚导弹。"},
    {"flare",L"猎场信标",L"侦察并标记敌军",L"将警戒信标投至任意区域。暴露并标记侦察范围内的敌军，使其更易受到攻击。",48,12,0,180,true},
    {"run",L"掠火走廊",L"沿航线连续轰炸",L"以目标为中心，沿己方基地朝目标的方向连续轰炸。预警后落弹，注意疏散友军。",96,4.25f,48,25},
    {"bounty",L"战地征收",L"消灭敌军获得军费",L"击毁敌方作战单位时夺取一部分军费。墙体、建筑、友军和免费增援不计。"},
    {"mines",L"悬刃雷阵",L"空投磁雷，封锁通道",L"在可见陆地上投放一组磁雷。磁雷武装后威胁车辆，也能截获来袭反甲导弹。",71,4.4f,27,1},
    {"reactor",L"余烬反应堆",L"残骸延时殉爆",L"作战车辆和舰艇被敌方击毁后，会留下短暂预警的爆炸核心。爆炸会误伤附近友军。",0,4.7f,23,1}
};
static_assert(std::size(protocolTable)==protocolCount);
inline constexpr const wchar_t* protocolBranches[]={L"岸防工程",L"远航保障",L"工业动员",L"突击战团",L"制空猎群",L"废土武备"};
constexpr bool validProtocol(ProtocolId id){return int(id)>=0&&int(id)<protocolCount;}
constexpr const ProtocolSpec& protocolSpec(ProtocolId id){return protocolTable[int(id)];}
constexpr float blitzAdvance(ProtocolId id){
    return id==ProtocolId::Recovery?.04f:id==ProtocolId::Bounty?.06f:0.f;
}
constexpr ProtocolSpec protocolView(ProtocolId id,bool blitz){
    auto spec=protocolSpec(id);
    if(blitz&&id==ProtocolId::Recovery){
        spec.summary=L"战损加快后续补兵";
        spec.detail=L"己方作战单位被敌军击毁时，各生产建筑正在训练的部队立即获得部分进度。主动牺牲、友伤和临时援军除外。";
    }else if(blitz&&id==ProtocolId::Bounty){
        spec.summary=L"击杀加快后续补兵";
        spec.detail=L"每击毁一支敌军，各生产建筑正在训练的部队立即获得部分进度。建筑、友军和临时援军除外。";
    }
    return spec;
}
constexpr ProtocolId protocolAt(Faction f,int n){return ProtocolId(int(f)*protocolsPerSide+n);}
constexpr int protocolSlot(ProtocolId id){return int(id)%protocolsPerSide;}
constexpr Faction protocolFaction(ProtocolId id){return Faction(int(id)/protocolsPerSide);}
constexpr unsigned protocolBit(ProtocolId id){return validProtocol(id)?1u<<int(id):0u;}
constexpr int lossValue(K k,int cost){
    if(civic(k)||k==K::Wall||command(k))return 0;
    const int value=std::clamp(18+cost*22/100,40,240);
    return building(k)?value/2:value;
}
struct ProtocolState {
    unsigned learned=0;
    int merit=0,lossMerit=0,casts=0;
    std::array<int,protocolsPerSide> readyAt{};
    bool has(ProtocolId id)const{return (learned&protocolBit(id))!=0;}
    int level()const{return int(std::upper_bound(protocolThresholds.begin(),protocolThresholds.end(),merit)-protocolThresholds.begin());}
    int points()const{return level()-std::popcount(learned);}
    int remaining(ProtocolId id,int frame)const{return std::max(0,readyAt[protocolSlot(id)]-frame);}
    bool parent(ProtocolId id)const{return int(id)%3==0||has(ProtocolId(int(id)-1));}
    float progress()const{
        auto n=level();
        if(n>=int(protocolThresholds.size()))return 1;
        return float(merit-protocolThresholds[n-1])/(protocolThresholds[n]-protocolThresholds[n-1]);
    }
};
struct ProtocolField {
    ProtocolId id;
    int side;
    P p;
    int begin;
};
inline constexpr int corridorCount=7;
inline constexpr float corridorStride=3.55f;
inline P corridorOffset(P home,P p,int index,int side){
    P dir=norm2(p-home)<.1f?P{side?-1.f:1.f,0}:unit(p-home);
    return dir*((index-corridorCount/2)*corridorStride);
}
}
