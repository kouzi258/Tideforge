#pragma once
#include "game.hpp"
#include <bit>
#include <cstring>
#include <limits>
#include <memory>
#include <stdexcept>
#include <type_traits>

namespace forge::pvp {
using Byte=std::uint8_t;
using Bytes=std::vector<Byte>;
using U32=std::uint32_t;
inline constexpr U32 version=0x54460101;
inline constexpr std::size_t maxUpload=4096,maxState=2*1024*1024,maxDownload=maxState+65536;
inline constexpr int defaultPort=39711, maxGroup=256, maxId=50000;
inline constexpr int chatLimit=120, nameLimit=12;
inline constexpr std::string_view alphabet="23456789ABCDEFGHJKLMNPQRSTUVWXYZ";
enum class Msg {
    Create,Join,Resume,Ready,Input,Say,Surrender,Leave,Ping,
    Room,Start,Frame,Text,Result,Error,Pong,Countdown,Waiting
};
enum class Error { Version,Invalid,Full,Missing,Started,Expired,Busy,Slow,LocalOnly,Rate,Refused };
enum class Finish { Decided,Conceded,Disconnected,Limit };
struct Invalid:std::runtime_error{Invalid():std::runtime_error("invalid game packet"){}};
inline void require(bool valid){if(!valid)throw Invalid();}
static_assert(sizeof(int)==4&&sizeof(unsigned)==4&&std::numeric_limits<float>::is_iec559&&sizeof(float)==4);
static_assert(std::endian::native==std::endian::little);

// Every field has an explicit wire type. Never transfer pointers, wstrings,
// native structure padding, file names, command lines, save files or JSON.
struct Writer {
    static constexpr bool writing=true;
    Bytes data;
    Writer()=default;
    explicit Writer(Msg type){(*this)(version,type);}
    void raw(const void* p,std::size_t size){
        if(!size)return;
        require(size<=maxDownload&&data.size()<=maxDownload-size);
        auto n=data.size();data.resize(n+size);std::memcpy(data.data()+n,p,size);
    }
    void put(bool n){data.push_back(n?1:0);}
    void put(Byte n){data.push_back(n);}
    void put(int n){raw(&n,4);}
    void put(unsigned n){raw(&n,4);}
    void put(float n){raw(&n,4);}
    void put(P p){put(p.x);put(p.z);}
    template<class T> requires std::is_enum_v<T> void put(T t){put(Byte(t));}
    void put(std::string_view s){put(U32(s.size()));raw(s.data(),s.size());}
    void put(const char* s){put(std::string_view(s));}
    template<class... T> void operator()(const T&...x){(put(x),...);}
    Bytes finish(){return std::move(data);}
};
struct Reader {
    static constexpr bool writing=false;
    std::span<const Byte> data;
    explicit Reader(std::span<const Byte> buf):data(buf){}
    void raw(void* p,std::size_t n){
        require(n<=data.size());if(n)std::memcpy(p,data.data(),n);data=data.subspan(n);
    }
    void get(Byte& n){raw(&n,1);}
    void get(bool& n){Byte v;get(v);require(v<=1);n=v!=0;}
    void get(int& n){raw(&n,4);}
    void get(unsigned& n){raw(&n,4);}
    void get(float& n){raw(&n,4);require(std::isfinite(n)&&std::abs(n)<1.e8f);}
    void get(P& p){get(p.x);get(p.z);require(std::abs(p.x)<=4096&&std::abs(p.z)<=4096);}
    template<class T> requires std::is_enum_v<T> void get(T& t){Byte v;get(v);t=T(v);}
    void get(std::string& s){U32 n;get(n);require(n<=1024&&n<=data.size());s.assign(reinterpret_cast<const char*>(data.data()),n);data=data.subspan(n);}
    template<class... T> void operator()(T&...x){(get(x),...);}
    Msg header(){U32 ver;Msg type;(*this)(ver,type);require(ver==version);return type;}
    void done()const{require(data.empty());}
};
template<class... T> inline Bytes packet(Msg type,const T&... values){
    Writer w(type);w(values...);return w.finish();
}
inline bool validCode(std::string_view code){
    return code.size()==6&&code.find_first_not_of(alphabet)==std::string_view::npos;
}
inline bool validText(std::string_view s,int limit){
    bool body=false;
    for(std::size_t i=0;i<s.size();){
        if(--limit<0)return false;
        unsigned c=Byte(s[i++]);
        if(c>=0x80){
            if(c<0xc2||c>0xf4)return false;
            int n=c<0xe0?1:c<0xf0?2:3;
            unsigned min=n==1?128:n==2?2048:65536;
            c&=0x7f>>(n+1);
            for(int j=0;j<n;++j){
                if(i==s.size()||(Byte(s[i])&0xc0)!=0x80)return false;
                c=(c<<6)|(Byte(s[i++])&63);
            }
            if(c<min||c>0x10ffff||(c>=0xd800&&c<=0xdfff))return false;
        }
        if(c<32||(c>=127&&c<=159)||c==0x061c||c==0xfeff||
           (c>=0x200b&&c<=0x200f)||(c>=0x2028&&c<=0x202e)||(c>=0x2060&&c<=0x206f))return false;
        if(c!=' '&&c!=0x3000&&c!=0xa0)body=true;
    }
    return body;
}
struct Settings {
    bool large=false;
    int cash=minOpeningCash;
    template<class IO>void wire(IO& io){io(large,cash);require(cash>=minOpeningCash&&cash<=maxOpeningCash);}
    std::unique_ptr<Game> make(Faction home,Faction away)const{
        auto g=std::make_unique<Game>(-1,true,false,false,large,false,false,home,away);
        g->fundOpening(cash);
        g->begin();
        return g;
    }
};
struct Player {
    std::string name;
    Faction faction=Faction::Seawall;
    bool ready=false,connected=false;
    template<class IO>void wire(IO& io){
        io(name,faction,ready,connected);
        require((name.empty()||validText(name,nameLimit))&&faction<=Faction::Gale);
    }
};
struct RoomInfo {
    std::string code,token;
    int seat=0;
    Settings rules;
    Player players[2];
    template<class IO>void wire(IO& io){
        io(code,token,seat);require(validCode(code)&&token.size()==32&&seat>=0&&seat<=1);
        rules.wire(io);
        for(auto& p:players)p.wire(io);
    }
};
}
