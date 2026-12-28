#include "render.hpp"
#include <windows.h>
#include <objbase.h>
#include <iostream>
#include <stdexcept>

using namespace forge;
namespace {
void check(Renderer& out,int w,int h){
    out.resize(w,h);
    View view{{80,40,850,730},{0,0},23};
    Particles fx;
    fx.line({0,80},{260,80},0xff0000,9);
    fx.circle({140,180},33,18,0x00ff00);
    fx.circle({240,180},25,19,0xff00ff,5);
    fx.glow({320,180},32,32,0x0000ff,1);
    fx.triangle({410,155},{440,205},{390,200},0xff7700);
    fx.fill({630,85,164,190},0x030303);
    fx.dome({712,182},72,.82f,.65f,-.18f,1,0x55e6ff,1);
    fx.fill({500,105,110,80},0xff0000);
    fx.fill({540,105,65,80},0x0000ff,.5f);
    // Empty primitives must be harmless. Force a dynamic buffer growth as well.
    fx.line({460,40},{460,40},0xffffff,4);
    fx.circle({450,160},0,0,0xFFFFFF);
    if(w>1500)for(int n=0;n<10000;n++)
        fx.line({110,310},{740,312},0x06301b,1);
    out.scene(view,nullptr,{},0,false,0,&fx);
    out.beginUI();
    Canvas& hud=out;
    hud.fill({124,161,12,34},0xf030c0);
    out.endUI();
    auto pixels=out.readFrame();
    auto rgb=[&](int x,int y){
        auto i=4*(int(y*out.scale)*w+int(x*out.scale));
        return std::uint32_t(pixels.at(i))|(std::uint32_t(pixels.at(i+1))<<8)|(std::uint32_t(pixels.at(i+2))<<16);
    };
    if(rgb(124,80)!=0xff0000||rgb(60,80)==0xff0000)
        throw std::runtime_error("streak not clipped to the view");
    if(rgb(140,180)!=0x00ff00||rgb(130,180)!=0xf030c0||rgb(140,202)==0x00ff00)
        throw std::runtime_error("ellipse size or overlay order");
    if(rgb(240,180)==0xff00ff||rgb(265,180)!=0xff00ff)
        throw std::runtime_error("ring lost stroke or hole");
    auto blue=[&](int x){return rgb(x,180)&255;};
    if(blue(320)<235||!(blue(320)>blue(335)&&blue(335)>blue(349)&&blue(349)>=blue(355)))
        throw std::runtime_error("glow falloff");
    if(rgb(409,181)!=0xff7700||rgb(436,161)==0xff7700)
        throw std::runtime_error("triangle coverage");
    // The projected crest extends above the ground ellipse. The part of
    // the ellipsoid below the waterline must remain invisible.
    if(rgb(712,126)==0x030303||rgb(712,238)!=0x030303||rgb(790,182)!=0x030303)
        throw std::runtime_error("projected half-ellipsoid");
    const auto blend=rgb(572,153);
    if(rgb(524,153)!=0xff0000||(blend>>16)<126||(blend>>16)>129||(blend&255)<126||(blend&255)>129)
        throw std::runtime_error("alpha blend order");
    out.present(false);
    out.scene(view,nullptr,{},0,false);
    pixels=out.readFrame();
    if(rgb(140,180)==0x00ff00||rgb(124,80)==0xff0000)
        throw std::runtime_error("stale particle buffer");
    out.present(false);
}
}
int main(){
    CoInitializeEx(nullptr,COINIT_MULTITHREADED);
    HWND window=CreateWindowExW(0,L"STATIC",L"Combat VFX test",WS_POPUP,0,0,1440,900,
                                nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
    int result=0;
    try{
        Renderer out(window,1440,900);
        check(out,1440,900);
        check(out,1920,1080);
        check(out,960,540);
    }catch(const std::exception& e){
        std::cerr<<e.what()<<'\n';
        result=1;
    }
    DestroyWindow(window);
    CoUninitialize();
    return result;
}
