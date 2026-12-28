#include "arena_handbook.inc"
constexpr const char* instructions="铸潮 AI 竞技场。先调用 arena_help 和 arena_baselines。开发脚本可按 topic 读取 prompt、starter、script、commands、replay 等章节。用 arena_new 开局，arena_step 提交同时生效的一批命令并推进指定帧数。思考和查询不流逝时间。仅控制己方，需携带当前 match 与 tick。";
constexpr const char* guide=R"GUIDE(# 铸潮 / Tideforge · bot 速查

每个标准输入输出连接拥有一局。arena_baselines 查询四档真实陪练。arena_new 可设 map=bay/strait，faction 和 enemy_faction=seawall/gale，opponent=practice/standard/hard/impossible。blitz=true 可选巅峰决战，双方已有完整基地与三军，资金电力无限，军队自动补员。另有不放水的 impossible_full 与 impossible_attack。标准经济可设双方相同的 starting_cash（4000 至 50000，默认 4000），不能与 blitz 同用。默认海堤在西、岚翼在东、标准、bay。limit_seconds 默认 900。live 局需 replace=true 才能覆盖。arena_status 找回当前 match。arena_close 结束。record=true 录制本局。主菜单点「对局回放」打开日志，完赛后可在当前会话用 arena_replay 按帧复盘。

每秒 20 tick，只有 arena_step 会推进，包括空 actions=[]。每步传最新 match、tick、ticks=1..200、actions（至多 64 个对象）。过期请求整批拒绝；每项动作独立验证并按数组顺序执行，results 按原顺序给出接受的单位数或失败原因。局部失败仍推进时间。view 可用 brief、full 或 summary。后期推荐 summary 查看分组编号、队列和重伤单位，再调用 arena_units 按阵营、类型、位置或编号筛选。arena_inspect 查一个己方单位的攻击范围和最近可见目标的伤害、碾压关系。arena_observe 重读状态。terminated 表示至少一方失去全部正式建筑、防御塔和基地车，truncated 为超时。result 为 playing、win、loss、draw，reward 为 0、1、-1、0。双方初始基地位置公开，enemy_home 不是追踪信号。敌人离开视野后不可用其编号锁定。所有点为 [x,z]，x 向东，z 向南，原点在中央，非屏幕像素。每局编号从观察中获取，mine 索引从 0 开始。

第一局建议
1. 在 own 找 kind=MCV 的 id。arena_step 发送 [{"cmd":"use","actor":1}]，这里 1 仅作示意。推进 80 帧，等待变为 ready 的 Base。
2. 按 trainable 下单 [{"cmd":"train","kind":"Refinery"}]，预制时多次空步，主建筑和防御各一栏，查看 Base.queue 的 lane、kind 和 progress。满 1 可指定 kind 放置。
3. 调 arena_sites 查询 kind=Refinery、near=最近矿的 pad。用第一处 sites 坐标发送 {"cmd":"place","actor":基地编号,"at":[x,z]}。预览只考虑已知障碍，执行时可能失败。矿坪固定，建价 2500，含一辆矿车。每矿一车，正常每 10 秒 250。扩建可另造矿车，开到新矿坪附近用 F 展开信标。陆上和海上补给站每局每站首次 +500，之后每 5 秒 +30。医院和汽修厂分别提供全图步兵、车辆恢复，同类不叠加。接着 Plant、Barracks、Factory，积累步兵和坦克，T2 需 Academy，T3 还需 Lab。
4. {"cmd":"advance","units":[2,3],"at":[36,-11]} 沿途接敌。用 attack 集火可见目标，ground 强制对地会误伤。向敌方出生点派侦察兵，根据视野判断对方是否已搬家。清除全部敌方正式建筑、防御塔与基地车获胜。holdings 是己方存续目标数。围墙、野战堡、矿车和中立设施不计。
5. 观察 protocols.learnable 和 protocols.points。用 {"cmd":"unlock","protocol":"aviation"} 学习海堤远海航空，后续解锁 survey 并用 {"cmd":"support","protocol":"survey","at":[36,-11]} 侦察。protocol_fields 列出己方和视野内的协议区域。arena_rules 的 section=protocols 查完整分支和精确参数。
6. arena_rules 的 section=actions 列出命令签名，unit+kind+faction 查单体技能、生产、护甲及对各护甲的直接伤害，roster 查整个阵营，damage 查百分比，map 查公共坐标，constants 查经济与碾压规则。arena_terrain 是静态通行地形加己方即时视野，不标暗处驻军。补给站、医院、汽修厂和民房只在视野内返回实体编号。

