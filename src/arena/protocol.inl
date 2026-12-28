constexpr auto currentProtocol="2026-07-28";
constexpr auto legacyProtocol="2025-11-25";
constexpr auto metaVersion="io.modelcontextprotocol/protocolVersion";
const J capabilities={{"tools",{{"listChanged",false}}},{"resources",{{"subscribe",false},{"listChanged",false}}}};
const J serverInfo={{"name","tideforge-arena"},{"version",version},{"title","铸潮 · AI 竞技场"}};
J failure(const J& id,int code,const string& msg,const J& data=nullptr){
    J error={{"code",code},{"message",msg}};
    if(!data.is_null())error["data"]=data;
    return {{"jsonrpc","2.0"},{"id",id},{"error",std::move(error)}};
}
struct Protocol {
    Session session;
    bool initialized=false;
    J handle(const J& q){
        if(!q.is_object()||!q.contains("jsonrpc")||q["jsonrpc"]!="2.0"||
           !q.contains("method")||!q["method"].is_string())return failure(nullptr,-32600,"Invalid Request");
        if(!q.contains("id"))return nullptr; // Notifications never have a response.
        const auto& id=q["id"];
        if(!id.is_string()&&!id.is_number_integer())return failure(nullptr,-32600,"Invalid Request");
        try{
            auto method=str(q,"method");
            const auto& args=q.contains("params")?q["params"]:J::object();
            if(!args.is_object())return failure(id,-32602,"Expected an object");
            string v;
            if(args.contains("_meta")){
                auto& meta=args["_meta"];
                if(!meta.is_object())return failure(id,-32602,"Invalid metadata");
                v=str(meta,metaVersion,"");
            }
            bool modern=v==currentProtocol||method=="server/discover";
            const J supported=J::array({currentProtocol});
            if(!v.empty()&&v!=currentProtocol)
                return failure(id,-32022,"Unsupported protocol version",{{"supported",supported},{"requested",v}});
            auto result=[&](J data){
                if(modern)data["resultType"]="complete";
                return J{{"jsonrpc","2.0"},{"id",id},{"result",std::move(data)}};
            };
            if(method=="server/discover"){
                return result({{"supportedVersions",supported},{"capabilities",capabilities},{"instructions",instructions},
                               {"ttlMs",60000},{"cacheScope","private"},{"_meta",{{"io.modelcontextprotocol/serverInfo",serverInfo}}}});
            }
            if(method=="initialize"){
                auto requested=str(args,"protocolVersion");
                if(requested!="2024-11-05"&&requested!="2025-03-26"&&requested!="2025-06-18")requested=legacyProtocol;
                initialized=true;
                return result({{"protocolVersion",requested},{"capabilities",capabilities},{"serverInfo",serverInfo},{"instructions",instructions}});
            }
            if(method=="ping")return result(J::object());
            if(!modern&&!initialized)return failure(id,-32002,"Initialize this stdio session first");
            if(method=="tools/list")return result({{"tools",manifest()}});
            if(method=="tools/call"){
                auto tool=str(args,"name");
                bool valid=false;
                static const J tools=manifest();
                for(auto& item:tools)if(item.at("name")==tool){valid=true;break;}
                if(!valid)return failure(id,-32602,"Unknown tool");
                const auto& input=args.contains("arguments")?args["arguments"]:J::object();
                if(!input.is_object())return failure(id,-32602,"Expected arguments object");
                auto out=session.invoke(tool.substr(6),input,false);
                auto content=J::array({{{"type","text"},{"text",out.dump()}}});
                return result({{"isError",!out.value("ok",false)},{"content",std::move(content)},{"structuredContent",std::move(out)}});
            }
            if(method=="resources/list"){
                auto list=J::array();
                for(auto& r:resources)list.push_back({{"uri",string("tideforge://")+r.key},{"name",r.name},{"mimeType",r.type}});
                return result({{"resources",std::move(list)}});
            }
            if(method=="resources/templates/list")return result({{"resourceTemplates",J::array()}});
            if(method=="resources/read"){
                auto uri=str(args,"uri");
                for(auto& r:resources){
                    auto match=string("tideforge://")+r.key;
                    if(uri==match||uri==match+"/"){
                        auto data=r.text?string(r.text):dataFor(r.key).dump();
                        J entry={{"uri",uri},{"mimeType",r.type},{"text",std::move(data)}};
                        return result({{"contents",J::array({std::move(entry)})}});
                    }
                }
                return failure(id,-32002,"Resource not found",{{"uri",uri}});
            }
            return failure(id,-32601,"Method not found");
        }catch(const Issue& e){return failure(id,-32602,e.what());}
         catch(const std::exception&){return failure(id,-32603,"Internal error");}
    }
    J request(const J& q,bool engine){
        if(!engine)return handle(q);
        keys(q,{"op","args"});
        return session.invoke(str(q,"op"),q.value("args",J::object()),true);
    }
};
int run(int argc,wchar_t** argv)try{
    std::wstring_view mode=argc>=2?argv[1]:L"";
    bool engine=mode==L"--engine";
    if((mode==L"--export"||mode==L"--check")&&argc==3)return exportData(argv[2],mode==L"--check")?0:1;
    if(mode==L"--verify-replay"&&argc==3)return verify(argv[2]);
    if(mode==L"--replay-at"&&argc>=4&&argc<=5)
        return replayAt(argv[2],utf8(argv[3]),argc==5?utf8(argv[4]):"0");
    if(mode==L"--replay-data"&&argc>=3&&argc<=5)
        return replayData(argv[2],argc>=4?utf8(argv[3]):"world",argc==5?utf8(argv[4]):"1");
    if(mode==L"--print-config"||mode==L"--print-codex"){
        std::wstring module(32768,0);
        auto count=GetModuleFileNameW(nullptr,module.data(),DWORD(module.size()));
        if(!count||count>=module.size())return 1;
        module.resize(count);
        if(mode==L"--print-codex"){
            std::cout<<"[mcp_servers.tideforge]\ncommand = "<<J(utf8(module)).dump()<<"\nargs = []\n";return 0;
        }
        J server={{"command",utf8(module)},{"args",J::array()}};
        std::cout<<J{{"mcpServers",{{"tideforge",server}}}}.dump(2)<<'\n';return 0;
    }
    bool dirFlag=(engine||mode==L"--stdio")&&argc==4&&std::wstring_view(argv[2])==L"--record-dir";
    if((argc>2&&!dirFlag)||(argc==2&&!engine&&mode!=L"--stdio")){
        std::cerr<<"TideforgeMCP [--stdio [--record-dir DIR] | --engine [--record-dir DIR] | --verify-replay FILE | --replay-data FILE [world|blue|red] [stride] | --replay-at FILE TICK [history] | --print-config | --print-codex | --export DIR | --check DIR]\n";
        return mode==L"--help"?0:2;
    }
    _setmode(_fileno(stdin),_O_BINARY);
    _setmode(_fileno(stdout),_O_BINARY);
    std::ios::sync_with_stdio(false);std::cin.tie(nullptr);
    Protocol protocol;
    if(dirFlag)protocol.session.recordPath=fs::absolute(argv[3]);
    std::vector<char> buffer(maxLine+2);
    while(std::cout){
        J response;
        try{
            std::string_view line;
            if(!lineIn(std::cin,buffer,line))break;
            auto q=parseMessage(line);
            response=protocol.request(q,engine);
        }catch(const Issue& e){
            response=engine?e.json():failure(nullptr,-32600,e.what());
        }catch(const J::exception&){
            response=engine?J{{"ok",false},{"error","parse_error"}}:failure(nullptr,-32700,"Parse error");
        }
        if(!response.is_null())std::cout<<response.dump(-1,' ',false,J::error_handler_t::replace)<<'\n'<<std::flush;
    }
    return 0;
}catch(const std::exception& e){
    std::cerr<<"TideforgeMCP: "<<e.what()<<"\n";return 1;
}
