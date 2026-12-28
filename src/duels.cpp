#include "app.hpp"
#include <windows.h>
#include <shellapi.h>
#include <cstdlib>
#include <sstream>

namespace forge {
namespace fs=std::filesystem;
namespace {
// Look next to the game (or above an out-of-tree build/Release) only.
// The save, working directory and replay headers do not specify executables.
fs::path policyFiles(bool test){
    if(test){
        std::wstring dir(GetEnvironmentVariableW(L"TIDEFORGE_TEST_ARENA",nullptr,0),L'\0');
        if(!dir.empty()){
            dir.resize(GetEnvironmentVariableW(L"TIDEFORGE_TEST_ARENA",dir.data(),DWORD(dir.size())));
            if(fs::is_regular_file(fs::path(dir)/L"sdk/worker.py"))return dir;
        }
    }
    const auto raw=SDL_GetBasePath();
    if(!raw)return {};
    auto base=fs::path(reinterpret_cast<const char8_t*>(raw));
    if(!base.has_filename())base=base.parent_path();
    if(fs::is_regular_file(base/L"arena/sdk/worker.py"))return base/L"arena";
    if(base.parent_path().filename()==L"build")return base.parent_path().parent_path()/L"arena";
    return {};
}
fs::path policyPython(bool test){
    auto env=[](const wchar_t* key){
        std::wstring value(GetEnvironmentVariableW(key,nullptr,0),L'\0');
        if(!value.empty())value.resize(GetEnvironmentVariableW(key,value.data(),DWORD(value.size())));
        return value;
    };
    if(test)if(auto exe=env(L"TIDEFORGE_TEST_PYTHON");!exe.empty())return exe;
    std::wistringstream list(env(L"PATH"));
    for(std::wstring part;std::getline(list,part,L';');){
        if(part.size()>=2&&part.front()==L'"'&&part.back()==L'"')part=part.substr(1,part.size()-2);
        auto dir=fs::path(part);
        if(!dir.is_absolute()||dir.wstring().find(L"Microsoft\\WindowsApps")!=std::wstring::npos)continue;
        std::error_code ec;auto exe=dir/L"python.exe";
        if(fs::is_regular_file(exe,ec))return exe;
    }
    return {};
}
}
fs::path App::playerFolder()const{
    auto root=testing?saveRoot.parent_path()/L"Players":arena::playerRoot();
    if(study&&!root.empty()){
        if(testing)root=saveRoot.parent_path().parent_path().parent_path()/L"Players";
        root=root/L"Studies"/study->key;
        if(rivalMode!=arena::Rival::Helm||sim().joint||sim().blitz||fullProtocols)root/=L"Other";
    }
    return root;
}
void App::closeDuel(){
    if(!duel)return;
    duel->finish();
    if(duel->failed())matchError=L"本局录像未能完整保存，请检查录像目录和磁盘空间。";
    duel.reset();
}
bool App::launchDuel(const fs::path& fromSave,std::string_view botState){
    auto& g=sim();
    if(g.drill||campaign)return true;
    if(g.legacy){
        if(autoRecord){matchError=L"旧版存档没有开局指令，续局无法录像";message(matchError,4);}
        return true;
    }
    g.noExhibition=rivalMode==arena::Rival::Full;
    bool policy=arena::script(rivalMode);
    if((testing&&!liveTesting)||(!autoRecord&&!policy))return true;
    try{
        auto files=policy?policyFiles(testing):fs::path{};
        if(study&&rivalMode==arena::Rival::Helm&&!files.empty())files=files/L"study"/study->key;
        duel=std::make_unique<arena::LiveMatch>(g,rivalMode,fullProtocols,autoRecord,playerFolder(),
                 files,policy?policyPython(testing):fs::path{},fromSave,botState);
        if(duel->failed()){
            matchError=fromSave.empty()?L"录像写入失败，本局将继续":L"存档指令缺失或不匹配，续局无法录像";
            message(matchError,4);
        }
        return true;
    }catch(...){
        if(!policy){
            matchError=L"无法创建录像，本局将继续";message(matchError,4);
            return true;
        }
        matchError=L"脚本对手启动失败，请检查 Python 3.10+ 和 arena 目录。";
        page=Page::Menu;front=FrontPanel::Root;menuCursor=0;
        selected.clear();dialog(Overlay::None);layout();return false;
    }
}
void App::openPlayerFolder(){
    if(testing)return;
    auto dir=playerFolder();
    std::error_code ec;fs::create_directories(dir,ec);
    if(ec||INT_PTR(ShellExecuteW(nullptr,L"open",dir.c_str(),nullptr,nullptr,SW_SHOWNORMAL))<=32)
        matchError=L"无法打开录像目录";
}
void App::openReview(bool current){
    auto path=current&&duel?duel->path():arena::latestPlayer(playerFolder());
    if(!path.empty())path.replace_extension(L".review.html");
    std::error_code ec;
    if(!path.empty()&&fs::is_regular_file(path,ec)){
        if(testing||INT_PTR(ShellExecuteW(nullptr,L"open",path.c_str(),nullptr,nullptr,SW_SHOWNORMAL))>32)return;
    }
    matchError=L"没有可用战报，请先开启录像并完成或退出一局。";
    if(current)message(matchError,3);
}
void App::watchPlayer(bool current){
    auto path=current&&duel?duel->path():arena::latestPlayer(playerFolder());
    if(path.empty()){matchError=L"还没有实战录像。开启录像后，打一局并返回主菜单即可观看。";return;}
    if(current){
        closeDuel();page=Page::Menu;front=FrontPanel::Root;menuCursor=1;
        selected.clear();dialog(Overlay::None);layout();
    }
    matchError.clear();watchRequested=true;watchLog=std::move(path);
}
}
