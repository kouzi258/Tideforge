// Offline player's chart. Sample the real theatre, then the real handover
// state, so a moved rock, building, picket or mine is also moved on the map.
#include "campaign.hpp"
#include <fstream>
#include <iostream>
#include <string>
using namespace forge;
namespace {
using M=NorthMission;
using D=Detachment;
constexpr const char* blue="#64d4ff",*red="#ff8f7f",*green="#62e4ad",*amber="#ffc16f",*gold="#ffe088",*white="#f0f7f6";
constexpr int x0=500,z0=706;
float x(P p){return x0+3*p.x;}
float y(P p){return z0+3*p.z;}
}
int main(int argc,char** argv){
    if(argc!=2)return 2;
    std::ofstream s(argv[1],std::ios::binary);
    if(!s)return 3;
    Campaign scenario(Chapter::North,2);
    auto game=scenario.make();auto& g=*game;
    scenario.skipIntro(g);
    const auto& arena=g.arena;const auto& m=*scenario.north;
    s<<R"svg(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1000 1440" width="1000" height="1440" role="img" aria-labelledby="title description">
<title id="title">逆潮夺港 · 北港群岛作战海图</title>
<desc id="description">北港位于上方，舰队从右下的南湾沿东侧海峡向北行进。三处侧岛伏兵把守航道。夺回北港后向南夹击岚翼。</desc>
<defs>
 <pattern id="grid" width="60" height="60" patternUnits="userSpaceOnUse" x="20" y="46"><path d="M0 60V0H60" stroke="#e0fafb" stroke-opacity=".17" fill="none" stroke-width="1.5"/></pattern>
 <pattern id="front" patternUnits="userSpaceOnUse" width="12" height="12"><path d="M0 12L12 0" stroke="#ffb277" stroke-width="4" stroke-opacity=".34"/></pattern>
 <marker id="arrow" viewBox="0 0 10 10" refX="8" refY="5" markerWidth="4" markerHeight="4" orient="auto-start-reverse"><path d="M0 0L10 5 0 10 2.5 5Z" fill="#ffe088"/></marker>
 <clipPath id="boundary"><path d="M188 142H812V1270H188Z"/></clipPath>
 <style>text{font-family:'Microsoft YaHei','Noto Sans CJK SC',sans-serif;font-weight:600;fill:#f2faf9}.small{font-size:16px;font-weight:400;fill:#a7bfc8}.label{font-size:23px} .heading{font-weight:800;letter-spacing:2px}.code{font-size:16px;letter-spacing:2px;fill:#73ddd2}</style>
</defs>
<rect width="1000" height="1440" fill="#071822"/>
<path d="M40 32H960" stroke="#335867"/>
<text x="40" y="66" class="code">铸潮　/　危港行动　　01</text>
<text x="40" y="114" font-size="40" class="heading">逆潮夺港</text>
<text x="226" y="111" font-size="24" style="fill:#a7c8d4">北港群岛作战海图</text>
<text x="812" y="74" text-anchor="end" class="small">海堤工业　/　第七分舰队</text>
<text x="812" y="110" text-anchor="end" class="code">208 × 376　·　网格 20</text>
<path d="M912 52L893 111 912 100 931 111Z" fill="#ebeac8"/><path d="M912 52V100L931 111Z" fill="#668486"/>
<text x="912" y="45" text-anchor="middle" font-size="18">北</text>
<g clip-path="url(#boundary)">
<rect x="188" y="142" width="624" height="1128" fill="#0c3448"/>
)svg";
    std::string spans[5];
    for(int z=-arena.halfZ;z<arena.halfZ;++z){
        int prev=0,left=-arena.halfX;
        for(int i=-arena.halfX;i<=arena.halfX;++i){
            const float shore=arena.shore({float(i)+.5f,float(z)+.5f});
            int level=i==arena.halfX?0:shore>5?5:shore>1.3f?4:shore>-.6f?3:shore>-3.5f?2:shore>-7?1:0;
            if(level==prev)continue;
            if(prev)spans[prev-1]+="M"+std::to_string(x0+left*3)+" "+std::to_string(z0+z*3)+"h"+std::to_string((i-left)*3)+"v3H"+std::to_string(x0+left*3)+"Z";
            prev=level;left=i;
        }
    }
    const char* palette[]={"#104357","#17566a","#c1b17b","#7e9f7b","#456e62"};
    for(int i=0;i<5;++i)s<<"<path fill='"<<palette[i]<<"' d='"<<spans[i]<<"'/>\n";
    s<<"<rect x='188' y='142' width='624' height='1128' fill='url(#grid)'/>\n";
    auto line=[&](P p,P q,const char* color,float width){
        s<<"<path d='M"<<x(p)<<" "<<y(p)<<"L"<<x(q)<<" "<<y(q)<<"' fill='none' stroke='"<<color<<"' stroke-width='"<<width<<"'/>";};
    auto rock=[&](const Rock& r,bool sea){
        auto p=r.p;s<<"<ellipse cx='"<<x(p)<<"' cy='"<<y(p)<<"' rx='"<<3*r.w<<"' ry='"<<3*r.h<<"' fill='"
            <<(sea?"#102b3b":"#39534d")<<"' stroke='"<<(sea?"#547887":"#678579")<<"' />";
        s<<"<path d='M"<<x(p)-6<<" "<<y(p)+4<<"l6 -10 6 10Z' fill='"<<(sea?"#5f8791":"#8fa898")<<"'/>";};
    for(auto& r:arena.shoals)rock(r,true);
    for(auto& r:arena.ridges)rock(r,false);
    for(auto& mine:arena.mines)line(mine.p,mine.pad,"#dfcc88",2);
    auto ring=[&](P p,float radius,const char* color,float width){
        s<<"<circle cx='"<<x(p)<<"' cy='"<<y(p)<<"' r='"<<radius<<"' stroke='"<<color<<"' stroke-width='"<<width<<"' fill='#0a2330'/>";};
    for(auto& mine:arena.mines){
        auto p=mine.p;
        s<<"<path d='M"<<x(p)<<" "<<y(p)-7<<"l7 7-7 7-7-7Z' fill='#ffe18a' stroke='#463f1b' stroke-width='2'/>";
    }
    auto structure=[&](const Entity& e){
        auto p=e.p;float width=e.spec().width*3,depth=e.spec().depth*3;
        auto tint=e.side<0?"#b4c8c1":e.commandGroup==D::South?green:e.commandGroup==D::Occupation?amber:red;
        if(tower(e.kind)){ring(p,4.8f,tint,2.4f);return;}
        s<<"<rect x='"<<x(p)-width*.5f<<"' y='"<<y(p)-depth*.5f<<"' width='"<<width<<"' height='"<<depth<<"' rx='2' fill='#193340' stroke='"<<tint<<"' stroke-width='1.8'/>";
        const char* icon=e.kind==K::Base?"◆":e.kind==K::Plant?"⚡":e.kind==K::Factory?"车":e.kind==K::Airfield?"机":e.kind==K::Barracks?"兵":"";
        if(*icon)s<<"<text x='"<<x(p)<<"' y='"<<y(p)+3.4f<<"' text-anchor='middle' font-size='10' style='fill:"<<tint<<"'>"<<icon<<"</text>";
    };
    for(auto& e:g.entities)if(e.alive&&building(e.kind))structure(e);
    for(auto& e:g.houses)if(e.alive){
        if(e.drum())s<<"<circle fill='#ff765b' cx='"<<x(e.p)<<"' cy='"<<y(e.p)<<"' r='3.6'/>";
        else structure(e);
    }
    for(auto& pier:northPiers){
        line(pier.p-P{0,7},pier.p+P{0,7},"#acaa8b",8);
        line(pier.p-P{3,3},pier.p+P{3,-3},"#e7bd72",3);
    }
    s<<"<rect x='392' y='760' width='188' height='83' rx='15' fill='url(#front)' stroke='#ffc586' stroke-dasharray='5 8'/>";
    auto route=[&](P a,P b){
        s<<"<path d='M"<<x(a)<<" "<<y(a)<<"L"<<x(b)<<" "<<y(b)<<"' fill='none' stroke='#ffe088' stroke-width='3.8' stroke-dasharray='9 6' marker-end='url(#arrow)'/>";};
    P previous=m.fleet;
    for(P b:m.channel){route(previous,b);previous=b;}
    route(m.gate,m.quay);route(m.quay,m.port+P{6,4});
    route({0,-99},{-5,-72});route({-5,-52},{-5,-36});route({-5,11},{-5,-18});
    for(auto& post:m.outposts){
        auto p=post.lookout;
        s<<"<path d='M"<<x(p)<<" "<<y(p)-11<<"l11 20h-22Z' fill='#ffaf55' stroke='#60251e' stroke-width='1.8'/>"
          <<"<text x='"<<x(p)<<"' y='"<<y(p)+5<<"' text-anchor='middle' font-size='13' style='fill:#241811'>!</text>";
    }
    for(auto id:m.flotilla)if(auto* u=g.find(id)){
        s<<"<path d='M"<<x(u->p)<<" "<<y(u->p)-8<<"l5 6v9h-10v-9Z' fill='#6de0ff' stroke='#0b3f68' stroke-width='2'/>";
    }
    s<<"</g><rect x='188' y='142' width='624' height='1128' fill='none' stroke='#558593' stroke-width='1.6'/>";
    auto callout=[&](P p,int level,bool right,const char* title,const char* note,const char* color){
        int left=right?790:20,end=left+190,join=right?left:end;
        auto mid=right?join-28:join+28;
        s<<"<path d='M"<<x(p)<<" "<<y(p)<<"L"<<mid<<" "<<level<<"H"<<join<<"' fill='none' stroke='"<<color<<"' stroke-width='1.7'/>"
         <<"<rect x='"<<left<<"' y='"<<level-38<<"' width='190' height='76' fill='#0b202c' rx='5'/>"
         <<"<path d='M"<<join<<" "<<level-27<<"v54' stroke='"<<color<<"' stroke-width='3'/>"
         <<"<text x='"<<left+13<<"' y='"<<level-3<<"' class='label' style='fill:"<<color<<"'>"<<title<<"</text>"
         <<"<text x='"<<left+13<<"' y='"<<level+23<<"' class='small'>"<<note<<"</text>";
        if(p!=m.outposts[1].lookout&&p!=arena.mines[16].p)ring(p,6,color,2);
    };
    callout(arena.mines[16].p,196,false,"北港矿区","两条矿线待复工",gold);
    callout(m.port,300,false,"03　夺回北港","工程师接管指挥部",amber);
    callout(m.quay,349,true,"02　东滩登陆","步兵先上，工程师后",blue);
    callout(m.fuel,466,false,"04　切断电力","油桶连爆摧毁电站",gold);
    callout(m.power,511,true,"空降区","断电后从北岸突入",blue);
    callout(arena.bases[1],615,false,"05　岚翼中枢","夹击中岛指挥部",red);
    callout({-17,31},795,false,"中岛正面","南北双方持续交战",white);
    callout(m.outposts[1].lookout,821,true,"侧岛伏兵","三处火力点",amber);
    callout(m.channel[1],928,true,"01　东侧海峡","护送两艘登陆艇",gold);
    callout(arena.bases[0],1000,false,"海堤南线","友军独立指挥",green);
    callout(m.fleet,1178,true,"南湾出发","七艘舰艇与两辆车",blue);
    s<<R"svg(<path d="M40 1307H960" stroke="#335867"/>
<path d="M45 1347H109" stroke="#ffe088" stroke-width="4" stroke-dasharray="8 6" marker-end="url(#arrow)"/>
<text x="126" y="1353" font-size="18">建议航线</text>
<path d="M293 1338l9 9-9 9-9-9Z" fill="#ffe18a"/><text x="316" y="1353" font-size="18">金矿</text>
<circle cx="453" cy="1347" r="7" stroke="#ff8f7f" fill="#0a2330" stroke-width="3"/><text x="474" y="1353" font-size="18">防御阵地</text>
<rect x="631" y="1340" width="14" height="14" fill="#62e4ad"/><text x="661" y="1353" font-size="18">海堤友军</text>
<path d="M842 1338l10 17h-20Z" fill="#ffaf55"/><text x="866" y="1353" font-size="18">伏兵</text>
<text x="40" y="1400" class="small">交接指挥时的部署　　/　　沿东侧虚线北上，夺港后从北岸夹击。</text>
<text x="960" y="1400" text-anchor="end" class="code">北港　01</text>
</svg>)svg";
    return s?0:4;
}
