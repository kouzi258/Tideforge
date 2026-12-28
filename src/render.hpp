#pragma once
#include "game.hpp"
#include "art/mesh.hpp"
#include <filesystem>
#include <memory>

namespace forge {
struct XY {float x=0,y=0;
    constexpr XY operator+(XY b)const{return {x+b.x,y+b.y};}
    constexpr XY operator-(XY b)const{return {x-b.x,y-b.y};}
    constexpr XY operator*(float s)const{return {x*s,y*s};}
};
struct Rect{
    float x=0,y=0,w=0,h=0;
    constexpr bool contains(XY p)const{return p.x>=x&&p.x<x+w&&p.y>=y&&p.y<y+h;}
    constexpr Rect inset(float d)const{return {x+d,y+d,w-2*d,h-2*d};}
    constexpr XY center()const{return {x+w*.5f,y+h*.5f};}
    constexpr float right()const{return x+w;}
    constexpr float bottom()const{return y+h;}
};
struct View {
    Rect area;
    P center{};
    float zoom=20,elevation=.966f,yaw=0,focus=0;
    XY project(P p,float y=0)const {
        float c=std::cos(yaw),s=std::sin(yaw);
        P d=p-center;
        return area.center()+XY{(d.x*c-d.z*s)*zoom,((d.x*s+d.z*c)*std::sin(elevation)-(y-focus)*std::cos(elevation))*zoom};
    }
    P world(XY screen)const{
        XY q=(screen-area.center())*(1.f/zoom);
        float c=std::cos(yaw),s=std::sin(yaw),z=(q.y-focus*std::cos(elevation))/std::sin(elevation);
        return center+P{q.x*c+z*s,-q.x*s+z*c};
    }
};
using RGB=std::uint32_t;
// World effects are accumulated in painter's order and drawn into the
// multisampled scene before any labels, health bars or interface elements.
struct Particles {
    enum class Form:std::uint32_t { Line,Ellipse,Glow,Triangle,Dome };
    struct Item {
        XY a,b,c;
        float stroke,alpha;
        RGB rgb;
        Form form;
    };
    std::vector<Item> items;
    void line(XY a,XY b,RGB rgb,float stroke=1,float alpha=1){
        if(stroke>0&&alpha>.002f&&(a.x!=b.x||a.y!=b.y))
            items.push_back({a,b,{},stroke,alpha,rgb,Form::Line});
    }
    void fill(Rect r,RGB rgb,float alpha=1){
        if(r.w>0)line({r.x,r.y+.5f*r.h},{r.right(),r.y+.5f*r.h},rgb,r.h,alpha);
    }
    void circle(XY at,float rx,float ry,RGB rgb,float stroke=0,float alpha=1){
        if(rx>0&&ry>0&&alpha>.002f)
            items.push_back({at,{rx,ry},{},stroke,alpha,rgb,Form::Ellipse});
    }
    void glow(XY at,float rx,float ry,RGB rgb,float alpha){
        if(rx>0&&ry>0&&alpha>.002f)
            items.push_back({at,{rx,ry},{},0,alpha,rgb,Form::Glow});
    }
    void dome(XY at,float radius,float rise,float sinElevation,float yaw,float age,RGB rgb,float alpha){
        if(radius>0&&alpha>.002f)
            items.push_back({at,{radius,rise},{sinElevation,yaw},age,alpha,rgb,Form::Dome});
    }
    void triangle(XY a,XY b,XY c,RGB rgb,float alpha=1){
        if(alpha>.002f)items.push_back({a,b,c,0,alpha,rgb,Form::Triangle});
    }
};
enum class Mat:int { Solid,Ground,Sea,Pad,Good,Bad,Glow,Dive,Memory,White,South,Occupation };
struct Instance {
    int mesh;
    art::V p;
    float yaw=0;
    art::V scale{1,1,1};
    Mat mat=Mat::Solid;
    float flash=0,bank=0,pitch=0;
};
struct Art {
    static constexpr int stride=10,liveries=4;
    // pose 0 neutral, 1/2 walking, 3 braced, 4 cargo, 5 turret, 6 floats, 7 deployed module
    static constexpr int part(K k,int side=0,int pose=0){return (side*kinds+ix(k))*stride+pose;}
    static constexpr int plant(art::Scenery s,int v=0){return liveries*kinds*stride+int(s)*3+v;}
    static constexpr int land=liveries*kinds*stride+30,sea=land+1,slab=sea+1,studio=slab+1,relay=studio+1,radar=relay+3,
        missile=radar+3,torpedo=missile+2,bomb=torpedo+2,charge=bomb+2,drone=charge+2,strait=drone+liveries,mine=strait+1,walls=mine+liveries,platform=walls+liveries*16,
        wetOre=platform+liveries,civicBuilding=wetOre+2,fallen=civicBuilding+9,pad=fallen+16,bunker=pad+4,signal=bunker+4,canopy=signal+10,goldMine=canopy+2,apron=goldMine+2,service=apron+2,
        port=service+9,drum=port+9,courier=drum+1,propeller=courier+2,north=propeller+1,docks=north+1,standard=docks+1,count=standard+3;
    static constexpr int wallMesh(int skin,int mask){return walls+skin*16+mask;}
    static constexpr int house(int variant,int side){return civicBuilding+variant*3+side+1;}
    static constexpr int body(int skin,bool hero,int pose){return fallen+skin*4+2*int(hero)+pose;}
    static bool head(K k){return k==K::Bastion||k==K::Citadel||k==K::Bombard||k==K::Scout||k==K::Tank||k==K::Gun||k==K::Turret||k==K::Flak||k==K::Sam||k==K::Gunship||k==K::Seeker||(ship(k)&&k!=K::Sub&&k!=K::Lander&&k!=K::Tender)||turntable(k)||k==K::Mechanic||k==K::Barrage||k==K::Siege;}
};
struct Landscape {
    art::Mesh land,sea,slab,studio,docks;
    std::vector<Instance> scenery;
    explicit Landscape(bool large=false);
    explicit Landscape(const Arena& arena);
};
enum class Align { Left,Center,Right };
struct Canvas {
    virtual ~Canvas()=default;
    float width=1600,height=900,scale=1;
    virtual void fill(Rect r,RGB color,float alpha=1,float radius=0)=0;
    virtual void gradient(Rect r,RGB top,RGB bottom,float a1=1,float a2=1,bool horizontal=false)=0;
    virtual void stroke(Rect r,RGB color,float thick=1,float alpha=1,float radius=0)=0;
    virtual void line(XY a,XY b,RGB color,float thick=1,float alpha=1)=0;
    virtual void circle(XY center,float rx,float ry,RGB color,float thick=0,float alpha=1)=0;
    virtual void glow(XY p,float rx,float ry,RGB color,float alpha){
        circle(p,rx*.5f,ry*.5f,color,0,alpha*.45f);
    }
    virtual void triangle(XY a,XY b,XY c,RGB color,float alpha=1)=0;
    virtual void text(std::wstring_view str,Rect r,float size,RGB color,bool bold=false,Align align=Align::Left,
                      float alpha=1,bool wrap=false)=0;
    virtual void portrait(K k,int side,Rect r,float opacity=1)=0;
};
class Renderer final:public Canvas {
    struct Impl;
    std::unique_ptr<Impl> impl;
public:
    Renderer(void* hwnd,int widthPx,int heightPx);
    ~Renderer()override;
    void prepareCampaign();
    void resize(int widthPx,int heightPx);
    const std::wstring& gpu() const;
    void scene(const View& view,const Game* match,std::span<const Instance> figures,float time,bool island,float interpolation=0,
               const Particles* particles=nullptr);
    void beginUI();
    void endUI();
    void present(bool vsync);
    void waitForGPU();
    std::vector<std::uint8_t> readFrame();
    void capture(const std::filesystem::path&);
    void fill(Rect,RGB,float,float)override;
    void gradient(Rect,RGB,RGB,float,float,bool)override;
    void stroke(Rect,RGB,float,float,float)override;
    void line(XY,XY,RGB,float,float)override;
    void circle(XY,float,float,RGB,float,float)override;
    void glow(XY,float,float,RGB,float)override;
    void triangle(XY,XY,XY,RGB,float)override;
    void text(std::wstring_view,Rect,float,RGB,bool,Align,float,bool)override;
    void portrait(K,int,Rect,float)override;
};
}
