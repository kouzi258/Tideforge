#pragma once
#include "rules.hpp"
namespace forge {
// A role attached by a mission script to a particular instance. Not a roster
// index: production, saves, replays and the arena keep their original K values.
// Side determines IFF and sight. A detachment owns its orders and budget.
// In every ordinary match both seats consist solely of their Main detachment.
enum class Detachment : unsigned char { Main, South, White, Occupation };
enum class Special : unsigned char { None, Courier, Drum, Customs, Warehouse, Terminal, Descending };
inline constexpr float fuelRadius=6.5f;
inline constexpr int fuelDamage=475;
inline float fuelFalloff(float gap){return gap>fuelRadius?0.f:1-.81f*gap/fuelRadius;}
inline constexpr Rule courierRule{
    L"海燕快速运输机",L"海燕",L"航线空投",L"高速掠过投放区，分批空投 6 人。击落飞机会消灭尚未跳伞的乘员。",L"高速空运 · 可被防空武器击落",
    0,0,275,0,7.2f,8.2f,2.25f,14,16,Armor::Air,Hit::None,0,0,0,K::None};
inline constexpr Rule drumRule{
    L"燃油桶",L"油桶",L"",L"右键点射引爆。爆炸波及 6.5 格内的地面目标，伤及友军并引燃附近油桶。",L"易爆 · 波及双方地面部队",
    0,0,48,0,1.48f,1.48f,1.82f,0,0,Armor::Light,Hit::None,0,0,0,K::None};
inline constexpr auto portBuildings=[](){
    std::array<Rule,3> result{houseRule,houseRule,houseRule};
    result[0].name=result[0].shortName=L"海关钟楼";
    result[1].name=result[1].shortName=L"渔港货栈";
    result[2].name=result[2].shortName=L"渡轮客站";
    return result;
}();
constexpr bool portBuilding(Special type){
    return type>=Special::Customs&&type<=Special::Terminal;
}
}
