#include "match.hpp"
#include "pvp/lan.hpp"
#include <utility>
#include <boost/asio.hpp>
#include <boost/beast/core.hpp>
#include <boost/beast/http.hpp>
#include <boost/beast/websocket.hpp>
#include <charconv>
#include <chrono>
#include <csignal>
#include <iostream>
#ifdef _WIN32
#include <windows.h>
#endif

namespace forge::pvp {
namespace asio=boost::asio;
namespace beast=boost::beast;
namespace ws=beast::websocket;
namespace http=beast::http;
using tcp=asio::ip::tcp;
using Clock=std::chrono::steady_clock;
using EC=boost::system::error_code;
using namespace std::chrono_literals;

struct Options {
    std::string bind;
    int port=defaultPort,rooms=8;
    bool lan=false;
    unsigned parent=0;
    Options(int count,char** args){
        for(int i=1;i<count;++i){
            std::string_view opt=args[i];
            auto arg=[&]()->std::string_view{
                if(++i>=count)throw std::invalid_argument("missing option value");
                return args[i];
            };
            auto number=[&](int low,int high){
                auto value=arg();int result=0;auto end=value.data()+value.size();
                auto [p,ec]=std::from_chars(value.data(),end,result);
                if(ec!=std::errc{}||p!=end||result<low||result>high)throw std::invalid_argument("invalid number");
                return result;
            };
            if(opt=="--bind")bind=arg();
            else if(opt=="--port")port=number(0,65535);
            else if(opt=="--rooms")rooms=number(1,64);
            else if(opt=="--lan")lan=true;
#ifdef _WIN32
            else if(opt=="--parent")parent=unsigned(number(1,2147483647));
#endif
            else if(opt=="--help"){
                std::cout<<"TideforgeServer [--bind 127.0.0.1] [--port 39711] [--rooms 8] [--lan]\n"
                         <<"HTTP GET /health, game WebSocket /ws. Use a TLS reverse proxy for public play.\n";
                std::exit(0);
            }else throw std::invalid_argument("unknown option");
        }
        if(lan)rooms=1;
        if(bind.empty())bind=lan?"0.0.0.0":"127.0.0.1";
        if(parent&&!lan)throw std::invalid_argument("--parent requires --lan");
    }
};
struct Owner {
#ifdef _WIN32
    HANDLE process=nullptr,ready=nullptr,stop=nullptr;
    explicit Owner(unsigned pid){
        if(pid){
            process=OpenProcess(SYNCHRONIZE,FALSE,pid);
            ready=OpenEventW(EVENT_MODIFY_STATE,FALSE,lanEvent(pid,false).c_str());
            stop=OpenEventW(SYNCHRONIZE,FALSE,lanEvent(pid,true).c_str());
            if(!process||!ready||!stop)throw std::runtime_error("LAN client not available");
        }
    }
    void signal(){if(ready)SetEvent(ready);}
    bool closed()const{
        return process&&(WaitForSingleObject(process,0)!=WAIT_TIMEOUT||WaitForSingleObject(stop,0)!=WAIT_TIMEOUT);
    }
    ~Owner(){for(HANDLE h:{process,ready,stop})if(h)CloseHandle(h);}
#else
    explicit Owner(unsigned){}
    void signal(){}
    bool closed()const{return false;}
#endif
};

struct Listener;
struct Connection:std::enable_shared_from_this<Connection> {
    Listener& server;
    Peer id;
    ws::stream<tcp::socket> socket;
    beast::flat_buffer in{8192};
    http::request_parser<http::empty_body> request;
    http::response<http::string_body> response;
    std::deque<Bytes> out;
    Clock::time_point expires=Clock::now()+6s;
    bool open=false,dead=false,loopback;
    std::size_t queued=0;
    Connection(Listener& owner,Peer key,tcp::socket client,bool local):
        server(owner),id(key),socket(std::move(client)),loopback(local){}
    void begin();
    void read();
    void send(Bytes msg);
    void flush();
    void close();
};

struct Listener {
    asio::io_context io{1};
    tcp::acceptor acceptor{io};
    asio::steady_timer timer{io};
    asio::signal_set signals{io,SIGINT,SIGTERM};
    Options options;
    Owner owner;
    Host game;
    std::map<Peer,std::shared_ptr<Connection>> clients;
    Peer next=0;
    Clock::time_point tick=Clock::now(),quit{};
    explicit Listener(const Options& config):
        options(config),owner(config.parent),
        game(config.rooms,config.lan,[this](Peer peer,Bytes data){
            auto it=clients.find(peer);
            if(it!=clients.end())it->second->send(std::move(data));
        }){
        tcp::endpoint endpoint(asio::ip::make_address(config.bind),static_cast<unsigned short>(config.port));
        if(config.lan&&!endpoint.address().is_v4())throw std::invalid_argument("LAN mode requires IPv4");
        acceptor.open(endpoint.protocol());
#ifndef _WIN32
        acceptor.set_option(asio::socket_base::reuse_address(true));
#else
        BOOL exclusive=TRUE;
        setsockopt(acceptor.native_handle(),SOL_SOCKET,SO_EXCLUSIVEADDRUSE,reinterpret_cast<char*>(&exclusive),sizeof(exclusive));
#endif
        acceptor.bind(endpoint);
        acceptor.listen(64);
    }
    void accept(){
        acceptor.async_accept([this](EC ec,tcp::socket client){
            if(!ec&&clients.size()<std::size_t(options.rooms*2+16)){
                auto address=client.remote_endpoint(ec).address();
                bool allowed=!ec;
                if(options.lan&&allowed){
                    auto a=address.to_v4().to_bytes();
                    allowed=privateIp(a[0],a[1]);
                }
                if(allowed){
                    client.set_option(tcp::no_delay(true),ec);
                    auto key=++next;
                    auto c=std::make_shared<Connection>(*this,key,std::move(client),address.is_loopback());
                    clients.emplace(key,c);c->begin();
                }
            }
            if(acceptor.is_open())accept();
        });
    }
    void step(){
        auto now=Clock::now();
        if(owner.closed()&&quit==Clock::time_point{})quit=now+750ms;
        if(quit!=Clock::time_point{}&&now>=quit){io.stop();return;}
        for(auto it=clients.begin();it!=clients.end();){
            auto c=it->second;
            if(c->expires<now)c->close();
            if(c->dead){
                if(c->open)game.disconnected(it->first);
                it=clients.erase(it);
            }else ++it;
        }
        game.step();
        // Catch up short scheduling delays without running an unbounded
        // burst of simulation ticks after a sleeping machine wakes.
        tick=std::max(tick+50ms,now-100ms);
        timer.expires_at(tick);
        timer.async_wait([this](EC ec){if(!ec)step();});
    }
    void run(){
        signals.async_wait([this](EC,int){io.stop();});
        accept();step();owner.signal();
        std::cout<<"TIDEFORGE_READY "<<acceptor.local_endpoint().port()<<" rooms="<<options.rooms<<std::endl;
        io.run();
    }
};

void Connection::begin(){
    request.header_limit(4096);request.body_limit(0);
    http::async_read(socket.next_layer(),in,request,[self=shared_from_this()](EC ec,std::size_t){
        auto& c=*self;
        if(ec||c.dead){c.close();return;}
        auto& req=c.request.get();
        if(req.method()!=http::verb::get||req.target()!="/ws"||!ws::is_upgrade(req)){
            bool ok=req.method()==http::verb::get&&req.target()=="/health";
            c.response.version(11);c.response.result(ok?http::status::ok:http::status::not_found);
            c.response.set(http::field::content_type,"application/json");
            c.response.keep_alive(false);c.response.body()=ok?"{\"ok\":true}\n":"{}\n";
            c.response.prepare_payload();
            http::async_write(c.socket.next_layer(),c.response,[self](EC,std::size_t){self->close();});return;
        }
        c.socket.read_message_max(maxUpload);c.socket.binary(true);
        c.socket.async_accept(req,[self](EC error){
            auto& client=*self;
            if(error||client.dead){client.close();return;}
            client.open=true;
            client.server.game.connected(client.id,client.loopback);
            client.read();
        });
    });
}
void Connection::read(){
    expires=Clock::now()+15s;
    socket.async_read(in,[self=shared_from_this()](EC ec,std::size_t n){
        auto& c=*self;
        if(ec||c.dead||c.socket.got_text()||n>maxUpload){c.close();return;}
        auto* data=static_cast<const Byte*>(c.in.data().data());
        if(!c.server.game.receive(c.id,std::span<const Byte>{data,n})){c.close();return;}
        c.in.consume(n);
        if(!c.dead)c.read();
    });
}
void Connection::send(Bytes msg){
    if(dead)return;
    if(out.size()>=100||queued+msg.size()>maxDownload*2){close();return;}
    queued+=msg.size();out.push_back(std::move(msg));
    if(out.size()==1)flush();
}
void Connection::flush(){
    socket.async_write(asio::buffer(out.front()),[self=shared_from_this()](EC ec,std::size_t){
        auto& c=*self;
        if(ec||c.dead){c.close();return;}
        c.queued-=c.out.front().size();c.out.pop_front();
        if(!c.out.empty())c.flush();
    });
}
void Connection::close(){
    if(dead)return;
    dead=true;EC ignored;
    socket.next_layer().close(ignored);
}
}

int main(int argc,char** argv){
    try{
        forge::pvp::Options config(argc,argv);
        forge::pvp::Listener server(config);server.run();return 0;
    }catch(const std::exception& e){std::cerr<<"TideforgeServer: "<<e.what()<<std::endl;return 1;}
}
