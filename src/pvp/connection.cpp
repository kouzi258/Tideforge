#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <iphlpapi.h>
#include <winhttp.h>
#include "connection.hpp"
#include "lan.hpp"
#include <atomic>
#include <condition_variable>
#include <filesystem>
#include <mutex>
#include <thread>

namespace forge::pvp {
std::string utf8(std::wstring_view text){
    int n=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,text.data(),int(text.size()),nullptr,0,nullptr,nullptr);
    std::string result(n,0);
    if(n)WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,text.data(),int(text.size()),result.data(),n,nullptr,nullptr);
    return result;
}
std::wstring wide(std::string_view text){
    int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,text.data(),int(text.size()),nullptr,0);
    std::wstring result(n,0);
    if(n)MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,text.data(),int(text.size()),result.data(),n);
    return result;
}
std::wstring Address::url()const{
    return std::wstring(tls?L"wss://":L"ws://")+(host.find(L':')==host.npos?host:L"["+host+L"]")+
        (port==(tls?443:80)?L"":L":"+std::to_wstring(port))+path;
}
std::optional<Address> address(std::wstring_view raw){
    while(!raw.empty()&&raw.front()==L' ')raw.remove_prefix(1);
    while(!raw.empty()&&raw.back()==L' ')raw.remove_suffix(1);
    if(raw.empty()||raw.size()>240)return {};
    Address result;
    bool secure=raw.starts_with(L"wss://")||raw.starts_with(L"https://");
    bool plain=raw.starts_with(L"ws://")||raw.starts_with(L"http://");
    if(secure||plain)raw.remove_prefix(raw.find(L"://")+3);
    auto path=raw.find(L'/');
    if(path!=raw.npos){
        if(raw.substr(path).size()>1)result.path=raw.substr(path);
        raw=raw.substr(0,path);
    }
    constexpr std::wstring_view basic=L"0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ.-";
    if(result.path.find_first_not_of(std::wstring(basic)+L"/_~")!=raw.npos)return {};
    bool ipv6=raw.starts_with(L"[");
    if(ipv6){
        auto close=raw.find(L']');if(close==raw.npos)return {};
        result.host=raw.substr(1,close-1);raw.remove_prefix(close+1);
        IN6_ADDR ip{};
        if(InetPtonW(AF_INET6,result.host.c_str(),&ip)!=1)return {};
    }else{
        result.host=raw.substr(0,raw.find(L':'));raw.remove_prefix(result.host.size());
        if(result.host.empty()||result.host.find_first_not_of(basic)!=raw.npos)return {};
    }
    IN_ADDR ip{};
    bool numeric=ipv6||InetPtonW(AF_INET,result.host.c_str(),&ip)==1;
    result.tls=secure||(!plain&&!numeric&&result.host!=L"localhost"&&!result.host.ends_with(L".local"));
    result.port=result.tls?443:plain?80:defaultPort;
    if(!raw.empty()){
        if(raw.front()!=L':'||raw.size()<2||raw.size()>6)return {};
        int n=0;
        for(auto ch:raw.substr(1)){
            if(ch<L'0'||ch>L'9')return {};
            n=n*10+(ch-L'0');
        }
        if(n<1||n>65535)return {};
        result.port=n;
    }
    return result;
}
std::vector<std::wstring> localAddresses(){
    ULONG bytes=16384;
    std::vector<Byte> buffer(bytes);
    auto scan=[&](){
        return GetAdaptersAddresses(AF_INET,GAA_FLAG_SKIP_MULTICAST|GAA_FLAG_SKIP_DNS_SERVER|GAA_FLAG_SKIP_ANYCAST,
            nullptr,reinterpret_cast<IP_ADAPTER_ADDRESSES*>(buffer.data()),&bytes);
    };
    auto status=scan();
    if(status==ERROR_BUFFER_OVERFLOW&&bytes<1024*1024){buffer.resize(bytes);status=scan();}
    std::vector<std::wstring> result;
    if(status==NO_ERROR){
        auto* head=reinterpret_cast<IP_ADAPTER_ADDRESSES*>(buffer.data());
        for(auto* a=head;a;a=a->Next)if(a->OperStatus==IfOperStatusUp&&a->IfType!=IF_TYPE_SOFTWARE_LOOPBACK){
            for(auto* u=a->FirstUnicastAddress;u;u=u->Next){
                auto* addr=reinterpret_cast<sockaddr_in*>(u->Address.lpSockaddr);
                if(!addr||addr->sin_family!=AF_INET)continue;
                auto& ip=addr->sin_addr;
                if(!privateIp(ip.S_un.S_un_b.s_b1,ip.S_un.S_un_b.s_b2))continue;
                wchar_t text[48]{};
                if(InetNtopW(AF_INET,&ip,text,48))result.emplace_back(text);
            }
        }
    }
    if(result.empty())result.emplace_back(L"127.0.0.1");
    return result;
}

