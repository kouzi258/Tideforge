// Rebuild the offline manual's contact sheet directly from the game's meshes.
// This target is optional. A release build can use the committed PNG offline.
#include "render.hpp"
#include <windows.h>
#include <objbase.h>
#include <iostream>
using namespace forge;

int wmain(int argc,wchar_t** argv){
    if(argc!=2)return 2;
    constexpr int columns=10,rows=(2*kinds+columns-1)/columns;
    constexpr int dx=192,dy=124,w=columns*dx,h=rows*dy;
    if(FAILED(CoInitializeEx(nullptr,COINIT_MULTITHREADED)))return 3;
    HWND window=CreateWindowExW(0,L"STATIC",L"Manual portraits",WS_POPUP,0,0,w,h,
                                  nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
    int result=0;
    try{
        if(!window)throw std::runtime_error("Could not create hidden rendering surface.");
        Renderer graphics(window,w,h);
        graphics.scale=1;
        graphics.beginUI();
        Canvas& canvas=graphics;
        canvas.fill({0,0,w,h},0x102636);
        for(int slot=0;slot<kinds*2;++slot){
            Rect box{float(slot%columns*dx),float(slot/columns*dy),dx,dy};
            // Use blue for Seawall and red for Gale. Match colours can vary.
            canvas.portrait(K(slot%kinds),slot<kinds?0:3,box);
        }
        graphics.endUI();
        graphics.capture(argv[1]);
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';result=1;}
    if(window)DestroyWindow(window);
    CoUninitialize();return result;
}
