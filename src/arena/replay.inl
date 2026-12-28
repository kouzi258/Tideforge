// A replay is a versioned journal of orders; no scripts or game saves are loaded.
// Two independent checks detect edits to the journal and simulation drift.
constexpr auto formatId="tideforge.orders/2";
constexpr auto frameFormat="tideforge.frames/1";
constexpr size_t maxFrameLine=16*maxLine;
constexpr std::uint64_t maxFrameFile=64ull*1024*1024*1024;
constexpr size_t maxJournalLine=4*maxLine;
constexpr std::uint64_t maxJournal=128ull*1024*1024;
struct Trace {
    std::uint64_t value=14695981039346656037ull;
    void update(std::string_view valueIn){
        for(unsigned char c:valueIn)value=(value^c)*1099511628211ull;
    }
    string hex()const{return std::format("{:016x}",value);}
};
string checksum(const Game& g){
    Trace t;
    // Save serialization visits fields in a stable order without struct padding.
    auto data=packSave(g,{},true);
    t.update({reinterpret_cast<const char*>(data.data()),data.size()});
    return t.hex();
}
const char* outcome(const Match& m){
    auto& g=m.game;
    return g.winner==0?"win":g.winner==1?"loss":m.done()?"draw":"interrupted";
}
J finalData(const Match& m){
    auto& g=m.game;
    return {{"tick",g.frame},{"result",outcome(m)},{"checksum",checksum(g)},{"decisions",m.decisions},
            {"winner",g.winner},{"showmanship",{{"parades",g.expert.parades},{"speeches",g.expert.speeches},
             {"captures",g.expert.captures},{"replicas",g.expert.replicas},{"self_strikes",g.expert.selfShots},
             {"enemy_strikes",g.expert.enemyShots}}}};
}
fs::path replayRoot(){
    DWORD n=GetEnvironmentVariableW(L"APPDATA",nullptr,0);
    if(!n)return {};
    std::wstring path(n,0);
    DWORD len=GetEnvironmentVariableW(L"APPDATA",path.data(),n);
    if(!len||len>=n)return {};
    path.resize(len);
    return fs::path(path)/L"Tideforge"/L"Tideforge"/L"Arena";
}
std::wstring wide(const string& text){
    int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,text.c_str(),int(text.size()),nullptr,0);
    std::wstring out(n,0);
    if(n)MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,text.c_str(),int(text.size()),out.data(),n);
    return out;
}
void validateLabels(const J& labels){
    must(labels.is_array()&&labels.size()==2,"invalid_labels","需要两名参赛者名称");
    for(auto& label:labels){
        must(label.is_string(),"invalid_labels","参赛者名称应为字符串");
        auto s=label.get<string>();
        must(!s.empty()&&s.size()<=80&&std::none_of(s.begin(),s.end(),[](unsigned char c){return c<32;}),
             "invalid_labels","参赛者名称长度应在 1 到 80 字节之间");
    }
}
void validateBatches(const J& left,const J& right,bool human=false){
    must(left.is_array()&&left.size()<=size_t(human?8192:maxBatch)&&right.is_array()&&right.size()<=maxBatch,"batch_limit","动作数量超过限制");
}
struct Journal {
    HANDLE file=INVALID_HANDLE_VALUE;
    fs::path path;
    Trace trace;
    std::uint64_t written=0;
    bool failed=false;
    Journal()=default;
    Journal(const Journal&)=delete;
    Journal& operator=(const Journal&)=delete;
    ~Journal(){close();}
    bool open()const{return file!=INVALID_HANDLE_VALUE;}
    void close(){
        if(open()){CloseHandle(file);file=INVALID_HANDLE_VALUE;}
    }
    void write(const J& obj){
        if(!open())return;
        auto line=obj.dump()+"\n";
        trace.update(line);
        written+=line.size();
        DWORD bytes=0;
        if(written>maxJournal||line.size()>maxJournalLine+1||
           !WriteFile(file,line.data(),DWORD(line.size()),&bytes,nullptr)||bytes!=line.size()){
            failed=true;close();
        }
    }
    void start(const fs::path& dir,const Config& cfg,const J& labels,const Game& initial,const string& original={}){
        std::error_code ec;
        if(!dir.empty())fs::create_directories(dir,ec);
        must(!dir.empty()&&!ec,"record_error","无法创建录像目录");
        SYSTEMTIME now{};GetLocalTime(&now);
        auto prefix=std::format(L"TF-{:04}{:02}{:02}-{:02}{:02}{:02}-{:03}-{}",now.wYear,now.wMonth,now.wDay,
                                now.wHour,now.wMinute,now.wSecond,now.wMilliseconds,GetCurrentProcessId());
        if(cfg.human)prefix+=L"-玩家对"+wide(labels[1].get<string>())+(cfg.blitz?L"-决战":L"");
        for(int i=0;i<100&&!open();++i){
            path=dir/(prefix+L"-"+std::to_wstring(i)+L".tfr");
            file=CreateFileW(path.c_str(),GENERIC_WRITE,FILE_SHARE_READ,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
            if(!open()&&GetLastError()!=ERROR_FILE_EXISTS)break;
        }
        must(open(),"record_error","无法创建录像文件");
        J startRecord={{"format",formatId},{"version",cfg.classicPace?priorVersion:cfg.fixedFunds?fixedVersion:version},{"config",cfg.json()},{"labels",labels},
               {"tick_rate",ticksPerSecond},{"precise_ground",initial.preciseGround},{"initial",original.empty()?checksum(initial):original}};
        if(initial.nativePlan)startRecord["native_plan"]=initial.nativePlan;
        if(initial.fieldScreen)startRecord["field_screen"]=true;
        if(initial.garrisonRace)startRecord["garrison_race"]=true;
        write(startRecord);
        must(!failed,"record_error","无法写入录像文件");
    }
    void seal(const J& stats){
        if(!open())return;
        write({{"end",stats},{"trace",trace.hex()}});
        close();
    }
    void info(J& out)const{
        if(!path.empty())out["replay"]=utf8(path.filename().wstring());
        if(failed)out["record_error"]="写入已中断，请检查磁盘空间或录像大小";
    }
};
struct Playback::Impl {
    fs::path path;
    std::ifstream input;
    std::vector<char> buffer=std::vector<char>(maxJournalLine+2);
    std::unique_ptr<Match> sim;
    Trace trace,dataTrace;
    std::wstring names[2];
    int left=0,counts[2]{},total=0;
    bool finished=false,waiting=false;
    J stats,header,batch;
    J* redObservation=nullptr;
    size_t stateOffset=0;
    // Index only validated, complete decision boundaries. Keep the exact stream
    // position, both private handle tables and both prefix checks with the world.
    struct Point {
        std::streampos offset;
        Trace orders,frames;
        Contacts book[2];
        int decisions,counts[2];
        std::uint64_t state;
        SaveBytes bytes;
    };
    std::map<int,Point> index;
    bool seeking=false,sealed=false,rich=false;
    std::streampos firstOrder{};
    Trace firstTrace,firstData;
    fs::file_time_type stamp{};
    size_t cacheBytes=0;
    void remember(){
        const int frame=sim->game.frame;
        if(!seeking||!sealed||left||frame>=total||frame<200||
            (!index.empty()&&frame<index.rbegin()->first+200))return;
        Point c{input.tellg(),trace,dataTrace,{sim->book[0],sim->book[1]},sim->decisions,
            {counts[0],counts[1]},replaySignature(sim->game),packSave(sim->game,{})};
        cacheBytes+=c.bytes.size();
        index.emplace(frame,std::move(c));
        if(cacheBytes>48*1024*1024||index.size()>80){
            // Thin evenly so long matches retain anchors across the full timeline.
            bool keep=true;
            for(auto it=index.begin();it!=index.end();keep=!keep){
                if(keep)++it;
                else{cacheBytes-=it->second.bytes.size();it=index.erase(it);}
            }
        }
    }
    bool restore(int target,bool force=false){
        auto it=index.upper_bound(target);
        bool prior=it!=index.begin();
        if(prior)--it;
        if(!force&&target>=sim->game.frame&&(!prior||it->first<=sim->game.frame))return false;
        auto cfg=sim->cfg;
        std::unique_ptr<Match> recovered;
        auto position=firstOrder;
        if(prior){
            auto& saved=it->second;
            auto snapshot=unpackSave(saved.bytes);
            if(snapshot.game&&replaySignature(*snapshot.game)==saved.state){
                recovered=std::make_unique<Match>(cfg,std::move(*snapshot.game));
                position=saved.offset;
                for(int i=0;i<2;i++){recovered->book[i]=saved.book[i];counts[i]=saved.counts[i];}
                recovered->decisions=saved.decisions;
                trace=saved.orders;dataTrace=saved.frames;
            }
        }
        if(!recovered){
            recovered=std::make_unique<Match>(cfg);trace=firstTrace;dataTrace=firstData;
            counts[0]=counts[1]=0;
        }
        input.clear();input.seekg(position);
        must(bool(input),"invalid_recording","无法定位录像文件");
        sim=std::move(recovered);finished=waiting=false;stats=batch=nullptr;left=0;stateOffset=0;
        return true;
    }
    J next(){
        for(;;){
            auto mark=input.tellg();
            must(mark>=0&&std::uint64_t(mark)<(rich?maxFrameFile:maxJournal),"invalid_recording","录像读取失败或过大");
            std::string_view line;
            if(!lineIn(input,buffer,line)||input.eof()){
                input.clear();input.seekg(mark);return nullptr;
            }
            if(!line.empty()&&line.back()=='\r')line.remove_suffix(1);
            if(mark==std::streampos(0)&&line.starts_with("\xef\xbb\xbf"))line.remove_prefix(3);
            // Snapshots are annotations only. Hash every byte but never apply
            // exported state to the game. Replay is driven solely by orders.
            if(rich&&line.starts_with("{\"type\":\"frame\",")){
                dataTrace.update(line);dataTrace.update("\n");continue;
            }
            auto value=parseMessage(line);
            must(value.is_object(),"invalid_recording","录像行不是对象");
            if(mark==std::streampos(0)){
                must(!value.contains("observation"),"perspective_only","单方训练样本不能复演，请使用同局 .tfr 或全局 .jsonl");
                rich=value.value("format","")==frameFormat;
            }
            if(rich){
                const auto type=str(value,"type");
                if(type=="end"){
                    must(str(value,"data_trace")==dataTrace.hex(),"data_mismatch","数据日志校验失败");
                }else{
                    dataTrace.update(line);dataTrace.update("\n");
                    if(type=="frame"||type=="events")continue;
                }
                must(type=="header"||type=="decision"||type=="end","invalid_recording","未知的回放记录");
                auto raw=required(value,"record");
                must(raw.is_object()&&((type=="end")==raw.contains("end")),"invalid_recording","指令记录损坏");
                if(type!="end"){trace.update(raw.dump());trace.update("\n");}
                return raw;
            }
            if(!value.contains("end")){trace.update(line);trace.update("\n");}
            return value;
        }
    }
    explicit Impl(const fs::path& file):path(file),input(file,std::ios::binary){
        must(input.is_open(),"not_found","无法打开录像");
        header=next();firstOrder=input.tellg();firstTrace=trace;firstData=dataTrace;
        if(rich)buffer.resize(maxFrameLine+2);
        keys(header,{"format","version","config","labels","tick_rate","initial","precise_ground","native_plan","garrison_race","field_screen"});
        must(str(header,"format")==formatId&&(str(header,"version")==version||str(header,"version")==fixedVersion||str(header,"version")==priorVersion||str(header,"version")==blitzVersion||str(header,"version")==referenceVersion),"version","录像与引擎版本不匹配");
        auto& c=required(header,"config");
        if(flag(c,"human")){
            must(str(header,"version")==version||str(header,"version")==fixedVersion||str(header,"version")==priorVersion,"version","旧录像不支持玩家指令");
            keys(c,{"map","opponent","faction","enemy_faction","limit_seconds","starting_cash","blitz","human","mist","opening","policy"});
        }else keys(c,{"map","opponent","faction","enemy_faction","limit_seconds","starting_cash","blitz"});
        must(!c.contains("blitz")||str(header,"version")!=referenceVersion,"version","旧录像不支持巅峰决战");
        auto& labels=required(header,"labels");
        validateLabels(labels);
        for(int i=0;i<2;++i)names[i]=wide(labels[i].get<string>());
        Config config(c);
        config.fixedFunds=str(header,"version")!=version;
        if(config.fixedFunds){
            must(!c.contains("starting_cash"),"invalid_funds","旧版固定开局资金");
            config.openingCash=priorOpeningCash;
        }
        config.nativePlan=integer(header,"native_plan",0,Game::Aviation,0);
        must(!config.nativePlan||(config.level>=0&&!config.fixedFunds&&
             (config.opening=="standard"||config.opening=="protocols")),"invalid_recording","开局与对手类型不匹配");
        config.preciseGround=flag(header,"precise_ground",false)&&!config.fixedFunds;
        config.garrisonRace=flag(header,"garrison_race",false);
        config.fieldScreen=flag(header,"field_screen",false);
        must(!config.fieldScreen||(config.nativePlan&&config.level>=2&&config.garrisonRace&&!config.blitz&&!config.fixedFunds),
             "invalid_recording","前线警戒需要新版困难或不可能对手");
        must(!config.garrisonRace||!config.fixedFunds,"invalid_recording","旧版录像不支持分队驻军");
        config.classicPace=config.fixedFunds&&str(header,"version")!=fixedVersion;
        config.legacy=config.classicPace&&str(header,"version")!=priorVersion;
        sim=std::make_unique<Match>(config);
        total=sim->cfg.limit*ticksPerSecond;
        must(integer(header,"tick_rate",1,100)==ticksPerSecond&&str(header,"initial")==checksum(sim->game),
             "initial_mismatch","录像初始状态或时间步长不一致");
        // Probe the footer to give the timeline the actual duration on disk.
        // It is independently checked again at the end of simulation.
        std::ifstream tail(file,std::ios::binary|std::ios::ate);
        if(tail){
            auto len=std::min<std::streamoff>(tail.tellg(),4096);
            if(len>0){
                tail.seekg(-len,std::ios::end);
                string line;
                while(std::getline(tail,line))if(line.starts_with("{\"end\":")||line.starts_with("{\"data_trace\":")){
                    auto t=parseMessage(line);
                    if(rich)t=J(required(t,"record"));
                    total=integer(t.at("end"),"tick",0,total);sealed=true;stamp=fs::last_write_time(path);
                }
            }
        }
    }
    bool fetch(){
        J v=next();
        if(v.is_null()){
            HANDLE test=CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
            if(test!=INVALID_HANDLE_VALUE){CloseHandle(test);throw Issue("incomplete","录像缺少结束记录");}
            must(GetLastError()==ERROR_SHARING_VIOLATION,"incomplete","录像已不可用");
            waiting=true;return false;
        }
        waiting=false;
        if(v.contains("end")){
            keys(v,{"end","trace"});
            must(str(v,"trace")==trace.hex(),"trace_mismatch","录像指令校验不一致");
            stats=finalData(*sim);
            must(required(v,"end")==stats,"simulation_mismatch","模拟结果与录像不一致");
            must(input.peek()==std::char_traits<char>::eof(),"extra_data","录像结尾有多余数据");
            finished=true;total=sim->game.frame;return false;
        }
        keys(v,{"tick","ticks","actions","enemy_actions","results","enemy_results","states"});
        must(!sim->done()&&integer(v,"tick",0,sim->cfg.limit*ticksPerSecond)==sim->game.frame,"timeline_mismatch","指令时间不连续");
        left=integer(v,"ticks",1,maxAdvance);
        const auto& a=required(v,"actions");
        const auto& b=required(v,"enemy_actions");
        validateBatches(a,b,sim->cfg.human);
        must(sim->cfg.level==-1||b.empty(),"invalid_opponent","不能代替陪练发令");
        J r0,r1;
        sim->submit(a,b,r0,r1,redObservation);
        must(v.at("results")==r0&&v.at("enemy_results")==r1,"receipt_mismatch",
             "操作回执不一致，帧 "+std::to_string(sim->game.frame));
        must(v.at("states").is_string()&&v.at("states").get_ref<const string&>().size()<=16u*left,
             "invalid_recording","逐帧校验数据长度错误");
        counts[0]+=int(a.size());counts[1]+=int(b.size());
        batch=std::move(v);stateOffset=0;
        return true;
    }
    bool step(){
        auto& b=*sim;
        if(finished)return false;
        b.game.sounds.clear();
        if(!left&&!fetch())return false;
        b.game.tick();
        const auto& encoded=batch.at("states").get_ref<const string&>();
        if(stateOffset+16>encoded.size()||encoded.compare(stateOffset,16,std::format("{:016x}",replaySignature(b.game)))!=0)
            throw Issue("frame_mismatch","首次发现不同的模拟状态，帧 "+std::to_string(b.game.frame));
        stateOffset+=16;
        if(!--left||b.done()){
            must(stateOffset==encoded.size(),"invalid_recording","帧数和校验数据长度不符");
            if(!b.cfg.human||b.game.frame%b.cfg.decisionTicks()==0)b.identify();
            left=0;remember();
        }
        return true;
    }
};
Playback::Playback(const fs::path& path):impl(std::make_unique<Impl>(path)){}
Playback::~Playback()=default;
Game& Playback::game(){return impl->sim->game;}
std::wstring Playback::label(int side)const{return impl->names[side];}
bool Playback::tick(){
    bool advanced=impl->step();
    if(advanced&&!impl->left&&impl->sim->game.frame==impl->total)
        must(!impl->fetch(),"timeline_mismatch","结尾之后仍有指令");
    return advanced;
}
void Playback::enableSeeking(){impl->seeking=true;}
bool Playback::prepareSeek(int target){
    if(impl->sealed&&fs::last_write_time(impl->path)!=impl->stamp){
        impl=std::make_unique<Impl>(impl->path);enableSeeking();return true;
    }
    return impl->restore(target);
}
bool Playback::finished()const{return impl->finished;}
bool Playback::waiting()const{return impl->waiting;}
bool Playback::interrupted()const{return impl->finished&&!impl->sim->done();}
int Playback::commands(int side)const{return impl->counts[side];}
int Playback::duration()const{return impl->total;}
string Playback::report()const{
    auto result=impl->stats;
    result["ok"]=finished();
    result["verified_ticks"]=impl->sim->game.frame;
    return result.dump();
}
int verify(const fs::path& path)try{
    Playback replay(path);
    while(replay.tick()){}
    must(replay.finished(),"incomplete","当前录像仍在录制");
    std::cout<<replay.report()<<'\n';return 0;
}catch(const Issue& e){
    std::cout<<e.json().dump(-1,' ',false,J::error_handler_t::replace)<<'\n';return 1;
}catch(const std::exception&){
    std::cout<<"{\"ok\":false,\"error\":\"invalid_recording\"}\n";return 1;
}