namespace {
// The last helper allows a final result to reach its guest before exiting.
// Poll its process handle on the UI thread so a quick re-host doesn't reset
// a stop event or race the previous listener for the same port.
struct ClosingHost {
    HANDLE process=nullptr;
    ~ClosingHost(){if(process)CloseHandle(process);}
    bool running(){
        if(!process)return false;
        if(WaitForSingleObject(process,0)==WAIT_TIMEOUT)return true;
        CloseHandle(process);process=nullptr;return false;
    }
} closing;
}
struct LanHost::Impl {
    HANDLE process=nullptr,ready=nullptr,stop=nullptr;
    ~Impl(){
        if(stop)SetEvent(stop);
        for(auto h:{ready,stop})if(h)CloseHandle(h);
        if(process){
            if(closing.process)CloseHandle(closing.process);
            closing.process=process;
        }
    }
};
LanHost::LanHost():impl(std::make_unique<Impl>()){}
LanHost::~LanHost()=default;
bool LanHost::start(){
    if(closing.running())return true;
    wchar_t file[32768]{};auto n=GetModuleFileNameW(nullptr,file,32768);
    if(n==0||n>=32768)return false;
    auto folder=std::filesystem::path(file).parent_path();
    auto binary=folder/L"TideforgeServer.exe";
    auto pid=GetCurrentProcessId();
    impl->ready=CreateEventW(nullptr,TRUE,FALSE,lanEvent(pid,false).c_str());
    impl->stop=CreateEventW(nullptr,TRUE,FALSE,lanEvent(pid,true).c_str());
    if(!impl->ready||!impl->stop)return false;
    ResetEvent(impl->ready);ResetEvent(impl->stop);
    // The executable and all arguments come from this installation.
    // An invitation or remote packet can never choose a program to run.
    std::wstring cmd=L"\""+binary.wstring()+L"\" --lan --parent "+std::to_wstring(pid);
    STARTUPINFOW startup{};startup.cb=sizeof(startup);
    PROCESS_INFORMATION info{};
    if(!CreateProcessW(binary.c_str(),cmd.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,folder.c_str(),&startup,&info))return false;
    CloseHandle(info.hThread);impl->process=info.hProcess;
    return true;
}
int LanHost::status(){
    if(!impl->process&&!start())return -1;
    if(!impl->process)return 0;
    if(WaitForSingleObject(impl->process,0)!=WAIT_TIMEOUT)return -1;
    return WaitForSingleObject(impl->ready,0)==WAIT_OBJECT_0?1:0;
}

