#pragma once
#include "world.hpp"
#include <string>
#include <string_view>
namespace forge {
enum class Faction : int { Seawall, Gale };
constexpr const wchar_t* factionName(Faction f){return f==Faction::Gale?L"岚翼联邦":L"海堤工业";}
constexpr Faction rival(Faction f){return f==Faction::Gale?Faction::Seawall:Faction::Gale;}
enum class K : int {
    Rifle,Rocket,Scout,Tank,Gun,Hauler,MCV,Base,Plant,Refinery,Barracks,Factory,Turret,Depot,
    Flak,Cutter,Frigate,Cruiser,Sub,Interceptor,Gunship,Bomber,Seeker,Shipyard,Airfield,Sam,Lander,Lift,
    Marksman,Mechanic,Siege,Barrage,Tender,Carrier,Mariner,Sentinel,Academy,Lab,Orbital,Pulse,
    Medic,Engineer,Skyguard,Sapper,Mortar,Warden,Hero,Wall,Bastion,Citadel,Bombard,Count,None=Count,Station,House
};
constexpr int ix(K k){return static_cast<int>(k);}
constexpr int kinds=ix(K::Count);
constexpr bool civic(K k){return k==K::Station||k==K::House;}
constexpr bool tower(K k){return k==K::Turret||k==K::Sam||k==K::Bastion||k==K::Citadel;}
constexpr bool building(K k){return civic(k)||(k>=K::Wall&&k<=K::Citadel)||(k>=K::Base&&k<=K::Depot)||(k>=K::Shipyard&&k<=K::Sam)||(k>=K::Academy&&k<=K::Pulse);}
constexpr bool infantry(K k){return k==K::Rifle||k==K::Rocket||k==K::Marksman||(k>=K::Medic&&k<=K::Hero);}
constexpr bool vehicle(K k){return k==K::Bombard||(k>=K::Scout&&k<=K::MCV)||k==K::Flak||(k>=K::Mechanic&&k<=K::Barrage);}
constexpr bool rammer(K k){return k==K::MCV||k==K::Hauler;}
constexpr bool command(K k){return k==K::Base||k==K::MCV;}
// Both folded and deployed command vehicles sustain a side. Map facilities and
// field forts are civic objects, never permanent player construction.
constexpr bool keepsInPlay(K k){return k==K::MCV||(building(k)&&k!=K::Wall&&!civic(k));}
constexpr bool ship(K k){return (k>=K::Cutter&&k<=K::Sub)||k==K::Lander||k==K::Tender||k==K::Carrier;}
constexpr bool afloat(K k){return ship(k)||k==K::Shipyard;}
constexpr bool flying(K k){return (k>=K::Interceptor&&k<=K::Seeker)||k==K::Lift||k==K::Mariner||k==K::Sentinel;}
inline constexpr int hangarSlots=5,houseCapacity=6;
constexpr bool fixedWing(K k){return flying(k)&&k!=K::Gunship&&k!=K::Lift;}
constexpr int magazine(K k){return k==K::Interceptor?4:k==K::Bomber?1:0;}
constexpr bool amphibious(K k){return k==K::MCV||k==K::Scout||k==K::Hauler||k==K::Mechanic||k==K::Engineer||k==K::Hero;}
constexpr bool landOnly(K k){return k==K::Barracks||k==K::Factory||k==K::Airfield;}
constexpr bool militaryUnit(K k){return !building(k)&&k!=K::MCV&&k!=K::Hauler&&k!=K::None;}
constexpr bool transport(K k){return k==K::Lander||k==K::Lift;}
constexpr int capacity(K k){return k==K::Lander?8:k==K::Lift?6:0;}
constexpr int seatCost(K carrier,K k){
    if(!transport(carrier))return 0;
    if(infantry(k))return 1;
    if(k==K::Siege)return carrier==K::Lander?6:0;
    return carrier==K::Lander&&vehicle(k)&&k!=K::Hauler&&k!=K::MCV?3:0;
}
constexpr bool superweapon(K k){return k==K::Orbital||k==K::Pulse;}
constexpr bool defensiveKit(K k){return k==K::Wall||tower(k)||superweapon(k);}
constexpr float travelFactor(K k,bool large){
    return large?(flying(k)?1.35f:ship(k)?1.55f:1.60f):(flying(k)?1.08f:1.14f);
}
constexpr int firstSupply=500,supplyPayment=30,supplyTicks=100;
constexpr int loadTicks=115,unloadTicks=35,cycleTicks=200;
constexpr bool support(K k){return k==K::Mechanic||k==K::Tender||k==K::Medic;}
constexpr bool assists(K helper,K target){
    return helper==K::Medic?infantry(target):helper==K::Mechanic?vehicle(target):helper==K::Tender&&ship(target);
}
constexpr float serviceRange(K k){return k==K::Medic?6.f:k==K::Mechanic?7.f:k==K::Tender?10.f:0.f;}
constexpr bool globalSkill(K k){return superweapon(k)||k==K::Sentinel;}
constexpr float blastRadius(K k){return k==K::Orbital?16.f:k==K::Pulse?24.f:k==K::Scout?16.f:k==K::Carrier?9.f:25.f;}
inline constexpr int fortPrice=260;
inline constexpr float fortSeconds=60,fortWork=2,fortReach=9,relayReach=18,flareReach=35,shieldReach=9;
enum class AimKind { None, Fort, Flare, Rush, Dive };
constexpr AimKind aimedSkill(K k,Faction f){
    if(f==Faction::Seawall)return k==K::Rifle?AimKind::Fort:k==K::Scout?AimKind::Flare:AimKind::None;
    return k==K::Sapper?AimKind::Rush:k==K::Interceptor?AimKind::Dive:AimKind::None;
}
constexpr float skillReach(AimKind a){
    return a==AimKind::Fort?fortReach:a==AimKind::Flare?flareReach:a==AimKind::Rush?24.f:a==AimKind::Dive?42.f:0;
}
constexpr float impactSize(AimKind a){return a==AimKind::Rush?3.8f:a==AimKind::Dive?4.9f:0;}
constexpr bool overdrive(K k){return k==K::Rifle||k==K::Rocket||k==K::Siege||k==K::Cutter||k==K::Mariner||k==K::Skyguard||k==K::Flak||k==K::Gunship;}
constexpr int tankCharge(bool wing){return wing?184:94;}
constexpr float tankCycle(bool wing){return wing?2.52f:1.65f;}
constexpr float tankReach(bool wing){return wing?10.8f:7.3f;}
constexpr float warnTime(K k){return k==K::Orbital?6.f:4.f;}
constexpr int tier(K k){
    switch(k){
        case K::Bastion:case K::Sapper:case K::Mortar:case K::Lab:case K::Marksman:case K::Mechanic:case K::Gun:
        case K::Cruiser:case K::Sub:case K::Tender:case K::Mariner:case K::Sentinel:return 2;
        case K::Citadel:case K::Bombard:case K::Siege:case K::Barrage:case K::Carrier:case K::Bomber:
        case K::Hero:case K::Warden:case K::Orbital:case K::Pulse:return 3;
        default:return 1;
    }
}
constexpr std::array<K,3> prerequisites(K kind){
    K needed=(kind==K::Factory||kind==K::Airfield||kind==K::Shipyard||kind==K::Academy)?K::Refinery:
             kind==K::Depot?K::Factory:K::None;
    return {needed,tier(kind)>=2?K::Academy:K::None,tier(kind)>=3?K::Lab:K::None};
}
constexpr bool turntable(K k){return k==K::Seeker||k==K::Sentinel||k==K::Carrier||k==K::Academy||k==K::Lab||superweapon(k);}
constexpr int burstSize(K k){return k==K::Barrage?6:k==K::Carrier?4:3;}
constexpr bool rangedSkill(K k){return k==K::Bombard||k==K::Mortar||k==K::Gun||k==K::Bomber||k==K::Cruiser||k==K::Barrage||k==K::Carrier;}
constexpr bool braced(K k){return k==K::Rifle||k==K::Rocket||k==K::Marksman||k==K::Skyguard||k==K::Flak;}
constexpr bool productionSite(K k){return k==K::Barracks||k==K::Factory||k==K::Refinery||k==K::Airfield||k==K::Shipyard;}
enum class Layer { Ground,Sea,Air };
constexpr Layer plane(K k){return flying(k)?Layer::Air:afloat(k)?Layer::Sea:Layer::Ground;}
constexpr float minSkillRange(K k){return k==K::Bombard?10.f:k==K::Hero?2.f:k==K::Mortar?4.f:k==K::Barrage?7.f:k==K::Bomber?0.f:k==K::Cruiser?8.f:6.f;}
constexpr float maxSkillRange(K k){return k==K::Bombard?50.f:k==K::Hero?12.f:k==K::Mortar?20.f:k==K::Barrage?26.f:k==K::Carrier?40.f:k==K::Bomber?13.f:k==K::Cruiser?30.f:21.f;}
constexpr float lowRange(K k){return k==K::Bombard?10.f:k==K::Mortar?4.f:k==K::Barrage||k==K::Carrier?6.f:k==K::Gun?5.f:k==K::Cruiser?4.f:0.f;}
constexpr float cruiseHeight(K k){
    if(k==K::Sentinel||k==K::Mariner)return k==K::Sentinel?6.15f:3.4f;
    return k==K::Gunship?3.65f:k==K::Interceptor?5.5f:k==K::Bomber?5.2f:k==K::Seeker?4.5f:k==K::Lift?4.1f:afloat(k)?-.62f:0.f;
}
constexpr int album(K k){return building(k)?0:ship(k)?2:flying(k)?3:1;}
enum class Armor { Cloth,Light,Heavy,Super,Concrete,Fort,Boat,Hull,Submerged,Air,ArmoredAir,Wall,Count };
enum class Hit { Rifle,Auto,Rocket,Cannon,HE,Flak,Missile,AntiShip,Naval,Torpedo,Depth,ATGM,Bomb,Crush,Precision,Salvo,Drone,Orbital,Mine,Arc,Rail,Ion,None };
constexpr bool friendlyFire(Hit hit){return hit==Hit::HE||hit==Hit::Salvo||hit==Hit::Bomb||hit==Hit::Naval;}
// The reticle and the projectile simulation share these impact shapes.
constexpr float munitionRadius(K k,Hit h){
    switch(h){
        case Hit::HE:return k==K::Bombard?4.65f:2.9f;
        case Hit::Salvo:return 3.5f;
        case Hit::Naval:return 3.31f;
        case Hit::Bomb:return 3.73f;
        case Hit::Drone:return 3.65f;
        case Hit::Depth:return 3.32f;
        default:return 0;
    }
}
inline P salvoOffset(K k,int burst,Faction faction=Faction::Seawall,P forward={1,0},int extra=0){
    if(faction==Faction::Gale){
        // Traverse laterally with rockets and naval guns. Artillery and
        // bombs walk forward through the depth of a column.
        P dir=norm2(forward)>.01f?unit(forward):P{1,0};
        float offset=.5f*(burstSize(k)+extra+1)-burst;
        if(k==K::Barrage||k==K::Cruiser)return P{-dir.z,dir.x}*(offset*(k==K::Barrage?2.17f:3.1f));
        if(k==K::Carrier)return aim(burst*(pi/2.f))*.53f;
        return dir*(offset*(k==K::Bombard?4.35f:k==K::Bomber?3.73f:2.32f));
    }
    float spread=k==K::Barrage?1.32f+.61f*(burst%4):k==K::Carrier?1.85f:k==K::Bomber?1.93f:k==K::Cruiser?1.28f:.77f;
    return aim(burst*2.16f)*spread;
}
inline constexpr int armorCount=int(Armor::Count),damageKinds=int(Hit::None);
inline constexpr const wchar_t* armorNames[]={L"步兵",L"轻甲",L"重甲",L"超重",L"建筑",L"工事",L"轻舰",L"重舰",L"潜航",L"轻空",L"重空",L"围墙"};
inline constexpr const wchar_t* hitNames[]={L"步枪弹",L"机炮弹",L"破甲火箭",L"穿甲炮",L"高爆榴弹",L"近炸弹",L"防空导弹",L"反舰导弹",L"舰炮弹",L"重鱼雷",L"深水炸弹",L"反甲导弹",L"航空炸弹",L"碾压",L"狙击弹",L"集束火箭",L"无人机",L"轨道束",L"磁雷",L"电弧",L"磁轨弹",L"离子束",L"无武器"};
// Zeros also prevent target acquisition. A secondary weapon is selected by target class.
inline constexpr int damageTable[damageKinds][armorCount]={
    {100, 38,  8,  5, 14,  9,  9,  4,  0,  0,  0,  0},
    {135,100, 26, 14, 29, 19, 56, 16,  0,  0,  0,  0},
    { 32,104,138,104, 75, 86,101, 73,  0,  0,  0,102},
    { 27,102,106, 86, 80, 68, 88, 67,  0,  0,  0,108},
    {151, 85, 54, 45,153,140, 82, 52,  0,  0,  0,168},
    {  0,  0,  0,  0,  0,  0,  0,  0,  0,142, 85,  0},
    {  0,  0,  0,  0,  0,  0,  0,  0,  0,107,138,  0},
    {  0,  0,  0,  0,  0,  0,113,122,  0,  0,  0,  0},
    { 85, 90, 80, 67,142,154,107, 82,  0,  0,  0,166},
    {  0,  0,  0,  0,  0,  0, 96,158,  0,  0,  0,  0},
    {  0,  0,  0,  0,  0,  0, 55, 36,185,  0,  0,  0},
    { 32,103,156,116, 41, 56, 95, 52,  0,  0,  0, 76},
    {149,115, 86, 74,175,162,103, 84,  0,  0,  0,156},
    {100,100,100,  0,  0,  0,  0,  0,  0,  0,  0,  0},
    {125, 13,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0},
    {159,107, 68, 52,142,137, 93, 68,  0,  0,  0,154},
    { 91,142,122, 92,143,130,119,110,  0,  0,  0,112},
    {100,100,100, 92,100, 85,100,100,  0,  0,  0,100},
    {  0,115,100, 76,  0,  0,  0,  0,  0,  0,  0,  0},
    { 45,128,142,112, 52, 85,  0,  0,  0,  0,  0, 26},
    { 91,122,119,102, 77, 74, 79, 66,  0,  0,  0,109},
    {125,116, 87, 74, 64, 58, 68, 53,  0,  0,  0, 60}
};
static_assert(std::size(armorNames)==armorCount&&std::size(hitNames)==damageKinds+1);
struct Rule {
    const wchar_t *name,*shortName,*action,*hint,*summary;
    int cost,seconds,hp,power;
    float width,depth,height,speed,sight;
    Armor armor; Hit hit;
    int baseDamage;
    float interval,range;
    K factory;
};
inline constexpr Rule rules[]={
    {L"岸防步兵",L"步兵",L"折叠野战堡",L"F 指定 9 格内可见空地，靠近后施工 2 秒，完工扣 260 并自动进驻。堡垒有 690 耐久与 3 个席位，60 秒后拆除。Shift+F 改为架枪 7 秒，减伤 32%，命中减速。",L"反步兵 · 付费建堡",
     120,3,125,0,.85f,.85f,1.75f,3.65f,12,Armor::Cloth,Hit::Rifle,18,.38f,6.8f,K::Barracks},
    {L"反甲射手",L"反甲",L"锚索火箭",L"驻足 9 秒，射程增加 3 格，伤害提高 25%。火箭命中使载具定身 1.55 秒，移动解除架设。",L"反装甲 · 锁止履带",
     270,5,105,0,.93f,.93f,1.8f,3.2f,13,Armor::Cloth,Hit::Rocket,102,2.35f,9.2f,K::Barracks},
    {L"沙鸥侦察车",L"沙鸥",L"伞降照明弹",L"指定 35 格内的区域，照亮半径 16 格并标记非潜航目标 10 秒。Shift+F 就地侦测 8 秒，视野扩大至 24 格。",L"两栖侦察 · 照明校射",
     480,6,405,0,2.4f,1.55f,1.4f,7.35f,18,Armor::Light,Hit::Auto,27,.32f,7.8f,K::Factory},
    {L"砺石主战坦克",L"砺石",L"切换榴弹炮",L"F 在穿甲主炮与短榴弹炮间切换，切换间隔 1.6 秒。榴弹基础威力 94，射程 7.3，间隔 1.65 秒，半径 2.9，有友伤。副炮模式可碾压轻甲。",L"穿甲主炮 · 短程榴弹",
     870,10,990,0,3.1f,2,1.76f,4.25f,13,Armor::Heavy,Hit::Cannon,126,1.86f,8.5f,K::Factory},
    {L"滚雷自行火炮",L"滚雷",L"密集校射",L"左键指定 6 至 21 格内的地面，连续发射三枚范围榴弹。",L"远程攻坚 · 近身盲区",
     1180,13,515,0,3.2f,1.9f,2.26f,3.38f,14,Armor::Light,Hit::HE,173,3.72f,16.2f,K::Factory},
    {L"岩蟹采矿车",L"矿车",L"展开施工信标",L"F 在平坦陆地或开阔水面展开，延伸 18 格建造范围，保留矿石和原采矿路线。无建造队列，不能维持胜局。再次按 F 收拢。受袭可触发 8 秒缓冲装甲。",L"两栖采矿 · 扩展建造",
     650,8,770,0,3,1.9f,1.94f,4.25f,10,Armor::Light,Hit::None,0,0,0,K::Refinery},
    {L"潮汐基地车",L"基地车",L"展开基地",L"经沙滩下水。在 7 × 6 格完整陆地或海面上展开指挥部，耗时 3 秒。",L"两栖指挥核心 · 可碾压重甲",
     2850,28,3600,0,4.2f,2.65f,2.65f,3.18f,17,Armor::Super,Hit::None,0,0,0,K::Factory},
    {L"海堤指挥部",L"指挥部",L"收起基地",L"收起为基地车，可重新部署。已预制的建筑自动退款。",L"指挥核心 · 建筑预制",
     0,3,3600,18,7,6,5.3f,0,24,Armor::Fort,Hit::None,0,0,0,K::None},
    {L"涡流发电站",L"发电站",L"维修建筑",L"开启或关闭消耗资金的结构维修。",L"为基地供电",
     440,5,1080,40,4,4,3.5f,0,10,Armor::Concrete,Hit::None,0,0,0,K::Base},
    {L"矿石精炼厂",L"精炼厂",L"维修建筑",L"开启或关闭消耗资金的结构维修。",L"指定矿坪 · 附送专属矿车",
     2500,9,1780,-8,5,4,4.05f,0,12,Armor::Concrete,Hit::None,0,0,0,K::Base},
    {L"岸防兵营",L"兵营",L"维修建筑",L"开启或关闭消耗资金的结构维修。",L"训练步兵与阵营英雄",
     500,5,1280,-5,4,4,2.9f,0,11,Armor::Concrete,Hit::None,0,0,0,K::Base},
    {L"装甲重工厂",L"重工厂",L"维修建筑",L"开启或关闭消耗资金的结构维修。",L"生产装甲车辆、火炮和基地车",
     2000,9,2150,-12,6,5,4.1f,0,12,Armor::Concrete,Hit::None,0,0,0,K::Base},
    {L"哨戒炮塔",L"炮塔",L"维修建筑",L"开启或关闭消耗资金的结构维修。",L"近程反步兵 · 依赖供电",
     530,6,940,-6,3,3,3.4f,0,14,Armor::Fort,Hit::Auto,44,.49f,11,K::Base},
    {L"野战维修站",L"维修站",L"维修建筑",L"开启或关闭消耗资金的结构维修。",L"邻近车辆自动维修",
     640,7,1380,-7,4,4,3.45f,0,11,Armor::Concrete,Hit::None,0,0,0,K::Base},
    {L"风墙防空车",L"风墙",L"构筑拦截网",L"驻足 9 秒，射程增加 4 格，射速提升 15%。每隔 2.45 秒可拦截射程内 78% 区域的导弹、火箭弹幕或无人机。",L"防空掩护 · 拦截来弹",
     620,7,560,0,3,1.9f,2.1f,5.05f,15,Armor::Light,Hit::Flak,41,.39f,11,K::Factory},
    {L"飞沫防空艇",L"飞沫",L"近防弹幕",L"7 秒内自动拦截飞经射程 78% 以内的导弹、火箭弹、鱼雷和无人机。拦截间隔 2.45 秒，射速提升 15%。",L"海上护航 · 近防反雷",
     670,7,615,0,3.6f,1.6f,1.55f,7.55f,16,Armor::Boat,Hit::Flak,44,.35f,11.8f,K::Shipyard},
    {L"听潮猎潜舰",L"听潮",L"声呐诱饵",L"清除当前以周围 12 格内为落点的敌方鱼雷。声呐由 15 格扩大至 27 格，持续 8 秒，并标记敌舰。",L"主动猎潜 · 诱骗鱼雷",
     1070,10,920,0,4.6f,1.85f,2.1f,5.7f,16,Armor::Boat,Hit::AntiShip,134,2.1f,13,K::Shipyard},
    {L"断崖巡洋舰",L"断崖",L"舷侧齐射",L"左键指定 8 至 30 格内的地面或水面，连续发射三枚大口径舰炮弹。",L"远程对岸压制，近身怕鱼雷",
     1880,18,1660,0,6.4f,2.25f,2.65f,3.9f,20,Armor::Hull,Hit::Naval,227,3.45f,24,K::Shipyard},
    {L"黑鳍潜艇",L"黑鳍",L"静默航行",L"潜航隐蔽，开火暴露 5 秒。开启后消除暴露，6 秒内提速并停火。仍会被声呐探测。",L"隐蔽猎杀重舰和船厂，惧怕声呐",
     1290,13,740,0,4.9f,1.44f,1.25f,5.15f,15,Armor::Submerged,Hit::Torpedo,241,3.18f,12.8f,K::Shipyard},
    {L"折翼截击机",L"折翼",L"护航截击",L"7 秒内航速提升 55%，射程增加 2 格，射速提升 15%，可拦截飞弹。每隔 2.45 秒可拦截一次，消耗 1 枚导弹，携弹 4 枚，装填 4 秒。",L"固定翼防空 · 弹尽返航",
     895,9,465,0,3.6f,3.1f,1.1f,11.8f,18,Armor::Air,Hit::Missile,195,1.38f,12.5f,K::Airfield},
    {L"火蜂武装直升机",L"火蜂",L"散射诱饵",L"清除当前正飞向 8 格内友军的防空导弹，本机在 7 秒内受到的防空导弹伤害降低 75%。近炸弹不受影响。",L"空中反装甲 · 诱饵掩护",
     1050,11,670,0,3.75f,3.6f,1.65f,7.75f,15,Armor::ArmoredAir,Hit::ATGM,119,1.66f,9.4f,K::Airfield},
    {L"沉云轰炸机",L"沉云",L"集束投放",L"13 格内投下三枚集束炸弹。普攻和集束均耗整舱，投弹后自动返航，在有电的机场装填 6 秒。",L"对地轰炸 · 每轮投弹后返航装填",
     1560,15,755,0,4.2f,5.f,1.25f,8.65f,14,Armor::ArmoredAir,Hit::Bomb,412,5.2f,4.2f,K::Airfield},
    {L"白鹭反潜机",L"白鹭",L"电磁封锁",L"常驻 20 格声呐。开启时封锁 14 格内敌方机械单位、炮塔与超级武器 4 秒，可打断引导。",L"跨海侦察、反潜与短时压制防空",
     980,10,480,0,3.4f,3.95f,1.55f,9.4f,20,Armor::Air,Hit::Depth,139,1.73f,10.5f,K::Airfield},
    {L"潮门船厂",L"船厂",L"维修建筑",L"可在指挥部 42 格内的海面部署，为 10 格内的己方舰船提供维修。",L"水面建造 · 造舰与维修",
     1160,10,1950,-10,7,6,4.6f,0,17,Armor::Hull,Hit::None,0,0,0,K::Base},
    {L"云栈机场",L"机场",L"维修建筑",L"每座 5 个固定翼机位。截击机和轰炸机共用装填跑道，缺电暂停。直升机和运输机不占位。",L"固定翼机位 · 补给与维修",
     1200,11,1840,-13,7,6,4,0,15,Armor::Concrete,Hit::None,0,0,0,K::Base},
    {L"长弓防空塔",L"防空塔",L"维修建筑",L"自动发射防空导弹，优先拦截重型飞机。缺电时停止工作。",L"远程防空，无法攻击地面部队",
     690,7,980,-7,3,3,4,0,19,Armor::Fort,Hit::Missile,152,1.53f,16.5f,K::Base},
    {L"渡礁登陆艇",L"渡礁",L"掩护抢滩",L"舱位 8，步兵占 1，普通车辆占 3，超重车占 6。卸载成功后在登陆区放出持续 5 秒的烟幕，双方地面部队直射承伤减半。",L"海运步兵与战车 · 烟幕",
     690,9,1140,0,5.4f,2.6f,2.1f,5.4f,14,Armor::Boat,Hit::None,0,0,0,K::Shipyard},
    {L"苍鹭运输机",L"苍鹭",L"烟幕机降",L"搭载最多 6 名步兵。卸载成功后投放 5 秒烟幕，作用半径 6.5 格。",L"越障空运 · 烟幕掩护",
     960,11,770,0,4.9f,4.7f,2.1f,8.3f,15,Armor::ArmoredAir,Hit::None,0,0,0,K::Airfield},
    {L"寒鸦狙击手",L"寒鸦",L"指示射击",L"架枪 9 秒，射程与视野增加 5 格，伤害提高 30%，命中标记目标 4 秒。移动解除。",L"远程点杀 · 集火指示",
     520,6,118,0,1.77f,.78f,1.54f,3.85f,18,Armor::Cloth,Hit::Precision,164,2.55f,15,K::Barracks},
    {L"缝合维修车",L"缝合",L"净化抢修",L"每秒修复 7 格内一辆载具 16 点。开启后 8 秒内同时修复最多 3 辆，速率翻倍。每次清除减速、标记并减少 0.75 秒封锁，满血仍生效。",L"两栖抢修 · 缩短封锁",
     780,8,520,0,3.2f,2.f,2.15f,5.21f,13,Armor::Light,Hit::None,0,0,0,K::Factory},
    {L"磐岳超重坦克",L"磐岳",L"列阵护盾",L"驻车 8 秒，自身减伤 43%。为 9 格内其他己方车辆和步兵提供 45% 减伤，移动解除。护盾不能防止碾压。",L"超重装甲 · 机动盾墙",
     2320,21,1880,0,4.5f,2.9f,2.65f,3.05f,16,Armor::Super,Hit::Cannon,137,2.25f,11.8f,K::Factory},
    {L"骤雨火箭车",L"骤雨",L"火箭弹幕",L"指定 7 至 26 格内的区域，连续发射 6 枚散布火箭。攻击有飞行时间。",L"远距离覆盖工事和密集步兵",
     1540,15,470,0,3.95f,2.3f,2.65f,4.2f,16,Armor::Light,Hit::Salvo,165,2.77f,19,K::Factory},
    {L"港湾补给舰",L"港湾",L"全舰损管",L"每秒修复 10 格内另一艘友舰 20 点。开启后 9 秒内同时修复最多 3 艘，速率翻倍。每次清除减速、标记并减少 0.75 秒封锁，满血仍生效。",L"海上维修 · 缩短封锁",
     990,10,825,0,4.7f,1.95f,2.15f,5.64f,16,Armor::Boat,Hit::None,0,0,0,K::Shipyard},
    {L"海嵴无人航母",L"海嵴",L"蜂群中继",L"4 架攻击无人机覆盖 6 至 40 格内目标。突破防空的首架会照亮落点 9 格范围并标记目标 5 秒。甲板近防可在 10 格内拦截反舰导弹、无人机和鱼雷，间隔 3.8 秒。",L"远程无人机 · 抵达后校射",
     2980,26,2040,0,8.2f,3.2f,3.1f,3.45f,21,Armor::Hull,Hit::Drone,278,4.35f,32,K::Shipyard},
    {L"鱼鹰鱼雷机",L"鱼鹰",L"断舵鱼雷",L"7 秒内提速 40%，射速提高 70%，鱼雷命中令目标停火 2.6 秒。",L"掠海反舰 · 封锁舰炮",
     1210,12,565,0,4.4f,4.8f,1.6f,9.95f,17,Armor::Air,Hit::Torpedo,217,2.85f,11.5f,K::Airfield},
    {L"长明预警机",L"长明",L"远程扫描",L"选择全图任意位置，揭开 25 格内迷雾 10 秒，标记非潜航目标。可用于校射。",L"远程侦察与标记，无自卫武器",
     1240,13,590,0,4.4f,5.2f,2.15f,8.55f,30,Armor::Air,Hit::None,0,0,0,K::Airfield},
    {L"远望研究所",L"研究所",L"维修建筑",L"需要精炼厂。部署完成后开放二级科技和深蓝实验室。",L"二级科技 · 解锁支援、侦察与火炮",
     2500,55,1480,-10,5,5,4.3f,0,15,Armor::Concrete,Hit::None,0,0,0,K::Base},
    {L"深蓝实验室",L"实验室",L"维修建筑",L"保有研究所并完成实验室，解锁英雄、磁暴兵、重型装备、航母、轰炸机与超级武器。",L"三级科技 · 解锁重型装备和超级武器",
     3200,65,1740,-16,6,5,5.4f,0,16,Armor::Concrete,Hit::None,0,0,0,K::Base},
    {L"天穹轨道炮",L"天穹炮",L"穹顶聚焦",L"充能 150 秒，引导 6 秒。打击半径 16 格，中心基础伤害 2100。范围内友军步兵与车辆获得 5 秒护盾，减伤 45%。",L"全图打击 · 掩护突破",
     4200,32,2000,-40,7,7,6.15f,0,19,Armor::Fort,Hit::None,0,0,0,K::Base},
    {L"静海脉冲塔",L"脉冲塔",L"静海复位",L"充能 100 秒，引导 4 秒。清除 24 格内友军封锁、减速与定身，封锁敌方机械和建筑 14 秒。",L"全图干扰 · 解除友军封锁",
     2950,25,1580,-28,6,6,6,0,18,Armor::Fort,Hit::None,0,0,0,K::Base},
    {L"白芷医疗兵",L"白芷",L"战地急救",L"右键跟随友军步兵。自动为 6 格内一人每秒治疗 10。急救为范围内步兵恢复 35 并解除减速。",L"随队治疗 · 为受压步兵解围",
     250,4,112,0,1.36f,.84f,1.73f,3.95f,13,Armor::Cloth,Hit::None,0,0,0,K::Barracks},
    {L"桥钉工程师",L"桥钉",L"接管或抢修",L"可游泳。靠近后 4 秒接管中立或敌方设施，或用 2 秒修复己方建筑 35% 耐久并清除电磁封锁。成功后消耗工程师。",L"两栖 · 占领设施 · 抢修与排雷",
     490,6,100,0,1.39f,.84f,1.75f,3.8f,13,Armor::Cloth,Hit::None,0,0,0,K::Barracks},
    {L"隼眼防空兵",L"隼眼",L"双联近防",L"架枪 8 秒，射程增加 4 格，发射双枚导弹。每 2.45 秒可拦截附近飞弹或无人机，移动解除。",L"步兵防空 · 拦截飞弹",
     300,5,115,0,1.55f,1.05f,2.11f,3.42f,16,Armor::Cloth,Hit::Missile,86,2.05f,11.5f,K::Barracks},
    {L"伏砂布雷兵",L"伏砂",L"埋设磁雷",L"原地埋雷，2 秒后引信就绪。载具触发威力 460、半径 3.75 格的爆炸并减速 4 秒。激活后也能拦截 5.5 格内首枚敌方反甲导弹，拦截后消耗。上限 12 枚。",L"反碾压伏击 · 探雷与近战火力",
     350,5,135,0,1.42f,.86f,1.75f,3.85f,14,Armor::Cloth,Hit::Auto,17,.45f,6.1f,K::Barracks},
    {L"山雀迫击炮兵",L"山雀",L"泡沫烟幕",L"指定 4 至 20 格内的位置。施放瞬间扑灭范围内已点燃的火源。烟幕持续 12 秒，6.5 格内双方步兵和车辆受到的直射伤害减半。",L"曲射压制步兵和建筑 · 近身有盲区",
     460,6,105,0,1.35f,.99f,1.74f,3.08f,15,Armor::Cloth,Hit::HE,87,3.18f,15.5f,K::Barracks},
    {L"霆卫磁暴兵",L"霆卫",L"过载脉冲",L"电弧可跳向附近另外两辆敌车。过载使 7 格内敌方车辆与防御塔停火 4 秒，仍要避开碾压。",L"近距连锁反甲 · 电磁压制",
     660,8,175,0,1.62f,1.04f,1.9f,3.68f,14,Armor::Cloth,Hit::Arc,108,1.52f,7.7f,K::Barracks},
    {L"镇澜 · 守堤者",L"镇澜",L"震荡壁垒",L"7 格内友军步兵与车辆获得 6 秒减伤 45%。冲击波对敌方地面目标造成 245 基础伤害，减速 3 秒。",L"唯一英雄 · 双联磁轨炮与群体护盾",
     2200,20,1080,0,1.72f,1.51f,2.2f,4.36f,17,Armor::Cloth,Hit::Rail,128,1.39f,11.25f,K::Barracks},
    {L"锁潮围墙",L"围墙",L"维修围墙",L"预制后左键拖动连建，每段 50。阻挡地面和水面通行，免疫步枪、机炮与狙击弹。",L"封路 · 可被炮弹轰开",
     50,1,510,0,2,2,1.8f,0,3,Armor::Wall,Hit::None,0,0,0,K::Base},
    {L"潮门双联炮台",L"双联炮台",L"维修炮台",L"双联穿甲炮同时发射，封锁 17 格内的陆海目标。耗电 18，缺电停火。",L"双管反装甲 · 水陆部署",
     1380,12,1840,-18,4,4,4.3f,0,20,Armor::Fort,Hit::Cannon,142,1.74f,17,K::Base},
    {L"定海磁轨要塞",L"磁轨要塞",L"维修要塞",L"重型磁轨炮覆盖 26 格，适合封锁长通道。耗电 38，缺电停火，需防空掩护。",L"远程重炮 · 水陆部署",
     2790,21,2920,-38,5,5,5.7f,0,28,Armor::Fort,Hit::Rail,438,2.08f,26,K::Base},
    {L"裂陆攻城炮",L"裂陆",L"破城齐射",L"指定 10 至 50 格内的区域，打出三轮高爆弹。装甲薄弱，近身无法开火。爆炸会误伤友军。",L"远程攻城 · 近身盲区",
     2090,19,325,0,4.9f,2.65f,3.2f,2.86f,15,Armor::Light,Hit::HE,315,5.65f,46,K::Factory}
};
static_assert(std::size(rules)==kinds);
// The two forces share order, armour and footprint semantics. Each roster entry
// has its own model, health budget, weapon output and movement speed. Prices,
// power and populations match. The production clock is roster-specific.
struct Chassis { const wchar_t *name,*shortName; int hp,damage; float speed; };
inline constexpr Chassis galeChassis[]={
    {L"逐风轻步兵",L"逐风",97,23,4.53f},
    {L"穿岩反甲兵",L"穿岩",82,124,4.06f},
    {L"旋尾侦察车",L"旋尾",312,32,9.15f},
    {L"飞镰突击坦克",L"飞镰",799,158,5.46f},
    {L"鸣沙自行火炮",L"鸣沙",395,193,4.26f},
    {L"寻脉采矿车",L"矿车",650,0,4.62f},
    {L"行云基地车",L"基地车",3150,0,3.93f},
    {L"天铎指挥部",L"指挥部",3150,0,0},
    {L"风轮发电站",L"发电站",976,0,0},
    {L"熔芯精炼厂",L"精炼厂",1630,0,0},
    {L"飞羽兵营",L"兵营",1150,0,0},
    {L"风炉重工厂",L"重工厂",1930,0,0},
    {L"疾矢炮塔",L"炮塔",790,52,0},
    {L"蜂巢维修站",L"维修站",1240,0,0},
    {L"破空防空车",L"破空",438,49,6.41f},
    {L"掠波防空艇",L"掠波",514,55,9.28f},
    {L"回声猎潜舰",L"回声",757,164,7.08f},
    {L"霜锋巡洋舰",L"霜锋",1330,273,4.91f},
    {L"幽梭潜艇",L"幽梭",581,289,6.56f},
    {L"雨燕截击机",L"雨燕",383,252,14.42f},
    {L"蜻蜓攻击机",L"蜻蜓",516,144,9.81f},
    {L"夜枭轰炸机",L"夜枭",595,501,10.85f},
    {L"巡风反潜机",L"巡风",375,169,11.48f},
    {L"凌波船厂",L"船厂",1755,0,0},
    {L"天轨机场",L"机场",1655,0,0},
    {L"落星防空塔",L"防空塔",828,184,0},
    {L"白浪登陆艇",L"白浪",889,0,6.83f},
    {L"云帆运输机",L"云帆",605,0,10.37f},
    {L"暮羽狙击手",L"暮羽",93,198,4.87f},
    {L"萤石维修车",L"萤石",408,0,6.45f},
    {L"裂穹双炮坦克",L"裂穹",1510,170,3.97f},
    {L"繁星火箭车",L"繁星",394,224,5.29f},
    {L"流泉补给舰",L"流泉",648,0,6.95f},
    {L"风隼无人航母",L"风隼",1620,335,4.42f},
    {L"矛隼鱼雷机",L"矛隼",444,264,12.31f},
    {L"星环预警机",L"星环",468,0,10.78f},
    {L"观星研究所",L"研究所",1320,0,0},
    {L"凌云实验室",L"实验室",1550,0,0},
    {L"天火分弹井",L"天火井",1770,0,0},
    {L"风眼脉冲塔",L"脉冲塔",1410,0,0},
    {L"青露医疗兵",L"青露",90,0,5.05f},
    {L"锁羽工程师",L"锁羽",81,0,4.85f},
    {L"长翎防空兵",L"长翎",91,104,4.25f},
    {L"星砂突击兵",L"星砂",107,21,4.91f},
    {L"短翅迫击炮兵",L"短翅",91,105,3.91f},
    {L"惊蛰磁暴兵",L"惊蛰",139,132,4.54f},
    {L"流萤 · 逐光者",L"流萤",710,128,6.65f},
    {L"折翼围墙",L"围墙",448,0,0},
    {L"双隼联装炮台",L"联装炮台",1580,172,0},
    {L"天钺磁轨要塞",L"磁轨要塞",2530,530,0},
    {L"远岚攻城炮",L"远岚",265,406,3.63f}
};
static_assert(std::size(galeChassis)==kinds);
inline constexpr auto galeRules=[]{
    auto r=std::to_array(rules);
    for(int i=0;i<kinds;i++){
        const auto& v=galeChassis[i];
        r[i].name=v.name;r[i].shortName=v.shortName;
        r[i].hp=v.hp;r[i].baseDamage=v.damage;r[i].speed=v.speed;
    }
    // Gale opens with faster assembly lines and deliberate first-strike
    // pressure. There is no timer-based stat change later in the match.
    r[ix(K::Rifle)].interval=.373f;
    r[ix(K::Rocket)].interval=2.21f;
    r[ix(K::Scout)].interval=.30f;
    r[ix(K::Tank)].interval=1.74f;
    r[ix(K::Flak)].interval=.37f;
    r[ix(K::Tank)].seconds=9;
    r[ix(K::Scout)].seconds=5;
    r[ix(K::Rocket)].seconds=4;
    r[ix(K::Frigate)].interval=1.94f;
    r[ix(K::Cutter)].interval=.31f;
    r[ix(K::Interceptor)].interval=1.26f;
    r[ix(K::Gun)].interval=3.46f;
    r[ix(K::Marksman)].interval=2.32f;
    r[ix(K::Mortar)].interval=2.92f;
    auto& agent=r[ix(K::Hero)];
    agent.hit=Hit::Ion;agent.interval=.59f;agent.range=9.6f;agent.sight=19.f;
    r[ix(K::Rifle)].action=L"抢攻号令";
    r[ix(K::Rifle)].hint=L"7 秒内射速提高 83%，移速提高 28%，边走边打，承伤增加 36%。";
    r[ix(K::Rifle)].summary=L"疾行压制 · 易受集火";
    r[ix(K::Rocket)].action=L"裂甲战斗部";
    r[ix(K::Rocket)].hint=L"9 秒内射程增加 3 格，移速增加 28%，承伤增加 36%。火箭直接伤害提高 6%，并引发威力 44、半径 2.5 的二次爆炸，有友伤。";
    r[ix(K::Rocket)].summary=L"机动破甲 · 爆炸溅射";
    r[ix(K::Scout)].action=L"突入标记";
    r[ix(K::Scout)].hint=L"8 秒内提速 35%，扩大视野至 24 格，并标记周围 16 格内敌军 8 秒，标记目标承伤增加 20%。";
    r[ix(K::Scout)].summary=L"两栖穿插 · 集火标记";
    r[ix(K::Tank)].action=L"切换破甲导弹";
    r[ix(K::Tank)].hint=L"穿甲主炮与反甲导弹切换间隔 1.6 秒。导弹基础威力 184，射程 10.8，间隔 2.52 秒。副武器可碾压轻甲，导弹可被拦截。";
    r[ix(K::Tank)].summary=L"侧击猎杀 · 可换装导弹";
    r[ix(K::Gun)].action=L"递进炮击";
    r[ix(K::Gun)].hint=L"指定 6 至 21 格内的区域。沿射击方向逐枚向前轰击，3 枚榴弹落点相距 2.32 格，有友伤。";
    r[ix(K::Gun)].summary=L"纵向齐射 · 迎击纵队";
    r[ix(K::Flak)].action=L"撕空超频";
    r[ix(K::Flak)].hint=L"9 秒内射程增加 4 格，射速提高 72%，承伤增加 36%。可移动射击。";
    r[ix(K::Flak)].summary=L"机动防空 · 暴露装甲";
    r[ix(K::Cutter)].action=L"破浪突袭";
    r[ix(K::Cutter)].hint=L"7 秒内提速 60%，射速提高 72%，承伤增加 18%。";
    r[ix(K::Cutter)].summary=L"高速突防 · 追击飞机";
    r[ix(K::Frigate)].action=L"爆雷围猎";
    r[ix(K::Frigate)].hint=L"主动声呐持续 8 秒并标记 27 格内敌舰。舰旁环形释放 6 枚威力 119 的深弹，同时本舰被标记 7 秒。声呐开启时发射反舰导弹会先释放一枚不造成伤害的诱饵弹。";
    r[ix(K::Frigate)].summary=L"环形深弹 · 自身暴露";
    r[ix(K::Cruiser)].action=L"横切舰炮";
    r[ix(K::Cruiser)].hint=L"对 8 至 30 格内的落点横向扫射，3 发舰炮弹相距 3.1 格，有友伤。";
    r[ix(K::Cruiser)].summary=L"横向齐射 · 切断岸线";
    r[ix(K::Sub)].action=L"双雷强袭";
    r[ix(K::Sub)].hint=L"对射程外延 3 格内的高价值可见水面目标连射 2 枚鱼雷，需畅通水道。每枚为基础威力的 81%，暴露 9 秒，重新装填 4.7 秒。";
    r[ix(K::Sub)].summary=L"双雷伏击 · 开火暴露";
    r[ix(K::Interceptor)].action=L"决死俯冲";
    r[ix(K::Interceptor)].hint=L"每次满弹出击首发导弹附带一枚无伤害诱饵。F 选定 42 格内的可见陆地或水面敌人，有弹才可发动。撞击牺牲战机，威力 510 加每枚余弹 58，半径 4.9，有友伤。X 可中止。";
    r[ix(K::Interceptor)].summary=L"固定翼制空 · 可牺牲撞击";
    r[ix(K::Gunship)].action=L"猎杀航线";
    r[ix(K::Gunship)].hint=L"7 秒内射速增加 70%，承伤增加 36%，可移动射击。直升机不占机位。";
    r[ix(K::Gunship)].summary=L"反甲突击 · 易受防空集火";
    r[ix(K::Bomber)].action=L"贯穿轰炸";
    r[ix(K::Bomber)].hint=L"向 13 格内的地点投放 3 枚炸弹，沿航向纵深分布，落点相距 3.73 格。消耗整舱并自动返航，有友伤。";
    r[ix(K::Bomber)].summary=L"纵深轰炸 · 投弹后返航";
    r[ix(K::Seeker)].action=L"同频暴露";
    r[ix(K::Seeker)].hint=L"封锁 16 格内敌方载具、舰艇、飞机、炮塔 2.5 秒，标记并暴露潜艇 8 秒。自身被标记 6 秒。";
    r[ix(K::Seeker)].summary=L"双向标记 · 撕开防空网";
    r[ix(K::Lander)].action=L"破滩突击";
    r[ix(K::Lander)].hint=L"8 格舱位，步兵占 1，普通车辆占 3，超重车占 6。成功卸载后部队获得 5 秒突击效果，移速增加 28%，射速增加 32%，承伤增加 36%。";
    r[ix(K::Lander)].summary=L"海运突击 · 上岸后强攻";
    r[ix(K::Lift)].action=L"尖刀空降";
    r[ix(K::Lift)].hint=L"最多搭载 6 名步兵。卸载后部队获得 5 秒突击效果，移速增加 28%，射速增加 32%，承伤增加 36%。";
    r[ix(K::Lift)].summary=L"空投强攻 · 补给线突袭";
    r[ix(K::Marksman)].action=L"连环猎杀";
    r[ix(K::Marksman)].hint=L"9 秒内射程与视野增加 5 格。击杀目标后剩余装填时间缩短至最多 1.1 秒。";
    r[ix(K::Marksman)].summary=L"连杀狙击 · 收割残兵";
    r[ix(K::Mechanic)].action=L"拆甲换火力";
    r[ix(K::Mechanic)].hint=L"8 秒内同时抢修最多 3 辆伤车，并消耗自身耐久做额外修复、缩短受修单位装填。低于 25% 时停止强化，保留至少 20% 耐久。";
    r[ix(K::Mechanic)].summary=L"两栖支援 · 牺牲装甲抢修";
    r[ix(K::Siege)].action=L"双炮过载";
    r[ix(K::Siege)].hint=L"8 秒内射速提升 50%，移速提高 25%，承伤增加 30%。可边走边射，碾压等级 3。";
    r[ix(K::Siege)].summary=L"双炮超频 · 高风险突进";
    r[ix(K::Barrage)].action=L"割裂弹幕";
    r[ix(K::Barrage)].hint=L"指定 7 至 26 格内落点，横向排布 6 枚火箭，间距 2.17 格。有友伤。";
    r[ix(K::Barrage)].summary=L"横向压制 · 切割阵线";
    r[ix(K::Tender)].action=L"拆舰抢修";
    r[ix(K::Tender)].hint=L"9 秒内同时抢修最多 3 艘受损舰艇，消耗舰体追加修复并缩短受修舰装填。低于 25% 停止强化，保留至少 20% 耐久。";
    r[ix(K::Tender)].summary=L"牺牲舰体 · 舰队强攻";
    r[ix(K::Carrier)].action=L"蜂群贯顶";
    r[ix(K::Carrier)].hint=L"4 架无人机集中攻击 6 至 40 格内的落点，距中心约 0.53 格。防空武器可拦截无人机。";
    r[ix(K::Carrier)].summary=L"集中突防 · 点杀建筑";
    r[ix(K::Mariner)].action=L"贴海强投";
    r[ix(K::Mariner)].hint=L"7 秒内速度提高 40%，射速增加 70%，承伤增加 36%。";
    r[ix(K::Mariner)].summary=L"高风险反舰 · 低空突入";
    r[ix(K::Sentinel)].action=L"追迹雷达";
    r[ix(K::Sentinel)].hint=L"扫描半径 25 格，持续 10 秒。跟随离指定点最近的非隐形敌方机动目标，预警机同时被标记，遭电磁封锁或击毁会中止追踪。";
    r[ix(K::Sentinel)].summary=L"移动侦察 · 暴露自身";
    r[ix(K::Orbital)].action=L"天火星落";
    r[ix(K::Orbital)].hint=L"充能 150 秒，引导 6 秒。中心威力 2270、半径 7.6。随后 0.25 至 0.95 秒内 6 枚分弹沿半径 8.8 的圆周落下，各威力 840、半径 7.2。建筑按最近落点结算。";
    r[ix(K::Orbital)].summary=L"中心贯穿 · 分弹封路";
    r[ix(K::Pulse)].action=L"风眼狂潮";
    r[ix(K::Pulse)].hint=L"充能 100 秒，引导 4 秒。24 格内敌军机械和建筑封锁 9 秒。范围内己方作战部队突击 9 秒，提速 28%，射速增加 32%，承伤增加 36%。";
    r[ix(K::Pulse)].summary=L"范围封锁 · 友军强攻";
    r[ix(K::Medic)].action=L"突击针剂";
    r[ix(K::Medic)].hint=L"为 6 格内其他己方步兵恢复 16 点并解除减速。突击持续 6 秒，移速增加 28%，射速增加 32%，承伤增加 36%。";
    r[ix(K::Medic)].summary=L"疾行支援 · 带伤突击";
    r[ix(K::Engineer)].action=L"窃取情报";
    r[ix(K::Engineer)].hint=L"可游泳。用 4 秒接管敌方或中立设施，或用 2 秒恢复己方建筑 35% 耐久。夺取敌方建筑还能扫描 16 格范围 7 秒。";
    r[ix(K::Engineer)].summary=L"两栖 · 接管后共享情报";
    r[ix(K::Skyguard)].action=L"追空急行";
    r[ix(K::Skyguard)].hint=L"8 秒内射程增加 4 格，双弹齐发，可在移动中射击，移速增加 28%，承伤增加 36%。";
    r[ix(K::Skyguard)].summary=L"随队防空 · 机动双射";
    r[ix(K::Sapper)].action=L"殉爆冲锋";
    r[ix(K::Sapper)].hint=L"锁定 24 格内可见陆地敌军，移速变为 2.12 倍。接触或被碾压时爆炸，威力 420，半径 3.8，友伤减半。X 中止冲锋，其他攻击致死不会引爆。";
    r[ix(K::Sapper)].summary=L"反碾压 · 近身自爆";
    r[ix(K::Mortar)].action=L"焚道弹";
    r[ix(K::Mortar)].hint=L"指定 4 至 20 格内地点，半径 4.25 格燃烧 6.4 秒，约每 0.85 秒造成 36 基础榴弹伤害，有友伤。";
    r[ix(K::Mortar)].summary=L"燃烧封路 · 持续友伤";
    r[ix(K::Warden)].action=L"血祭电弧";
    r[ix(K::Warden)].hint=L"消耗最大生命的 24%（至少保留 1 点），打击 7 格内敌方车辆与炮塔，电弧威力 164，封锁 1.7 秒。";
    r[ix(K::Warden)].summary=L"自损放电 · 群体反甲";
    r[ix(K::Hero)].action=L"折光突袭";
    r[ix(K::Hero)].hint=L"选择 2 至 12 格内可见空地。闪至落点，沿途 2 格内切断护盾与列阵，造成 360 基础伤害并标记 5 秒。未被切中的护盾源仍可恢复覆盖。";
    r[ix(K::Hero)].summary=L"唯一英雄 · 离子步枪与突袭";
    r[ix(K::Bombard)].action=L"纵深破城";
    r[ix(K::Bombard)].hint=L"指定 10 至 50 格内的区域。3 发重型榴弹沿瞄准方向推进，每发间隔 4.35 格，落点半径 4.65，有友伤。";
    r[ix(K::Bombard)].summary=L"逐段炮击 · 攻城破墙";
    r[ix(K::Academy)].hint=L"需要精炼厂。部署完成后开放二级科技和凌云实验室。";
    return r;
}();
// Map objectives have rule data but never appear as purchasable equipment.
inline constexpr Rule fortRule{L"折叠野战堡",L"野战堡",L"撤出驻军",L"倒计时结束前为驻军提供掩护。到期后自动撤离。",L"可容纳步兵的临时掩体",
    0,0,690,0,4.4f,3.6f,2.55f,0,15,Armor::Fort,Hit::None,0,0,0,K::None};
inline constexpr Rule stationRule{L"补给站",L"补给站",L"工程师接管",L"首次占领获得 500，之后每 5 秒获得 30。海上站可缓慢维修附近舰艇。摧毁后永久消失。",L"工程师占领 · 可被摧毁",
    0,0,1450,0,5,5,4.2f,0,14,Armor::Hull,Hit::None,0,0,0,K::None};
inline constexpr Rule landSupplyRule=[](){
    auto r=stationRule;r.armor=Armor::Concrete;return r;
}();
inline constexpr Rule houseRule{L"中立建筑",L"驻军楼",L"撤出驻军",L"步兵右键驻扎，最多 6 人，射程增加 3 格。选中后按 F 撤出。",L"驻军射击 · 可被摧毁",
    0,0,1580,0,6,5,4.6f,0,18,Armor::Concrete,Hit::None,0,0,0,K::None};
inline constexpr Rule hospitalRule{L"中立医院",L"医院",L"工程师接管",L"占领期间为全图己方步兵缓慢恢复生命。",L"全图步兵医疗",
     0,0,1450,0,5,5,3.15f,0,14,Armor::Concrete,Hit::None,0,0,0,K::None};
inline constexpr Rule workshopRule{L"中立汽修厂",L"汽修厂",L"工程师接管",L"占领期间为全图己方车辆缓慢恢复生命。",L"全图车辆维修",
     0,0,1450,0,5,5,3.92f,0,14,Armor::Concrete,Hit::None,0,0,0,K::None};
constexpr const Rule& rule(K k,Faction force=Faction::Seawall){
    return k==K::Station?stationRule:k==K::House?houseRule:force==Faction::Gale?galeRules[ix(k)]:rules[ix(k)];
}
// Minimum whole-credit totals. Exactly twice the unit's price is still unranked.
constexpr int rankThreshold(int cost,int rank){
    return rank==1?2*cost+1:rank==2?(7*cost+1)/2:rank==3?5*cost:0;
}
constexpr bool wingHero(K k,Faction f){return k==K::Hero&&f==Faction::Gale;}
constexpr bool aimsAtPoint(K k,Faction f){return rangedSkill(k)||wingHero(k,f);}
constexpr bool twinGun(K k,Faction f){return k==K::Siege||k==K::Bastion||(k==K::Hero&&f==Faction::Seawall);}
constexpr float heroRadius=7.f,dashWidth=2.f,rearmSeconds=6.f;
constexpr float serviceTime(K k){return k==K::Interceptor?4.f:rearmSeconds;}
constexpr int heroShock=245,heroSlash=360;
constexpr float padHeight(Faction f){return f==Faction::Gale?.51f:.54f;}
constexpr Hit weaponFor(K k,Armor target,Faction f=Faction::Seawall){
    if(k==K::Frigate&&target==Armor::Submerged)return Hit::Depth;
    if(k==K::Flak&&target==Armor::Cloth)return Hit::Auto;
    if(k==K::Cutter&&target!=Armor::Air&&target!=Armor::ArmoredAir)return Hit::Auto;
    return rule(k,f).hit;
}
constexpr bool targets(K k,K target,Faction f=Faction::Seawall){
    auto armor=rule(target).armor;
    auto h=weaponFor(k,armor,f);
    return h!=Hit::None&&damageTable[int(h)][int(armor)]>0;
}
constexpr Hit groundWeapon(K k,Faction f=Faction::Seawall){
    auto h=weaponFor(k,Armor::Cloth,f);
    return h!=Hit::None&&h!=Hit::Arc&&(damageTable[int(h)][int(Armor::Cloth)]||damageTable[int(h)][int(Armor::Concrete)])?h:Hit::None;
}
constexpr int rawDamage(K k,Hit h,Faction f=Faction::Seawall){
    if(h==Hit::Auto&&(k==K::Flak||k==K::Cutter))return f==Faction::Gale?30:25;
    return rule(k,f).baseDamage;
}
inline int baseHit(Hit h,Armor a,int raw,float factor=1.f){
    if(h==Hit::None)return 0;
    return int(std::round(float(raw*damageTable[int(h)][int(a)])*.01f*factor));
}
// Two independent rules. Each entity must always have level < its OWN crushable value.
// For an encounter the mover must reach the OTHER entity's threshold.
struct CrushProfile {int level;int crushable;};
inline constexpr CrushProfile crushProfiles[]={
    {0,1},{0,1},{0,2},{1,3},{0,2},{1,2},{3,4},
    {0,99},{0,99},{0,99},{0,99},{0,99},{0,99},{0,99},
    {1,2},{0,99},{0,99},{0,99},{0,99},{0,99},{0,99},{0,99},{0,99},{0,99},{0,99},{0,99},{0,99},{0,99},
    {0,1},{0,2},{3,4},{0,2},{0,99},{0,99},{0,99},{0,99},{0,99},{0,99},{0,99},{0,99},
    {0,1},{0,1},{0,1},{0,1},{0,1},{0,1},{0,4},{0,99},{0,99},{0,99},{0,2}
};
static_assert(std::size(crushProfiles)==kinds);
constexpr int crushThreshold(K k){return civic(k)?99:crushProfiles[ix(k)].crushable;}
constexpr int crushLevelFor(K k,bool active){
    return civic(k)?0:crushProfiles[ix(k)].level+(k==K::Tank&&active?1:0);
}
constexpr bool validCrushProfiles(){
    for(int i=0;i<kinds;i++)for(bool active:{false,true}){
        K k=K(i);
        if(!(crushLevelFor(k,active)<crushThreshold(k)))return false;
    }
    return true;
}
static_assert(validCrushProfiles(),"A unit cannot meet its own crush threshold, even while using an ability.");
constexpr bool crushAllowed(int attackerLevel,int defenderThreshold){return attackerLevel>=defenderThreshold;}
inline float collider(K k){
    if(k==K::Hero)return .72f;
    if(k==K::Carrier)return 2.99f;
    if(k==K::Siege||k==K::Bombard)return 1.55f;
    if(k==K::Barrage)return 1.25f;
    if(k==K::Sentinel||k==K::Mariner)return 1.85f;
    if(transport(k))return k==K::Lander?2.04f:1.93f;
    if(ship(k))return k==K::Cruiser?2.25f:k==K::Cutter?1.4f:1.72f;
    if(flying(k))return k==K::Bomber?1.88f:1.45f;
    return infantry(k)?.47f:k==K::MCV?1.38f:k==K::Tank||k==K::Gun?1.08f:.94f;
}
inline constexpr int maxUnits=100;
inline constexpr float buildRadius=27.f,extensionRadius=18.f,dockRadius=44.f;
constexpr float siteGap(K a,K b){
    if(a==K::Wall||b==K::Wall)return 0;
    if(tower(a)||tower(b))return 2.35f;
    return command(a)||command(b)||superweapon(a)||superweapon(b)?3.45f:3.15f;
}
constexpr float constructionRadius(K source,bool water=false){
    if(source==K::Base)return water?dockRadius:buildRadius;
    return building(source)&&!civic(source)&&source!=K::Wall&&(water||!afloat(source))?extensionRadius:0.f;
}
inline constexpr float aidRadius=serviceRange(K::Medic),mineRadius=3.75f,mineScreenRadius=5.5f,smokeRadius=6.5f,overloadRadius=7.f;
inline constexpr int mineLimit=12;
constexpr bool smokeProtects(Hit h){
    return h==Hit::Rifle||h==Hit::Auto||h==Hit::Precision||h==Hit::Cannon||h==Hit::ATGM||h==Hit::Rocket;
}
inline constexpr float timeStep=1.f/20;
inline constexpr float skillSeconds[]={7,9,8,6,1.5f,8,3,0,0,0,0,0,0,0,9,7,8,1.7f,6,7,7,1.5f,4,0,0,0,0,0,9,8,8,2,9,2,7,10,0,0,0,0,1.f,0,8,1.f,1.f,1.f,1.f,0,0,0,2.f};
inline constexpr float cooldowns[]={16,19,24,18,23,21,0,0,0,0,0,0,0,0,18,20,21,28,19,18,20,28,25,0,0,0,3,3,18,24,23,27,24,30,19,32,0,0,150,100,22,0,19,18,26,22,26,0,0,0,32};
constexpr float cooldownFor(K k,Faction f){
    if(k==K::Tank)return 1.6f;
    if(f==Faction::Gale&&(k==K::Interceptor||k==K::Sapper))return 0;
    if(f==Faction::Seawall&&k==K::Rifle)return 28;
    if(f==Faction::Gale&&k==K::Rifle)return 17;
    return wingHero(k,f)?18.f:cooldowns[ix(k)];
}
static_assert(std::size(skillSeconds)==kinds&&std::size(cooldowns)==kinds);
inline constexpr K projects[]={K::Plant,K::Refinery,K::Barracks,K::Factory,K::Depot,K::Shipyard,K::Airfield,K::Academy,K::Lab};
inline constexpr K defenses[]={K::Wall,K::Turret,K::Sam,K::Bastion,K::Citadel,K::Orbital,K::Pulse};
inline constexpr K platoon[]={K::Rifle,K::Rocket,K::Medic,K::Engineer,K::Skyguard,K::Marksman,K::Sapper,K::Mortar,K::Warden};
inline constexpr auto barracksRoster=[]{
    std::array<K,std::size(platoon)+1> roster{};
    std::copy_n(platoon,std::size(platoon),roster.begin());roster.back()=K::Hero;return roster;
}();
inline constexpr K motorPool[]={K::Scout,K::Tank,K::Flak,K::Hauler,K::MCV,K::Gun,K::Mechanic,K::Siege,K::Barrage,K::Bombard};
inline constexpr K recruits[]={K::Rifle,K::Rocket,K::Scout,K::Tank,K::Gun,K::Flak,K::Hauler,K::MCV,K::Marksman,K::Mechanic,K::Siege,K::Barrage,
    K::Medic,K::Engineer,K::Skyguard,K::Sapper,K::Mortar,K::Warden,K::Hero,K::Bombard};
static_assert(std::size(recruits)==std::size(barracksRoster)+std::size(motorPool));
inline constexpr K fleet[]={K::Cutter,K::Frigate,K::Cruiser,K::Sub,K::Lander,K::Tender,K::Carrier};
inline constexpr K squadron[]={K::Interceptor,K::Gunship,K::Bomber,K::Seeker,K::Lift,K::Mariner,K::Sentinel};
inline constexpr K facilities[]={K::Base,K::Plant,K::Refinery,K::Barracks,K::Factory,K::Turret,K::Depot,K::Shipyard,K::Airfield,K::Sam,K::Academy,K::Lab,K::Orbital,K::Pulse,K::Wall,K::Bastion,K::Citadel};
inline std::span<const K> catalogue(int category,bool archive=false){
    if(category==1)return recruits;
    if(category==2)return fleet;
    if(category==3)return squadron;
    if(category==4)return defenses;
    if(archive)return facilities;
    return projects;
}
}
