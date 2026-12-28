#pragma once
#include <array>
namespace forge {
// Shared by the game AI, native bot benchmark and the exported data sheets.
// These are initial schedules and production preferences, not fixed attack times.
struct Baseline {
    const char* id;
    const wchar_t* name;
    float decisionSeconds, firstWave, waveInterval;
    int productionTarget;
    const char* style;
};
inline constexpr std::array<Baseline,4> baselinesByLevel{{
    {"practice",L"练习",1.27f,194,75,26,"慢速出击，适合验证开局、采集与集结。"},
    {"standard",L"标准",1.27f,132,51,46,"常规扩张与多线进攻，检验持续生产。"},
    {"hard",L"强敌",.8f,91,38,65,"前压、抢矿与快速补兵，检验防守和反攻。"},
    {"impossible",L"不可能",.3f,84,26,83,"侦察、针对性编队与攻防切换。大幅领先时可能表演或暂缓拆家。"}
}};
// Interrupt cadence, in 20 Hz simulation ticks. Separate from economy and planning.
constexpr int responseTicks(int level){return level==3?2:level==2?4:level==1?8:26;}
constexpr float classicSeconds(int level){return level==3?.48f:level==2?.78f:1.27f;}
constexpr const Baseline& baseline(int level){
    return baselinesByLevel[level>=0&&level<=3?level:1];
}
}
