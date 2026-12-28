#include "arena.hpp"
#include "live.hpp"
#include "baselines.hpp"
#include "save.hpp"
#include "flight_trace.hpp"
#include <chrono>
#include <charconv>
#include <format>
#include <nlohmann/json.hpp>
#include <windows.h>
#undef near
#undef far
#include <algorithm>
#include <cstdio>
#include <fcntl.h>
#include <fstream>
#include <iomanip>
#include <io.h>
#include <iostream>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>

namespace forge::arena {
using J=nlohmann::json;
using std::string;
using namespace std::literals;
namespace fs=std::filesystem;
constexpr int maxBatch=64,maxAdvance=200,maxSeconds=3600,playerLimit=24*3600;
constexpr std::string_view fixedVersion="0.11.7";
constexpr std::string_view priorVersion="0.11.6";
constexpr std::string_view blitzVersion="0.11.5";
constexpr size_t maxLine=1024*1024;
string utf8(std::wstring_view s){
    if(s.empty())return {};
    int size=WideCharToMultiByte(CP_UTF8,0,s.data(),int(s.size()),nullptr,0,nullptr,nullptr);
    string out(size,0);
    WideCharToMultiByte(CP_UTF8,0,s.data(),int(s.size()),out.data(),size,nullptr,nullptr);
    return out;
}
struct Issue:std::runtime_error {
    string code;
    explicit Issue(string key,string detail):std::runtime_error(detail),code(std::move(key)){}
    J json()const{return {{"ok",false},{"error",code},{"message",what()}};}
};
void must(bool valid,string key="invalid_argument",string detail="参数无效"){
    if(!valid)throw Issue(std::move(key),std::move(detail));
}
void keys(const J& value,std::initializer_list<const char*> allowed){
    must(value.is_object(),"invalid_argument","需要 JSON 对象");
    for(const auto& [k,v]:value.items()){
        if(std::find(allowed.begin(),allowed.end(),k)==allowed.end())throw Issue("unexpected_field",k.substr(0,64));
    }
}
const J& required(const J& obj,const char* field){
    if(!obj.contains(field))throw Issue("missing_field",field);
    return obj.at(field);
}
int number(const J& v,int lo,int hi,const char* key){
    if(!v.is_number_integer()||v.get<double>()<lo||v.get<double>()>hi)throw Issue("invalid_integer",key);
    return v.get<int>();
}
int integer(const J& obj,const char* k,int lo,int hi,int fallback=-1){
    if(fallback>=0&&!obj.contains(k))return fallback;
    return number(required(obj,k),lo,hi,k);
}
bool flag(const J& obj,const char* k,bool fallback=false){
    if(!obj.contains(k))return fallback;
    const auto& v=obj.at(k);
    if(!v.is_boolean())throw Issue("invalid_boolean",k);
    return v.get<bool>();
}
string str(const J& obj,const char* k,const char* fallback=nullptr){
    if(fallback&&!obj.contains(k))return fallback;
    const auto& v=required(obj,k);
    if(!v.is_string()||v.get_ref<const string&>().size()>128)throw Issue("invalid_string",k);
    return v.get<string>();
}
double quant(float v){return std::round(double(v)*1000.)/1000.;}
// A small positive remainder still blocks activation for one simulation tick.
double timer(float v){return v<=0?0.:std::max(.001,quant(v));}
J point(P p){return J::array({quant(p.x),quant(p.z)});}
P position(const J& v,const Arena& map){
    must(v.is_array()&&v.size()==2&&v[0].is_number()&&v[1].is_number(),"invalid_point","坐标应为 [x,z]");
    must(std::abs(v[0].get<double>())<=map.halfX&&std::abs(v[1].get<double>())<=map.halfZ,"out_of_bounds","坐标超出地图");
    return {v[0].get<float>(),v[1].get<float>()};
}
constexpr const char* ids[]={
    "Rifle","Rocket","Scout","Tank","Gun","Hauler","MCV","Base","Plant","Refinery","Barracks","Factory","Turret","Depot",
    "Flak","Cutter","Frigate","Cruiser","Sub","Interceptor","Gunship","Bomber","Seeker","Shipyard","Airfield","Sam","Lander","Lift",
    "Marksman","Mechanic","Siege","Barrage","Tender","Carrier","Mariner","Sentinel","Academy","Lab","Orbital","Pulse",
    "Medic","Engineer","Skyguard","Sapper","Mortar","Warden","Hero","Wall","Bastion","Citadel","Bombard","None","Station","House"
};
static_assert(std::size(ids)==ix(K::House)+1);
constexpr const char* name(K k){return ids[ix(k)];}
K parseKind(const J& obj,bool neutral=false){
    auto id=str(obj,"kind");
    for(int i=0;i<int(std::size(ids));++i)if(id==ids[i]&&(i<kinds||(neutral&&civic(K(i)))))return K(i);
    throw Issue("unknown_kind",id);
}
constexpr const char* sideName(Faction f){return f==Faction::Gale?"gale":"seawall";}
Faction parseFaction(const string& n){
    if(n=="seawall")return Faction::Seawall;
    if(n=="gale")return Faction::Gale;
    throw Issue("unknown_faction",n);
}
constexpr const char* orders[]={"stop","move","advance","attack","hold","crush","mine","salvo","board","unload","engineer","follow","patrol","garrison","ground","build_fort","rush","dive"};
constexpr const char* flights[]={"ready","dropping","return","holding","landing","loading","takeoff","stranded"};
const J& referenceScores(){
    static const J scores=J::parse(
#include "arena_reference.inc"
    );
    return scores;
}
J baselines(){
    J list=J::array();
    for(int i=0;i<4;++i){
        auto& b=baseline(i);
        list.push_back({{"id",b.id},{"level",i},{"name",utf8(b.name)},{"revision",version},{"style",b.style},
            {"reaction_ticks",responseTicks(i)},{"reaction_seconds",quant(responseTicks(i)*timeStep)},
            {"decision_seconds",quant(b.decisionSeconds)},{"first_wave_schedule",quant(b.firstWave)},
            {"wave_interval",quant(b.waveInterval)},{"production_target",b.productionTarget},{"scripted_showmanship",i==3}});
    }
    auto extra=list.at(3);
    extra["scripted_showmanship"]=false;
    extra["id"]="impossible_full";extra["name"]="不可能·全力";
    extra["style"]="达到原版表演条件时直接总攻，不嘲讽、不停火。";
    list.push_back(extra);
    extra["id"]="impossible_attack";extra["name"]="不可能·强攻";
    extra["style"]="从开局使用原生总攻战术，不进入表演。保留开局进攻保护时间。";
    list.push_back(extra);
    return {{"baselines",list},{"side",1},{"source","Game::tick"},{"version",version},{"reference",referenceScores()}};
}
struct Config {
    Faction player,opponent;
    bool large=false,blitz=false,human=false,mist=true,legacy=false,classicPace=false,preciseGround=true,garrisonRace=true,fieldScreen=false;
    int decisionTicks()const{return !classicPace&&human&&(policy=="Phoenix"||policy=="Helm")?2:ticksPerSecond;}
    string opening="standard",policy;
    int level=1,limit=900,openingCash=minOpeningCash,nativePlan=0;
    bool fixedFunds=false;
    string rivalId;
    explicit Config(const J& arg){
        auto map=str(arg,"map","bay");
        must(map=="bay"||map=="strait","unknown_map",map);
        large=map=="strait";
        blitz=flag(arg,"blitz");
        player=parseFaction(str(arg,"faction","seawall"));
        opponent=parseFaction(str(arg,"enemy_faction",sideName(rival(player))));
        human=flag(arg,"human");
        if(human){
            mist=flag(arg,"mist",true);
            opening=str(arg,"opening","standard");
            policy=str(arg,"policy","");
            must(opening=="standard"||opening=="joint"||opening=="arsenal"||opening=="field"||
                 opening=="heroes"||opening=="coast"||opening=="protocols","invalid_recording","未知开局");
            must(!blitz||opening=="standard","invalid_recording","决战开局参数冲突");
            must(policy.empty()||policy=="Breaker"||policy=="Phoenix"||policy=="Helm"||policy=="rush"||policy=="harbor","invalid_recording","未知对手");
        }
        openingCash=integer(arg,"starting_cash",minOpeningCash,maxOpeningCash,minOpeningCash);
        must(!arg.contains("starting_cash")||(!blitz&&(opening=="standard"||opening=="protocols")),"invalid_funds","仅标准经济对局可自定义等额开局资金");
        limit=integer(arg,"limit_seconds",1,human?playerLimit:maxSeconds,900);
        rivalId=str(arg,"opponent","standard");
        if(human)must((rivalId=="external")==!policy.empty(),"invalid_recording","脚本席位不匹配");
        if(rivalId=="external")level=-1;
        else if(rivalId=="impossible_full"||rivalId=="impossible_attack")level=3;
        else{
            level=-1;
            for(int i=0;i<4;++i)if(rivalId==baseline(i).id)level=i;
            must(level>=0,"unknown_opponent",rivalId);
        }
        // Non-interactive competitions replay an identical draw for identical
        // public settings. No access to either side's live economy is needed.
        if(!human&&level>=0)nativePlan=1+(int(large)+int(opponent)*2+
            int(player==opponent)+int(blitz)+(openingCash-minOpeningCash)/1000)%4;
        fieldScreen=nativePlan&&level>=2&&!blitz;
    }
    J json()const{J result={{"map",large?"strait":"bay"},{"opponent",rivalId},{"faction",sideName(player)},
                          {"enemy_faction",sideName(opponent)},{"limit_seconds",limit}};
        if(human)result.update({{"human",true},{"mist",mist},{"opening",opening},{"policy",policy}});
        if(blitz)result["blitz"]=true;
        else if(!fixedFunds&&(opening=="standard"||opening=="protocols"))result["starting_cash"]=openingCash;
        return result;}
};
#include "rules.inl"
#include "manual.inl"
#include "battle.inl"
#include "manifest.inl"
J parseMessage(std::string_view line){
    return J::parse(line,[](int depth,J::parse_event_t,J&){
        if(depth>48)throw Issue("too_deep","JSON 嵌套超过 48 层");
        return true;
    });
}
bool lineIn(std::istream& input,std::vector<char>& buf,std::string_view& line){
    input.getline(buf.data(),std::streamsize(buf.size()));
    auto len=input.gcount();
    if(!len&&input.eof())return false;
    if(input.bad())throw std::runtime_error("read failure");
    if(input.fail()&&!input.eof()){
        input.clear();input.ignore((std::numeric_limits<std::streamsize>::max)(),'\n');
        throw Issue("oversized","消息最多 1 MiB");
    }
    if(!input.eof())--len;
    line=std::string_view(buf.data(),size_t(len));
    return true;
}
#include "replay.inl"
#include "training.inl"
#include "session.inl"
#include "live.inl"
#include "protocol.inl"
}
