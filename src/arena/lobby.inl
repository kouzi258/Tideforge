// The interactive local UI alone can ask a trusted Python interpreter to
// run a bot. The stdio server does not link this file or expose a launcher.
struct LocalMatch {
    HANDLE process=nullptr;
    fs::path folder;
    bool waiting=false;
    DWORD result=0;
    ~LocalMatch(){if(process)CloseHandle(process);}
    bool running(){
        if(!process)return false;
        if(WaitForSingleObject(process,0)==WAIT_TIMEOUT)return true;
        if(!GetExitCodeProcess(process,&result))result=1;
        CloseHandle(process);process=nullptr;return false;
    }
    static fs::path python(bool test){
        wchar_t value[32768]{};
        if(test){
            auto n=GetEnvironmentVariableW(L"TIDEFORGE_TEST_PYTHON",value,DWORD(std::size(value)));
            return n&&n<std::size(value)?fs::path(value):fs::path{};
        }
        // Look only on PATH, never prefer a launcher next to a supplied bot.
        auto n=GetEnvironmentVariableW(L"PATH",value,DWORD(std::size(value)));
        if(!n||n>=std::size(value))return {};
        std::wstring env=value;
        for(auto file:{L"python.exe",L"py.exe"}){
            auto size=SearchPathW(env.c_str(),file,nullptr,DWORD(std::size(value)),value,nullptr);
            if(size&&size<std::size(value))return value;
        }
        return {};
    }
    void launch(const fs::path& exe,const fs::path& root,const fs::path& dataRoot,const std::vector<wstring>& options){
        if(exe.empty()||dataRoot.empty()||!fs::is_regular_file(root/L"league.py"))throw std::runtime_error("interpreter or league.py unavailable");
        auto quote=[](const wstring& s){
            if(s.find(L'"')!=wstring::npos)throw std::runtime_error("invalid local argument");
            return L"\""+s+L"\"";
        };
        folder=dataRoot/std::format(L"Match-{}-{}",GetCurrentProcessId(),GetTickCount64());
        if(fs::exists(folder))throw std::runtime_error("duplicate match directory");
        wstring line=quote(exe.wstring())+(exe.filename()==L"py.exe"?L" -3":L"")+
            L" -I -B -X utf8 -u "+quote((root/L"league.py").wstring());
        for(auto& opt:options)line+=L" "+quote(opt);
        line+=L" --run-dir "+quote(folder.wstring());
        STARTUPINFOW info{};info.cb=sizeof(info);info.dwFlags=STARTF_USESHOWWINDOW;info.wShowWindow=SW_HIDE;
        PROCESS_INFORMATION session{};
        if(!CreateProcessW(exe.c_str(),line.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,root.c_str(),&info,&session))
            throw std::runtime_error("Python could not start");
        CloseHandle(session.hThread);process=session.hProcess;
        waiting=true;result=0;
    }
    fs::path recording()const{
        std::error_code ec;
        for(fs::directory_iterator it(folder,ec),end;!ec&&it!=end;it.increment(ec)){
            if(it->path().extension()!=L".tfr"||!it->is_regular_file(ec))continue;
            std::ifstream f(it->path(),std::ios::binary);
            std::string header;
            if(std::getline(f,header)&&!f.eof())return it->path();
        }
        return {};
    }
};
struct Lobby {
    enum Key { LeftBot,RightBot,LeftFile,RightFile,Native,External,LeftForce,RightForce,MapSmall,MapLarge,
               Time,Funds,EditCash,Dataset,Blitz,Begin,Back,Demo,Latest,Open,Guide,Report,HelmReview,Recordings,Exit };
    struct Entry {Rect box;Key action;};
    bool active=false,external=false,large=false,dataset=false,blitz=false;
    int left=0,right=1,level=4,limit=2,opening=minOpeningCash;
    bool editing=false;
    wstring digits;
    void finishFunds(bool commit=true){
        if(commit&&!digits.empty())opening=bound(std::stoi(digits),minOpeningCash,maxOpeningCash);
        editing=false;digits.clear();
    }
    bool enterFunds(SDL_Keycode key){
        if(blitz||busy())return false;
        int digit=key>=SDLK_0&&key<=SDLK_9?int(key-SDLK_0):key==SDLK_KP_0?0:
                  key>=SDLK_KP_1&&key<=SDLK_KP_9?int(key-SDLK_KP_1)+1:-1;
        if(digit>=0){
            editing=true;
            if(digits.size()<5)digits+=wchar_t(L'0'+digit);
            return true;
        }
        if(!editing)return false;
        if(key==SDLK_ESCAPE){finishFunds(false);return true;}
        if(key==SDLK_BACKSPACE){if(!digits.empty())digits.pop_back();return true;}
        if(key==SDLK_RETURN||key==SDLK_KP_ENTER){finishFunds();return true;}
        return false;
    }
    static constexpr int funds[]={4000,4500,5000,6500,8000,10000,15000,25000,35000,50000};
    bool gale[2]{false,true};
    fs::path custom[2];
    std::vector<Entry> keys;
    LocalMatch runner;
    wstring error;
    static constexpr int seconds[]={300,600,900,1800};
    static constexpr const wchar_t* bots[]={L"Breaker",L"rush",L"harbor",L"student",L"starter",L"Roller",L"Nomad",L"Drifter",L"Phoenix",L"Helm"};
    static constexpr const wchar_t* labels[]={L"破阵    /    侧翼与追击",L"疾潮    /    抢攻",L"远港    /    重火力",L"学徒    /    模仿学习",L"新兵    /    最小示例",
        L"铁辙    /    收车反冲锋",L"远帆    /    迁址双基地",L"游弋    /    海上搜捕测试",L"归潮    /    守矿与重建",L"领航    /    侦察与应变"};
    static_assert(std::size(bots)==std::size(labels));
    static constexpr int scriptCount=int(std::size(bots));
    static constexpr int blitzFirstScript=8; // Phoenix and Helm both support the joint opening.
    static constexpr const wchar_t* styles[]={L"练习    /    慢速出击",L"标准    /    常规扩张",L"强敌    /    持续前压",L"不可能    /    原版",L"不可能    /    全力",L"不可能    /    开局强攻"};
    static constexpr const wchar_t* ids[]={L"practice",L"standard",L"hard",L"impossible",L"impossible_full",L"impossible_attack"};
    static_assert(std::size(styles)==std::size(ids));
    wstring player(int s)const{
        if(s&&!external){
            if(blitz&&level==1)return L"标准    /    均衡推进";
            return styles[level];
        }
        auto index=s?right:left;
        if(blitz&&index<3){
            constexpr const wchar_t* elite[]={L"破阵    /    装甲包抄",L"疾潮    /    闪击突袭",L"远港    /    舰空压制"};
            return elite[index];
        }
        return index<scriptCount?labels[index]:shortName(custom[s].stem().wstring())+L"    /    自选";
    }
    wstring script(int s)const{
        auto index=s?right:left;
        return index<scriptCount?bots[index]:custom[s].wstring();
    }
    void submit(bool test){
        if(runner.running()||runner.waiting)return;
        auto py=LocalMatch::python(test);
        if(py.empty()){error=L"未找到 Python。请使用带 Python 3.10 或更高版本的环境启动游戏。";return;}
        std::vector<wstring> args{external?L"duel":L"play",L"--bot",script(0),
            external?L"--rival":L"--opponent",external?script(1):ids[level],
            L"--faction",gale[0]?L"gale":L"seawall",L"--enemy-faction",gale[1]?L"gale":L"seawall",
            L"--map",large?L"strait":L"bay",L"--seconds",num(test?20:seconds[limit])};
        if(!blitz){args.push_back(L"--cash");args.push_back(num(opening));}
        if(script(0)==L"Phoenix"||script(0)==L"Helm"||(external&&(script(1)==L"Phoenix"||script(1)==L"Helm"))){
            args.push_back(L"--ticks");args.push_back(L"2");
        }
        if(blitz)args.push_back(L"--blitz");
        if(dataset)args.push_back(L"--dataset");
        try{
            runner.launch(py,arenaFolder(),test?fs::current_path()/L"launcher-check":arena::replayRoot(),args);
            error.clear();
        }catch(const std::exception&){error=L"无法启动联赛。请检查 Python 路径、游戏目录和录像目录权限。";}
    }
    void rotate(int side){
        if(side&&!external)level=(level+1)%int(std::size(ids));
        else{
            int& i=side?right:left;
            i=(i+1)%(scriptCount+int(!custom[side].empty()));
            if(blitz&&i>=3&&i<blitzFirstScript)i=blitzFirstScript;
        }
    }
    void file(SDL_Window* win,int side){
        auto path=chooseFile(win,arenaFolder()/L"bots",true);
        if(!path.empty()){
            custom[side]=path;
            (side?right:left)=scriptCount;
            if(side)external=true;
        }
    }
    bool busy()const{return runner.waiting||runner.process;}
    void draw(App& display){
        auto& art=display.art;float w=display.w(),h=display.h();
        keys.clear();
        art.fill({0,0,w,h},0x031019,.76f);
        float x=(w-836)*.5f,y=(h-674)*.5f;
        Rect card{x,y,836,674};
        art.fill(card,0x091a25,.995f,12);art.stroke(card,0x3a6170,1,1,12);
        art.fill({x+28,y+31,5,30},gold,1,2);
        art.text(L"AI 竞技场",{x+47,y+19,228,50},27,paper,true);

        auto button=[&](Key key,Rect box,const wstring& label,bool activeItem=false,RGB accent=cyan,bool allowed=true){
            bool over=box.contains(display.mouse)&&allowed;
            auto tone=activeItem&&allowed?accent:over?0x244759:0x132d3b;
            art.fill(box,tone,allowed?1.f:.48f,5);
            art.stroke(box,activeItem&&allowed?accent:over?cyan:trim,1,.9f,5);
            art.text(label,box,16,allowed?(activeItem?0x091721:paper):0x84969d,true,Align::Center);
            if(allowed)keys.push_back({box,key});
        };
        button(HelmReview,{x+190,y+22,112,42},L"领航复盘");
        button(Guide,{x+312,y+22,112,42},L"接入指南");
        button(Report,{x+434,y+22,112,42},blitz?L"决战战报":L"破阵战报");
        button(Recordings,{x+556,y+22,108,42},L"录像目录");
        button(Back,{x+673,y+22,134,42},L"返回观战   Esc");
        for(int s=0;s<2;++s){
            float col=x+29+398*s;
            auto color=ownerColor(s);
            Rect face{col,y+92,380,239};
            art.fill(face,0x0d2430,1,8);
            art.gradient({col,y+92,380,100},color,color,.14f,0);
            art.fill({col,y+92,380,3},color,.9f);
            art.text(s?L"红方   /   东":L"蓝方   /   西",{col+17,y+105,150,31},18,color,true);
            if(s){
                button(Native,{col+164,y+104,99,35},L"内置陪练",!external,color);
                button(External,{col+271,y+104,92,35},L"脚本",external,color);
            }else art.text(L"挑战者",{col+198,y+105,161,31},15,paper,true,Align::Right);
            button(s?RightBot:LeftBot,{col+17,y+152,346,47},player(s)+L"     ›");
            button(s?RightForce:LeftForce,{col+17,y+211,346,43},gale[s]?L"岚翼联邦     /     切换阵营":L"海堤工业     /     切换阵营");
            button(s?RightFile:LeftFile,{col+17,y+266,346,45},L"选择本地 .py 脚本",false,color);
        }
        if(blitz)art.text(L"双方无限资金与电力",{x+30,y+350,336,29},16,paper,true);
        else{
            wstring value=editing?(digits.empty()?wstring(L"输入金额"):digits+L"▏"):num(opening);
            button(EditCash,{x+29,y+339,244,42},L"双方开局资金    "+value,editing);
            button(Funds,{x+281,y+339,91,42},L"预设   ›");
        }
        button(Blitz,{x+390,y+339,417,42},blitz?L"巅峰决战   ·   满编三军 / 无限资源    ›":L"标准遭遇战   ·   切换巅峰决战    ›",blitz);
        button(MapSmall,{x+29,y+390,167,46},L"断潮湾",!large);
        button(MapLarge,{x+205,y+390,167,46},L"双岬海峡",large);
        button(Time,{x+390,y+390,184,46},L"限时   "+num(seconds[limit]/60)+L" 分钟    ›");
        button(Dataset,{x+583,y+390,224,46},dataset?L"训练轨迹     开":L"训练轨迹     关",dataset);
        art.text(editing?L"输入 4,000 至 50,000 的整数。Enter 确认，Esc 放弃修改。":error.empty()?L"仅运行你信任的脚本。Python 程序拥有当前账户的本机权限。":error,
                 {x+30,y+451,779,37},15,error.empty()?gold:danger,true);
        art.text(L"领航与归潮每 0.1 秒检查战况。双方独立视野，自动保存录像。点击名称换选手。",{x+30,y+482,779,30},14,subtle);
        button(Begin,{x+29,y+530,778,55},runner.waiting?L"正在启动比赛…":busy()?L"本局仍在推演":L"开赛并观战     Enter",true,cyan,!busy());
        button(Demo,{x+29,y+603,182,43},blitz?L"巅峰精选    /    4 场":L"精选对局    /    13 场");
        button(Latest,{x+221,y+603,185,43},L"最近录像");
        button(Open,{x+416,y+603,186,43},L"打开回放");
        button(Exit,{x+612,y+603,195,43},L"退出竞技场");
    }
};
