// Wire protocol shared with sdk/referee.py. Both the interpreter and policy
// are selected by the installed client, never by a journal or opponent action.
struct WinPipe {
    HANDLE handle=nullptr;
    WinPipe()=default;
    WinPipe(const WinPipe&)=delete;
    ~WinPipe(){reset();}
    void reset(){if(handle&&handle!=INVALID_HANDLE_VALUE)CloseHandle(handle);handle=nullptr;}
};
struct DuelBot {
    WinPipe process,in,out;
    std::string buffer;
    J prior;
    ~DuelBot(){
        in.reset();out.reset();
        if(process.handle&&WaitForSingleObject(process.handle,150)==WAIT_TIMEOUT){
            TerminateProcess(process.handle,1);WaitForSingleObject(process.handle,350);
        }
    }
    void start(const fs::path& exe,const fs::path& root,const string& policy){
        must(policy=="Breaker"||policy=="Phoenix"||policy=="Helm"||policy=="rush"||policy=="harbor","unsupported_policy");
        auto worker=root/L"sdk/worker.py",script=root/L"bots"/(wide(policy)+L".py");
        must(fs::is_regular_file(exe)&&fs::is_regular_file(worker)&&fs::is_regular_file(script),"bot_unavailable");
        SECURITY_ATTRIBUTES sa{sizeof(SECURITY_ATTRIBUTES),nullptr,TRUE};
        WinPipe childIn,childOut,err;
        err.handle=CreateFileW(L"NUL",GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,&sa,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
        must(err.handle!=INVALID_HANDLE_VALUE&&CreatePipe(&childIn.handle,&in.handle,&sa,2*1024*1024)&&
             CreatePipe(&out.handle,&childOut.handle,&sa,512*1024),"pipe_error");
        must(SetHandleInformation(in.handle,HANDLE_FLAG_INHERIT,0)&&SetHandleInformation(out.handle,HANDLE_FLAG_INHERIT,0),"pipe_error");
        STARTUPINFOEXW si{};si.StartupInfo.cb=sizeof(si);
        si.StartupInfo.dwFlags=STARTF_USESTDHANDLES|STARTF_USESHOWWINDOW;
        si.StartupInfo.hStdInput=childIn.handle;si.StartupInfo.hStdOutput=childOut.handle;
        si.StartupInfo.hStdError=err.handle;si.StartupInfo.wShowWindow=SW_HIDE;
        SIZE_T bytes=0;
        InitializeProcThreadAttributeList(nullptr,1,0,&bytes);
        std::vector<std::byte> attributes(bytes);
        si.lpAttributeList=reinterpret_cast<PPROC_THREAD_ATTRIBUTE_LIST>(attributes.data());
        must(InitializeProcThreadAttributeList(si.lpAttributeList,1,0,&bytes)!=0,"pipe_error");
        auto quote=[](const fs::path& p){return L"\""+p.wstring()+L"\"";};
        std::wstring command=quote(exe)+(exe.filename()==L"py.exe"?L" -3":L"")+
            L" -I -B -X utf8 -u "+quote(worker)+L" "+quote(script)+L" --desktop";
        HANDLE allowed[]={childIn.handle,childOut.handle,err.handle};
        PROCESS_INFORMATION procInfo{};
        auto ok=UpdateProcThreadAttribute(si.lpAttributeList,0,PROC_THREAD_ATTRIBUTE_HANDLE_LIST,allowed,sizeof(allowed),nullptr,nullptr)&&
                CreateProcessW(exe.c_str(),command.data(),nullptr,nullptr,TRUE,CREATE_NO_WINDOW|EXTENDED_STARTUPINFO_PRESENT,
                               nullptr,root.c_str(),&si.StartupInfo,&procInfo);
        DeleteProcThreadAttributeList(si.lpAttributeList);
        must(ok,"bot_launch");
        process.handle=procInfo.hProcess;CloseHandle(procInfo.hThread);
        childIn.reset();childOut.reset();
        must(flag(receive(GetTickCount64()+6000),"ready"),"bot_start");
    }
    void send(const J& msg){
        auto line=msg.dump();line+='\n';
        DWORD sent=0;
        must(line.size()<2*1024*1024&&WriteFile(in.handle,line.data(),DWORD(line.size()),&sent,nullptr)&&sent==line.size(),"bot_send");
    }
    J receive(ULONGLONG until){
        for(;;){
            auto nl=buffer.find('\n');
            if(nl!=string::npos){
                auto r=parseMessage(std::string_view(buffer).substr(0,nl));
                buffer.erase(0,nl+1);return r;
            }
            DWORD bytes=0;
            must(buffer.size()<384*1024&&GetTickCount64()<until&&
                PeekNamedPipe(out.handle,nullptr,0,nullptr,&bytes,nullptr),"bot_timeout");
            if(bytes==0){
                must(WaitForSingleObject(process.handle,0)==WAIT_TIMEOUT,"bot_exit");
                Sleep(1);continue;
            }
            char part[16384];DWORD got=0;
            must(ReadFile(out.handle,part,std::min<DWORD>(bytes,sizeof(part)),&got,nullptr)&&got,"bot_read");
            buffer.append(part,got);
        }
    }
    J saveState(){
        send({{"desktop","checkpoint"}});
        return receive(GetTickCount64()+3000).at("saved");
    }
    void loadState(Match& m,const J& data){
        auto obs=m.observe(1,"full");J ctx=J::object();
        for(auto k:{"side","faction","enemy_faction","map","home","enemy_home","mines","blitz"})
            if(obs.contains(k))ctx[k]=obs.at(k);
        send({{"desktop","restore"},{"saved",data},{"context",std::move(ctx)}});
        must(flag(receive(GetTickCount64()+3000),"restored"),"bot_restore");
    }
    J ordersFor(Match& m){
        auto obs=m.observe(1,"full");
        if(!prior.is_null())obs["results"]=prior;
        auto until=GetTickCount64()+3000;
        send(obs);
        for(int n=0;n<=32;++n){
            auto reply=receive(until);
            if(reply.contains("actions")){
                auto& a=reply.at("actions");validateBatches(J::array(),a);
                return a;
            }
            auto op=str(reply,"query");auto args=required(reply,"args");
            must(n<32&&args.is_object()&&!args.contains("side")&&!args.contains("match"),"bot_query");
            for(auto it=args.begin();it!=args.end();)if(it->is_null())it=args.erase(it);else ++it;
            try{
                auto res=seatQuery(m,1,op,args);
                if(op=="sites")send({{"value",res.at("sites")}});
                else send({{"value",std::move(res)}});
            }catch(const Issue& e){send({{"error",e.what()}});}
        }
        throw Issue("bot_queries","查询次数超过限制");
    }
};
