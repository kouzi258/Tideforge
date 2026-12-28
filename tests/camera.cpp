#define SDL_MAIN_HANDLED
#include "app.hpp"
#include <SDL3/SDL_main.h>
#include <windows.h>
#include <objbase.h>
#include <iostream>
#include <stdexcept>

using namespace forge;
namespace {
void exercise(SDL_Window* window){
    int x=0,y=0;SDL_GetWindowSizeInPixels(window,&x,&y);
    auto* hwnd=SDL_GetPointerProperty(SDL_GetWindowProperties(window),SDL_PROP_WINDOW_WIN32_HWND_POINTER,nullptr);
    Renderer output(hwnd,x,y);
    App app(output,window,true);
    app.largeMap=true;app.start();
    int w=0,h=0;SDL_GetWindowSize(window,&w,&h);
    auto motion=[&](float mx,float my){
        SDL_Event event{};
        event.type=SDL_EVENT_MOUSE_MOTION;event.motion.windowID=SDL_GetWindowID(window);
        event.motion.x=mx;event.motion.y=my;
        app.event(event);
    };
    int errors=0;
    auto check=[&](bool ok,const char* why){
        if(!ok){std::cerr<<"FAIL "<<w<<"x"<<h<<": "<<why<<"\n";++errors;}
    };
    auto verify=[&](float mx,float my,int right,int down,const char* name){
        app.setView({},22);
        motion(mx,my);
        for(int i=0;i<12;++i)app.update(1.f/60.f);
        P delta=app.view.center;
        auto dir=[](float d){return d>.01f?1:d<-.01f?-1:0;};
        if(dir(delta.x)!=right||dir(delta.z)!=down)std::cerr<<"Mouse ("<<mx<<","<<my<<") camera delta ("<<delta.x<<","<<delta.z<<") ";
        check(dir(delta.x)==right&&dir(delta.z)==down,name);
    };
    verify(float(w-1),h*.5f,1,0,"right window edge did not scroll");
    verify(0,h*.5f,-1,0,"left edge");
    verify(w*.5f,0,0,-1,"top window edge");
    verify(w*.5f,float(h-1),0,1,"bottom edge");
    for(int dx:{-1,1})for(int dz:{-1,1})verify(dx<0?1.f:w-2.f,dz<0?1.f:h-2.f,dx,dz,"corner");
    verify((app.view.area.right()-2)*w/app.w(),h*.5f,0,0,"production panel seam");
    verify(w*.5f,(app.view.area.y+2)*h/app.h(),0,0,"top bar seam");
    verify(w-6.f,h*.5f,1,0,"right edge inset");
    verify(w*.5f,h*.5f,0,0,"interior");
    verify(w-42.f,h*.5f,0,0,"production controls");
    verify(67.f,h-45.f,0,0,"minimap");
    app.edges=false;verify(w-1.f,0,0,0,"disabled");
    app.edges=true;app.drag=Drag::Select;verify(0,1,0,0,"selection drag conflict");
    app.drag=Drag::Pan;app.anchor={0,0};app.panAt={};verify(0,0,0,0,"middle-drag conflict");
    app.drag=Drag::None;app.dialog(Overlay::Pause);verify(0,1,0,0,"pause");
    app.dialog(Overlay::None);
    SDL_Event change{};change.type=SDL_EVENT_WINDOW_FOCUS_LOST;app.event(change);
    verify(w-1.f,h*.5f,0,0,"focus lost");
    change.type=SDL_EVENT_WINDOW_FOCUS_GAINED;app.event(change);
    motion(1,h*.5f);change.type=SDL_EVENT_WINDOW_MOUSE_LEAVE;app.event(change);
    app.setView({},22);app.update(.1f);
    check(app.view.center==P{},"stale edge after leaving");
    check(edgeDirection({-1,440},{-1920,0,1920,1080},5)==P{1,0},"left monitor right edge");
    check(edgeDirection({-1920,503},{-1920,0,1920,1080},5)==P{-1,0},"left monitor left edge");
    check(edgeDirection({0,509},{-1920,0,1920,1080},5)==P{},"unrelated monitor pans");
    check(edgeDirection({37,-59},{0,-60,1920,1080},5)==P{0,-1},"offset display top");
    check(edgeDirection({-200,-10},{0,0,1920,1080},5)==P{},"negative cursor outside display");
    check(std::abs(norm(edgeDirection({0,0},{0,0,640,480},10))-1.f)<.001f,"diagonal speed");
    if(errors)throw std::runtime_error("camera regression");
    std::cout<<"Camera edge tests at "<<w<<"x"<<h<<" OK\n";
}
}
int main(){
    SDL_SetMainReady();CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    if(!SDL_Init(SDL_INIT_VIDEO|SDL_INIT_EVENTS))return 1;
    SDL_Window* win=SDL_CreateWindow("Camera regression",1440,900,SDL_WINDOW_HIDDEN|SDL_WINDOW_HIGH_PIXEL_DENSITY);
    if(!win)return 2;
    int rc=0;
    try{
        exercise(win);
        for(auto [pw,ph]:{std::pair{1024,640},std::pair{1920,1080},std::pair{2560,1080}}){
            if(!SDL_SetWindowSize(win,pw,ph))throw std::runtime_error(SDL_GetError());
            SDL_SyncWindow(win);exercise(win);
        }
    }
    catch(std::exception& e){std::cerr<<e.what()<<"\n";rc=3;}
    SDL_DestroyWindow(win);SDL_Quit();CoUninitialize();
    return rc;
}