struct Socket::Pipe {
    mutable std::mutex lock;
    std::condition_variable changed;
    std::deque<Bytes> inbox,outbox;
    std::size_t buffered=0;
    std::atomic<bool> quit{false};
    std::atomic<int> failure{0};
    void fail(int code){
        {
            std::scoped_lock guard(lock);
            int ok=0;failure.compare_exchange_strong(ok,code?code:-1);
            quit=true;
        }
        changed.notify_all();
    }
};
Socket::Socket(Address url,Bytes hello):pipe(std::make_shared<Pipe>()){
    pipe->outbox.push_back(std::move(hello));
    std::thread(work,pipe,std::move(url)).detach();
}
Socket::~Socket(){
    {std::scoped_lock guard(pipe->lock);pipe->quit=true;}
    pipe->changed.notify_all();
}
int Socket::error()const{return pipe->failure.load();}
bool Socket::send(Bytes message){
    std::scoped_lock guard(pipe->lock);
    if(pipe->quit||pipe->outbox.size()>=128||message.size()>maxUpload)return false;
    pipe->outbox.push_back(std::move(message));pipe->changed.notify_one();
    return true;
}
std::deque<Bytes> Socket::drain(){
    std::scoped_lock guard(pipe->lock);
    std::deque<Bytes> result;result.swap(pipe->inbox);pipe->buffered=0;
    return result;
}
namespace {
struct Internet {
    HINTERNET handle=nullptr;
    ~Internet(){if(handle)WinHttpCloseHandle(handle);}
};
}
void Socket::work(std::shared_ptr<Pipe> state,Address url){
    auto fail=[&](){state->fail(int(GetLastError()));};
    Internet session{WinHttpOpen(L"Tideforge/0.11.8",WINHTTP_ACCESS_TYPE_NO_PROXY,nullptr,nullptr,0)};
    if(!session.handle){fail();return;}
    WinHttpSetTimeouts(session.handle,4500,4500,4500,6500);
    DWORD redirects=WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
    WinHttpSetOption(session.handle,WINHTTP_OPTION_REDIRECT_POLICY,&redirects,sizeof(redirects));
    Internet connection{WinHttpConnect(session.handle,url.host.c_str(),INTERNET_PORT(url.port),0)};
    if(!connection.handle){fail();return;}
    Internet request{WinHttpOpenRequest(connection.handle,L"GET",url.path.c_str(),nullptr,nullptr,nullptr,url.tls?WINHTTP_FLAG_SECURE:0)};
    if(!request.handle||!WinHttpSetOption(request.handle,WINHTTP_OPTION_UPGRADE_TO_WEB_SOCKET,nullptr,0)||
       !WinHttpSendRequest(request.handle,nullptr,0,nullptr,0,0,0)||!WinHttpReceiveResponse(request.handle,nullptr)){
        fail();return;
    }
    DWORD code=0,size=sizeof(code);
    if(!WinHttpQueryHeaders(request.handle,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,nullptr,&code,&size,nullptr)||code!=101){
        state->fail(int(code));return;
    }
    Internet socket{WinHttpWebSocketCompleteUpgrade(request.handle,0)};
    if(!socket.handle){fail();return;}
    WinHttpCloseHandle(request.handle);request.handle=nullptr;
    DWORD timeout=1500;WinHttpSetOption(socket.handle,WINHTTP_OPTION_WEB_SOCKET_CLOSE_TIMEOUT,&timeout,sizeof(timeout));
    if(state->quit)return;
    std::thread writer([state,h=socket.handle](){
        for(;;){
            Bytes data;
            {
                std::unique_lock guard(state->lock);
                state->changed.wait(guard,[&](){return state->quit||!state->outbox.empty();});
                if(state->failure||state->outbox.empty())break;
                data=std::move(state->outbox.front());state->outbox.pop_front();
            }
            auto err=WinHttpWebSocketSend(h,WINHTTP_WEB_SOCKET_BINARY_MESSAGE_BUFFER_TYPE,data.data(),DWORD(data.size()));
            if(err){state->fail(int(err));break;}
        }
        WinHttpWebSocketClose(h,WINHTTP_WEB_SOCKET_SUCCESS_CLOSE_STATUS,nullptr,0);
    });
    std::array<Byte,16384> buffer;
    Bytes message;
    while(!state->quit){
        DWORD n=0;WINHTTP_WEB_SOCKET_BUFFER_TYPE type{};
        auto err=WinHttpWebSocketReceive(socket.handle,buffer.data(),DWORD(buffer.size()),&n,&type);
        if(err||(type!=WINHTTP_WEB_SOCKET_BINARY_FRAGMENT_BUFFER_TYPE&&type!=WINHTTP_WEB_SOCKET_BINARY_MESSAGE_BUFFER_TYPE)){
            state->fail(int(err));break;
        }
        if(message.size()+n>maxDownload){state->fail(-2);break;}
        message.insert(message.end(),buffer.begin(),buffer.begin()+n);
        if(type==WINHTTP_WEB_SOCKET_BINARY_MESSAGE_BUFFER_TYPE){
            std::unique_lock guard(state->lock);
            if(state->inbox.size()>=256||state->buffered+message.size()>4*maxDownload){
                guard.unlock();state->fail(-2);break;
            }
            state->buffered+=message.size();state->inbox.push_back(std::move(message));message.clear();
        }
    }
    writer.join();
}
}