开发脚本时用 arena_help(topic=prompt) 获取参赛任务，starter 获取可运行的 Python 示例，script 了解 act(obs) 和查询，observation 查看观察结构，commands 查各命令与技能，data 查坐标和战斗计算，training 查训练与联赛，replay 查逐帧数据与回放，mcp 查工具。完整接口手册可读资源 tideforge://bot-api。

训练或让两个脚本互打请使用随包的 arena/league.py 与 arena/sdk。模型可输出 bot 代码交由本机审核后运行。MCP 无脚本执行、命令行或任意文件读写工具。)GUIDE";
struct Chapter {const char* id; const char* title;};
constexpr Chapter chapters[]={
    {"script","## Python 脚本入口"},{"mcp","## MCP 工具"},{"observation","## 观察结构"},
    {"commands","## 命令与战斗规则"},{"data","## 数据字典和空间坐标"},{"training","## 训练与复赛"}
};
J helpTopics(){
    J topics=J::array({"quick","prompt","starter","replay"});
    for(auto& c:chapters)topics.push_back(c.id);
    return topics;
}
string helpChapter(const string& topic){
    if(topic=="quick")return guide;
    if(topic=="prompt")return botPrompt;
    if(topic=="replay")return botReplay;
    if(topic=="starter")return botStarter;
    constexpr std::string_view doc=botManual;
    for(auto& c:chapters)if(topic==c.id){
        auto first=doc.find(c.title);
        must(first!=doc.npos,"missing_section",topic);
        auto last=doc.find("\n## ",first);
        return string(doc.substr(first,last==doc.npos?doc.npos:last-first));
    }
    throw Issue("unknown_topic",topic.substr(0,64));
}
J prop(const char* type,const char* description){
    return {{"type",type},{"description",description}};
}
J range(int low,int high,const char* description){
    return {{"type","integer"},{"minimum",low},{"maximum",high},{"description",description}};
}
J options(const J& vals,const char* help){
    return {{"type","string"},{"enum",vals},{"description",help}};
}
J coord(const char* help){
    return {{"type","array"},{"items",{{"type","number"}}},{"minItems",2},{"maxItems",2},{"description",help}};
}
J object(const J& properties,J requiredFields=J::array()){
    return {{"type","object"},{"properties",properties},{"required",std::move(requiredFields)},{"additionalProperties",false}};
}
J actionSchema(){
    J commands=J::array();
    J protocols=J::array();
    for(auto& d:protocolTable)protocols.push_back(d.code);
    auto all=actions();
    for(auto& [k,_]:all.items())commands.push_back(k);
    auto id=range(1,INT_MAX,"当前视野中的编号");
    return object({{"cmd",options(commands,"参阅 arena_rules(section=actions)")},
                   {"protocol",options(protocols,"unlock 或 support 的协议代号，见 arena_rules(section=protocols)")},
                   {"enabled",prop("boolean","自动补兵开关")},{"actor",id},{"target",id},{"kind",prop("string","生产条目，区分大小写")},
                   {"units",{{"type","array"},{"items",id},{"minItems",1},{"maxItems",maxUnits},{"uniqueItems",true}}},
                   {"at",coord("位置 [x,z]")},{"end",coord("墙线终点")},{"mine",range(0,99,"矿床编号")},
                   {"index",range(0,9,"生产队列下标")},{"queue",prop("boolean","追加路径点")},{"advance",prop("boolean","进攻集结")}},
                  {"cmd"});
}
J manifest(){
    J list=J::array();
    auto add=[&](const char* id,const char* desc,J schema,bool read=true,bool destructive=false){
        list.push_back({{"name",string("arena_")+id},{"description",desc},{"inputSchema",std::move(schema)},
            {"annotations",{{"readOnlyHint",read},{"destructiveHint",destructive},{"idempotentHint",read},{"openWorldHint",false}}}});
    };
    auto unit=prop("string","类型代号，如 MCV、Tank、Refinery。查看 roster");
    auto seat=prop("string","当前对局的 match 字符串");
    auto faction=options({"seawall","gale"},"海堤工业或岚翼联邦");
    auto map=options({"bay","strait"},"小图或大图");
    auto detail=options({"brief","full","summary"},"简洁、完整或分组摘要。默认 brief");
    J opponents=J::array();
    for(auto& b:baselinesByLevel)opponents.push_back(b.id);
    opponents.push_back("impossible_full");opponents.push_back("impossible_attack");
    add("help","开局速查、参赛任务、可运行脚本与分章接口手册。初次接入从这里开始。",object({
        {"topic",options(helpTopics(),"默认 quick。prompt 取任务，starter 取 Python 示例，script 取脚本入口及查询，其他选项查对应章节。")}}));
    add("baselines","列出内置四档陪练、出击节奏及 112 局参考战绩。数组顺序为胜、平、负。",object(J::object()));
    add("rules","对局外查表。unit 需 kind，roster 和 unit 可设 faction，map 可设地图。",object({
        {"section",options({"constants","actions","unit","roster","damage","map","protocols"},"数据类别")},
        {"kind",unit},{"faction",faction},{"map",map}}));
    add("status","找回当前局的 match 和 tick，不推进。",object(J::object()));
    add("new","开始一局带迷雾的遭遇战，返回己方状态。未结束时默认拒绝重开。",object({
        {"opponent",options(opponents,"内置陪练，默认 standard")},{"map",map},{"faction",faction},{"enemy_faction",faction},
        {"blitz",prop("boolean","巅峰决战，无限资源，开局三军和 T3 基地")},{"replace",prop("boolean","放弃当前进行中的比赛")},{"record",prop("boolean","写入本机专用录像目录")},
        {"starting_cash",range(minOpeningCash,maxOpeningCash,"标准经济双方等额开局资金，默认 4000")},{"limit_seconds",range(1,maxSeconds,"游戏秒数上限，默认 900")},{"view",detail}}),false,true);
    add("observe","按迷雾重读己方兵力、生产、资源、敌情。",object({{"match",seat},{"view",detail}},{"match"}));
    add("units","按类型、位置或编号分页查看本方与可见实体的状态。默认按距己方出生点从近到远排序。",object({
        {"match",seat},{"team",options({"own","enemy","neutral"},"默认 own")},{"kind",unit},
        {"ids",{{"type","array"},{"items",range(1,INT_MAX,"已知对象编号")},{"minItems",1},{"maxItems",100}}},
        {"near",coord("按距此点的距离排序")},{"radius",range(1,1000,"仅返回范围内的单位")},
        {"offset",range(0,1000000,"跳过前 N 项")},{"limit",range(1,64,"最多返回多少项，默认 16")}},{"match"}));
    add("inspect","查看己方单位技能、可生产内容和最近可见目标的伤害估算与碾压资格。",object({
        {"match",seat},{"actor",range(1,INT_MAX,"己方在场对象编号")}},{"match","actor"}));
    add("sites","按距离返回可尝试的建造坐标，不花钱。真实放置可能因占位变化而失败。",object({
        {"match",seat},{"kind",unit},{"actor",range(1,INT_MAX,"仅 Base 展开时必传，填己方就绪的 MCV 编号")},{"near",coord("搜索中心，默认己方出生点、基地车或港口")},{"limit",range(1,64,"个数，默认 8")},
        {"radius",range(1,64,"搜索半径，默认 26")}},{"match","kind"}));
    add("terrain","查局部地形及视野。每个字符串一行，visible 为当前可见的格子。",object({
        {"match",seat},{"center",coord("中心点，默认出生点")},{"radius",range(1,48,"半径，默认 10")}},{"match"}));
    add("step","传当前 tick 和指令列表，空列表表示等待。只有这里会走时。每个动作单独回报，失败也会推进。",object({
        {"match",seat},{"tick",range(0,maxSeconds*ticksPerSecond,"上次返回的当前 tick，防止重放")},
        {"ticks",range(1,maxAdvance,"推进帧数，20 帧为一秒，默认 20")},{"view",detail},
        {"actions",{{"type","array"},{"items",actionSchema()},{"maxItems",maxBatch}}}},{"match","tick","actions"}),false);
    add("replay","结束后复盘当前 record=true 的对局。返回全局实体、经济、事件和双方操作。单位按 offset 分页，历史窗口包含起点和目标帧。",object({
        {"match",seat},{"tick",range(0,maxSeconds*ticksPerSecond,"目标帧，0 为开局，20 帧为一秒")},
        {"history",range(0,200,"回看之前多少帧的指令和事件，默认 0")},
        {"offset",range(0,100000,"单位列表起点，默认 0")},{"limit",range(1,64,"每次返回单位数，默认 24")}},{"match","tick"}));
    add("close","结束并释放此局，保留已写入的录像。",object({{"match",seat}},{"match"}),false,true);
    return list;
}
struct Resource {const char* key;const char* name;const char* type;const char* text=nullptr;};
constexpr const char* dataMime="application/json";
constexpr Resource resources[]={
    {"guide","操作说明 · 从零到第一局","text/markdown",guide},
    {"prompt","交给其他模型的参赛任务","text/markdown",botPrompt},
    {"starter","新兵 · 可运行的 Python 示例","text/x-python",botStarter},
    {"replay","对局回放与训练数据","text/markdown",botReplay},
    {"bot-api","完整开发与训练手册","text/markdown",botManual},
    {"baselines","四档陪练",dataMime},{"protocols","战地协议 · 升级与指令",dataMime},
    {"benchmarks","参考战绩 · 112 局",dataMime},{"actions","命令表",dataMime},{"constants","经济、科技与时间",dataMime},{"damage","伤害矩阵与友伤",dataMime},
    {"seawall","海堤全表",dataMime},{"gale","岚翼全表",dataMime},{"bay","小图地理与矿藏",dataMime},
    {"strait","大图地理与矿藏",dataMime},{"schema","MCP 工具 JSON Schema",dataMime}
};
J dataFor(const string& key){
    if(key=="baselines")return baselines();
    if(key=="benchmarks")return referenceScores();
    if(key=="actions")return {{"actions",actions()},{"schema",actionSchema()}};
    if(key=="constants"){
        auto data=constants();
        data["objectives"]=J::array({unitData(K::House,Faction::Seawall,true),unitData(K::Station,Faction::Seawall,true)});
        return data;
    }
    if(key=="protocols")return protocolData();
    if(key=="damage")return damageData();
    if(key=="seawall"||key=="gale")return roster(parseFaction(key),true);
    if(key=="bay"||key=="strait")return mapData(battlefield(key=="strait"),true);
    if(key=="schema")return manifest();
    throw Issue("unknown_resource",key);
}
bool exportData(const fs::path& dir,bool check){
    if(!check)fs::create_directories(dir);
    auto write=[&](const string& key,const J& value){
        auto path=dir/(key+".json");
        auto data=value.dump(2)+"\n";
        if(check){
            std::ifstream file(path,std::ios::binary);
            string contents((std::istreambuf_iterator<char>(file)),{});
            std::erase(contents,'\r');
            if(contents==data)return true;
            std::cerr<<"Outdated: "<<utf8(path.wstring())<<'\n';return false;
        }
        std::ofstream file(path,std::ios::binary);
        file<<data;file.close();
        return file.good();
    };
    bool ok=true;
    for(auto& item:resources)if(item.type==dataMime)ok=write(item.key,dataFor(item.key))&&ok;
    for(bool large:{false,true}){
        Game g(-1,true,false,false,large);
        ok=write(large?"strait-grid":"bay-grid",gridData(g,{},g.arena.halfX,g.arena.halfZ))&&ok;
    }
    return ok;
}
