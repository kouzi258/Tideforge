#include "render.hpp"
#include <windows.h>
#include <objbase.h>
#include <iostream>
#include <fstream>
#include <stdexcept>
using namespace forge;
int main(){
    CoInitializeEx(nullptr,COINIT_MULTITHREADED);
    HWND w=CreateWindowExW(0,L"STATIC",L"Offscreen probe",WS_POPUP,0,0,1440,900,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
    try{
        Renderer graphics(w,1440,900);
        std::wcout<<graphics.gpu()<<L"\n";
        auto game=std::make_unique<Game>(-1,false,false,true,true,false,false,Faction::Seawall,Faction::Gale,false,true);
        auto draw=[&](float zoom,P center,int side,const wchar_t* path){
            View cam{{0,0,1440,900},center,zoom};
            std::vector<Instance> list;
            for(auto& e:game->entities){
                int skin=e.side+2*int(e.faction);
                list.push_back({Art::part(e.kind,skin),{e.p.x,e.altitude,e.p.z},e.yaw});
                if(Art::head(e.kind))list.push_back({Art::part(e.kind,skin,5),{e.p.x,e.altitude,e.p.z},e.yaw});
            }
            graphics.scene(cam,game.get(),list,2,true);
            graphics.beginUI();
            Canvas& c=graphics;
            c.fill({0,450,1440,450},0x0a1b24,.95f);
            constexpr int columns=(kinds+3)/4;
            constexpr float width=1430.f/columns;
            for(int j=0;j<kinds;j++){
                float x=5+(j%columns)*width,y=453+(j/columns)*111.f;
                c.portrait(K(j),side+2*int(game->factions[side]),{x,y,width-1,82});
                c.text(rule(K(j),game->factions[side]).name,{x,y+80,width-1,29},14,0xffffff,true,Align::Center);
            }
            graphics.endUI();graphics.capture(path);graphics.present(false);
        };
        std::filesystem::create_directories("captures");
        draw(5.5f,game->arena.bases[0]+P{8,36},0,L"captures/overhead.png");
        draw(16,game->arena.bases[1]+P{-5,15},1,L"captures/closeup.png");
    }catch(std::exception& err){std::cerr<<err.what()<<"\n";return 1;}
    DestroyWindow(w);CoUninitialize();
}
