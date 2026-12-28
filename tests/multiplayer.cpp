#define SDL_MAIN_HANDLED
#include "app.hpp"
#include <SDL3/SDL_main.h>
#include <windows.h>
#include <objbase.h>
#include <iostream>
#include <stdexcept>

using namespace forge;
using namespace forge::pvp;
namespace {
void check(bool result,const char* what){if(!result)throw std::runtime_error(what);}
void tap(App& a,SDL_Keycode k){a.key(k,true,false);a.key(k,false,false);}
void chord(App& a,SDL_Keycode mod,SDL_Keycode k){
    a.key(mod,true,false);tap(a,k);a.key(mod,false,false);
}
void click(App& a,Op op,int data=-1){
    a.render();
    for(auto& b:a.buttons)if(b.op==op&&(data==-1||data==b.a)){
        a.move(b.rect.center());a.click(SDL_BUTTON_LEFT,false);a.release(SDL_BUTTON_LEFT);return;
    }
    throw std::runtime_error("missing menu control "+std::to_string(int(op)));
}
void sendText(App& a,const char* text){
    SDL_Event e{};e.type=SDL_EVENT_TEXT_INPUT;e.text.text=text;a.event(e);
}
void shot(App& a,const char* tag){
    if(SDL_getenv("TIDEFORGE_HUD_CAPTURE"))a.capture(std::string(tag)+".png");
}
void diagnose(App& a){
    if(a.online)std::cerr<<"phase="<<int(a.online->phase)<<" frame="<<a.sim().frame
        <<" ack="<<a.online->ack<<" winner="<<a.sim().winner<<" reason="<<int(a.online->reason)
        <<" notice="<<utf8(a.online->notice)<<" toast="<<utf8(a.toast)<<'\n';
}
void exercise(App& a,App& b,std::string server,bool large,bool assault){
    bool lan=server=="--lan";
    auto until=[&](auto condition,const char* msg,unsigned ms=10000){
        auto deadline=SDL_GetTicks()+ms;
        while(!condition()){
            if(SDL_GetTicks()>deadline)throw std::runtime_error(msg);
            a.update(.01f);b.update(.01f);
            for(auto* p:{&a,&b})if(p->online&&p->online->error&&p->online->phase==Phase::Setup)
                throw std::runtime_error("unexpected setup error: "+utf8(p->online->notice));
            SDL_PumpEvents();SDL_Delay(10);
        }
    };
    check(address(L"wss://example.invalid")->url()==L"wss://example.invalid/ws","default TLS route");
    check(address(L"192.168.0.5")->port==39711,"LAN port");
    check(!address(L"file://bad")&&!address(L"ws://a:99999/")&&!address(L"wss://user:pass@example.org"),"invalid host");
    a.autoRecord=true;a.rivalMode=arena::Rival::Helm;a.largeMap=true;a.startFunds=8000;
    a.edges=b.edges=false;
    shot(a,"main-menu");tap(a,SDLK_P);click(b,Op::Online);
    check(a.online&&b.online,"root shortcuts");
    click(a,Op::NetField,int(Field::Name));sendText(a,"北港");
    click(b,Op::NetField,int(Field::Name));sendText(b,"星帆");
    click(b,Op::NetFaction,1);
    if(large)click(a,Op::NetMap,1);
    if(!lan){click(a,Op::NetField,int(Field::Endpoint));sendText(a,server.c_str());}
    shot(a,"pvp-setup");
    click(a,lan?Op::NetHost:Op::NetCreate);
    until([&]{return a.online->phase==Phase::Lobby;},"create");
    auto invite=a.online->invitation();
    if(lan)check(a.online->host&&a.online->host->status()==1,"host helper not running");
    b.editOnline(Field::Name);b.onlineText(utf8(invite),true);
    check(b.online->code==wide(a.online->room.code)&&b.online->name==L"星帆","pasting an invitation should preserve the name");
    click(b,Op::NetJoin);
    until([&]{return b.online->phase==Phase::Lobby&&a.online->room.players[1].connected;},"join");
    check(a.online->room.seat==0&&b.online->room.seat==1&&b.online->room.rules.cash==8000,"wrong guest or rules");
    check(b.online->room.rules.large==large,"map did not reach guest");
    tap(b,SDLK_RETURN);sendText(b,"准备好了，海湾见！");
    tap(b,SDLK_RETURN);
    until([&]{return !a.online->lines.empty();},"chat");
    check(a.online->lines.back().text==L"准备好了，海湾见！","UTF-8 chat");
    click(a,Op::NetReady);shot(a,"pvp-room");click(b,Op::NetReady);
    until([&]{return a.page==Page::Match&&b.page==Page::Match;},"start");
    for(auto* p:{&a,&b}){
        check(p->current()&&p->current()->kind==K::MCV&&p->current()->side==0,"local base auto-selection");
        check((p->view.center.x>0)==(p==&b),"east player's viewpoint");
        check(!p->sim().first(1,K::MCV)&&!p->duel&&!p->lesson&&p->sim().difficulty==-1,"fog or bot leaked");
        tap(*p,SDLK_F);
    }
    tap(b,SDLK_O);check(b.chatting(),"chat shortcut");
    auto quiet=b.quiet;auto seq=b.online->sequence;
    tap(b,SDLK_M);tap(b,SDLK_B);tap(b,SDLK_Q);tap(b,SDLK_F2);tap(b,SDLK_SPACE);
    check(b.quiet==quiet&&b.online->sequence==seq&&!b.popup(),"typing triggered a hotkey");
    sendText(b,"东侧已展开。");shot(b,"pvp-chat");
    tap(b,SDLK_RETURN);
    until([&]{return a.online->lines.size()>=2;},"battle chat");
    check(!b.chatting(),"Enter did not release chat focus");
    tap(a,SDLK_SPACE);tap(a,SDLK_F2);check(a.overlay==Overlay::Pause,"save during PvP");
    tap(a,SDLK_F1);check(a.overlay==Overlay::Help,"F1 in the online menu");
    tap(a,SDLK_ESCAPE);check(a.overlay==Overlay::Pause,"back to the online menu");
    shot(a,"pvp-menu");b.focused=false;
    until([&]{return a.sim().first(0,K::Base)&&b.sim().first(0,K::Base);},"paused or unfocused stopped server");
    b.focused=true;tap(a,SDLK_ESCAPE);
    for(auto* p:{&a,&b}){
        tap(*p,SDLK_B);tap(*p,SDLK_Q);
        chord(*p,SDLK_LCTRL,SDLK_BACKSPACE);
        tap(*p,SDLK_E);tap(*p,SDLK_RETURN);
        check(p->mode==Mode::Site&&p->placement==K::Barracks,"immediate cancel, train and plan");
        auto& g=p->sim();auto core=g.first(0,K::Base)->p;
        auto point=World::invalid;
        for(int d=6;d<19&&point==World::invalid;++d)for(int i=-d;i<=d;i++){
            auto q=core+P{float(i),float(d)*(p==&a?-1.f:1.f)};
            if(g.site(0,K::Barracks,q).empty()&&p->battlefieldAt(p->view.project(q))){point=q;break;}
        }
        check(point!=World::invalid,"no building location");
        p->move(p->view.project(point));p->click(SDL_BUTTON_LEFT,false);p->release(SDL_BUTTON_LEFT);
        check(p->sites.size()==1,"pre-placement");
        tap(*p,SDLK_F2);chord(*p,SDLK_LCTRL,SDLK_1);
    }
    until([&]{return a.online->pending.empty()&&b.online->pending.empty();},"server acknowledgement");
    shot(b,"pvp-east");
    for(auto* p:{&a,&b}){
        check(p->sim().sides[0].cash==8000-rule(K::Barracks).cost,"wrong refund");
        check(p->sim().first(0,K::Rifle)->groups==1,"group did not persist");
    }
    until([&]{return a.sim().first(0,K::Barracks)!=nullptr;},"predicted auto build",18500);
    auto fresh=a.sim().first(0,K::Barracks)->id;
    check(!a.online->pending.empty()&&!a.inputs().rally(fresh,a.sim().arena.bases[0]),
        "must not send orders using a temporary id before server acknowledgement");
    until([&]{return a.sim().built(0,K::Barracks)&&b.sim().built(0,K::Barracks);},"auto build",10000);
    check(a.inputs().rally(a.sim().first(0,K::Barracks)->id,a.sim().arena.bases[0]),"rally failed after acknowledgement");
    for(auto* p:{&a,&b}){
        tap(*p,SDLK_I);chord(*p,SDLK_LSHIFT,SDLK_Q);
        chord(*p,SDLK_LCTRL,SDLK_BACKSPACE);
    }
    until([&]{return a.online->pending.empty()&&b.online->pending.empty();},"batch ack");
    for(auto* p:{&a,&b})check(p->sim().first(0,K::Barracks)->queue.size()==4,"batch state");
    // Simulate a dropped transport. The other client must wait rather
    // than advancing a second independent simulation.
    b.online->socket=std::make_unique<Socket>(*address(L"127.0.0.1:1"),packet(Msg::Ping,0u));
    until([&]{return a.online->waiting>0;},"disconnect not observed");
    auto frame=a.sim().frame;shot(a,"pvp-reconnect");
    until([&]{return !a.online->waiting&&!b.online->recovering&&b.sim().frame>frame;},"reconnect",19000);
    check(b.sim().first(0,K::Barracks)&&b.online->room.players[1].faction==Faction::Gale,"lost east base after reconnect");
    check(b.sim().count(0,K::Rifle,true)==8&&b.sim().first(0,K::Rifle)->groups==1,"training or group lost after reconnect");
    tap(b,SDLK_SPACE);click(b,Op::NetYield);tap(b,SDLK_RETURN);
    // Let east settle. Drop the west transport before that screen has read
    // the result. A bare room update used to strand west on a frozen map.
    auto settlement=SDL_GetTicks()+6000;
    while(b.overlay!=Overlay::End){
        check(SDL_GetTicks()<settlement,"surrender was not settled");
        b.update(.01f);SDL_PumpEvents();SDL_Delay(10);
    }
    a.online->socket=std::make_unique<Socket>(*address(L"127.0.0.1:1"),packet(Msg::Ping,0u));
    until([&]{return a.overlay==Overlay::End&&b.overlay==Overlay::End;},"lost result after reconnect",19000);
    check(a.sim().winner==0&&b.sim().winner==1,"opposite outcomes");
    shot(a,"pvp-won");
    tap(a,SDLK_RETURN);tap(b,SDLK_RETURN);
    b.online->socket=std::make_unique<Socket>(*address(L"127.0.0.1:1"),packet(Msg::Ping,0u));
    until([&]{return b.online->recovering;},"lobby disconnect");
    until([&]{return !b.online->recovering&&a.online->room.players[1].connected;},"lobby reconnect",19000);
    check(b.page==Page::Menu&&b.online->phase==Phase::Lobby,"reconnect must not reopen a dismissed result");
    click(a,Op::NetReady);click(b,Op::NetReady);
    until([&]{return a.page==Page::Match&&b.page==Page::Match;},"rematch");
    check(a.online->ack==0&&a.sim().frame<30&&b.sim().first(0,K::MCV),"stale game");
    tap(a,SDLK_F);
    until([&]{return a.sim().built(0,K::Base);},"second deployment");
    if(assault){
        auto point=[](App& p,XY dest,int button){
            p.move(dest);p.click(button,false);p.release(button);
        };
        // Move the west garrison away from the attack route, then order
        // the east player across the fog using normal minimap controls.
        auto home=a.sim().arena.bases[0];tap(a,SDLK_F2);a.render();
        a.key(SDLK_LALT,true,false);
        point(a,a.miniPoint(home+P{0,-30}),SDL_BUTTON_RIGHT);
        a.key(SDLK_LALT,false,false);
        tap(b,SDLK_F2);tap(b,SDLK_A);b.render();
        point(b,b.miniPoint(home),SDL_BUTTON_LEFT);
        check(!b.sim().first(1,K::Base)&&b.mode==Mode::Normal,"advance across fog");
        until([&]{return b.sim().first(1,K::Base)!=nullptr;},"east did not scout the west base",90000);
        auto* target=b.sim().first(1,K::Base);
        b.setView(target->p+P{4,0},22);tap(b,SDLK_F2);b.render();
        point(b,b.view.project(target->p),SDL_BUTTON_RIGHT);
        until([&]{return b.sim().first(1,K::Base)&&b.sim().first(1,K::Base)->ratio()<.93f;},"focused fire",20000);
        shot(b,"pvp-assault");
    }else{
        tap(a,SDLK_DELETE);a.move(a.view.project(a.sim().first(0,K::Base)->p));
        a.click(SDL_BUTTON_LEFT,false);a.release(SDL_BUTTON_LEFT);
    }
    until([&]{return a.overlay==Overlay::End&&b.overlay==Overlay::End;},"rematch result",assault?70000:10000);
    check(a.online->phase==Phase::Done&&b.online->phase==Phase::Done&&
          a.sim().winner==1&&b.sim().winner==0&&b.online->reason==Finish::Decided,"last building lost");
    b.online->socket=std::make_unique<Socket>(*address(L"127.0.0.1:1"),packet(Msg::Ping,0u));
    until([&]{return !b.online->socket;},"post-game transport closed");
    check(b.online->phase==Phase::Done&&b.overlay==Overlay::End&&!b.online->recovering,
        "losing the host after the result must preserve debrief");
    tap(a,SDLK_ESCAPE);tap(b,SDLK_ESCAPE);
    if(lan){
        click(a,Op::NetHost);
        until([&]{return a.online->phase==Phase::Lobby;},"start another LAN room immediately");
        tap(a,SDLK_ESCAPE);
    }
    tap(a,SDLK_ESCAPE);tap(b,SDLK_ESCAPE);
    check(!a.online&&!b.online&&a.front==FrontPanel::Root&&b.front==FrontPanel::Root,"leave room");
    check(a.rivalMode==arena::Rival::Helm&&a.autoRecord&&a.largeMap&&a.startFunds==8000&&!a.duel,"solo preferences changed");
}
}
int main(int argc,char** argv){
    if(argc<2)return 2;
    SDL_SetMainReady();CoInitializeEx(nullptr,COINIT_MULTITHREADED);
    if(!SDL_Init(SDL_INIT_VIDEO|SDL_INIT_EVENTS))return 1;
    auto* w=SDL_CreateWindow("Player integration",argc>2?1120:1440,argc>2?700:900,SDL_WINDOW_HIDDEN);
    if(!w)return 2;
    int rc=0;
    try{
        int x=0,y=0;SDL_GetWindowSizeInPixels(w,&x,&y);
        Renderer display(SDL_GetPointerProperty(SDL_GetWindowProperties(w),SDL_PROP_WINDOW_WIN32_HWND_POINTER,nullptr),x,y);
        App a(display,w,true),b(display,w,true);
        try{exercise(a,b,argv[1],argc>2&&std::string_view(argv[2])=="--large",
                     argc>2&&std::string_view(argv[2])=="--assault");}
        catch(...){diagnose(a);diagnose(b);throw;}
        std::cout<<"Two desktop players passed.\n";
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';rc=1;}
    SDL_DestroyWindow(w);SDL_Quit();CoUninitialize();return rc;
}
