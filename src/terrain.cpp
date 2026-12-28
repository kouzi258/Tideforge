#include "render.hpp"
#include <random>
namespace forge {
using namespace art;
Landscape::Landscape(bool large):Landscape(battlefield(large)){}
Landscape::Landscape(const Arena& arena){
    const bool large=arena.large;
    if(arena.north)for(auto& wharf:northPiers)
        append(docks,freightPier(wharf.p.x<0?wharf.p.x< -10:wharf.p.x<12),{wharf.p.x,0,wharf.p.z});
    std::mt19937 rng(54097);
    auto rnd=[&](){return (rng()%100000)/100000.f;};
    auto point=[&](float x,float z){
        float d=arena.shore({x,z});
        bool sand=arena.beach({x,z});
        float y=sand?std::max(-2.34f,std::min(0.f,(d-1.52f)*.225f)):
            std::max(-2.34f,std::min(0.f,(d-.42f)*.87f));
        if(!sand&&d>-.1f&&d<1.55f)y+=.36f*std::sin((d+.1f)*pi/1.65f);
        return V{x,y,z};
    };
    // Flat play surface; the irregular beveled shoreline descends through the surf.
    const float step=large?1.f:.5f;
    for(int bz=-arena.halfZ;bz<arena.halfZ;bz+=4)for(int bx=-arena.halfX;bx<arena.halfX;bx+=4){
        float center=arena.shore({bx+2.f,bz+2.f});
        if(center<-11)continue;
        // Use two triangles for a flat interior tile, detailed surf at its edge.
        float inc=center>10?4.f:step;
        for(float z=float(bz);z<bz+4;z+=inc)for(float x=float(bx);x<bx+4;x+=inc){
            if(arena.shore({x,z})< -4)continue;
            V a=point(x,z),b=point(x,z+inc),c=point(x+inc,z+inc),d=point(x+inc,z);
            if((int((x+z)/step))&1){tri(land,a,b,d,0xebcc99);tri(land,b,c,d,0xebcc99);}
            else quad(land,a,b,c,d,0xebcc99);
        }
    }
    quad(sea,{-350,-.34f,-260},{-350,-.34f,260},{350,-.34f,260},{350,-.34f,-260},0x287da0);
    bevel(slab,{0,-.022f,0},{1,.063f,1},.095f,0x5c6366,.009f);
    cone(studio,{0,-.32f,0},{0,-.018f,0},5.34f,5.23f,0x203e50,72);
    rod(studio,{0,-.11f,0},{0,0,0},5.07f,0x284454,72);
    for(int j=0;j<48;j++){
        float a=j*pi/24.f;
        box(studio,{4.88f*std::cos(a),.019f,-4.88f*std::sin(a)},{j%6?.12f:.32f,.028f,.043f},j%6?0x79909b:0xf0b755,a);
    }
    auto add=[&](Scenery what,P p,float scale,float yaw,int v,float y=.005f){
        scenery.push_back({Art::plant(what,v%3),{p.x,y,p.z},yaw,{scale,scale,scale}});
    };
    for(const auto& m:arena.mines){
        const bool wet=arena.shore(m.p)<0;
        scenery.push_back({Art::goldMine+int(wet),{m.p.x,wet?-.34f:0.f,m.p.z},angle(m.pad-m.p),{1,1,1}});
    }
    int j=0;
    for(auto& r:arena.ridges){
        scenery.push_back({Art::plant(Scenery::Outcrop,j%3),{r.p.x,-.06f,r.p.z},0,{r.w,std::max(r.w,r.h)*1.26f,r.h}});
        for(int t=0;t<14;t++){
            float a=t*2*pi/14+rnd()*.15f;
            P p=r.p+P{r.w*std::cos(a),r.h*std::sin(a)}*(.89f+rnd()*.16f);
            if(t%5==0)add(rnd()<.8f?Scenery::Palm:Scenery::Pine,p,.73f+rnd()*.43f,a,t+j);
            else if(rnd()<.52f)add(Scenery::Stone,p,.68f+rnd()*.7f,a,t);
            else add(Scenery::Bush,p,.84f+rnd()*.68f,a,j+t);
        }
        ++j;
    }
    for(const auto& r:arena.shoals){
        scenery.push_back({Art::plant(Scenery::Outcrop,j%3),{r.p.x,-.53f,r.p.z},0,{r.w,std::max(r.w,r.h)*.87f,r.h}});
        for(int k=0;k<16;k++){
            float a=2*pi*k/16+.13f;
            add(Scenery::Stone,r.p+P{r.w*std::cos(a),r.h*std::sin(a)},.54f+.42f*rnd(),a,k,-.48f);
        }
        add(Scenery::Beacon,r.p+P{r.w*.86f,r.h*.46f},.91f,0,j,-.37f);j++;
    }
    for(int n=0;n<(large?48200:5200);n++){
        P p=large?P{rnd()*558-279,rnd()*370-185}:P{rnd()*126-63,rnd()*90-45};
        if(arena.north&&std::any_of(std::begin(northPiers),std::end(northPiers),[&](auto& pier){
            return std::abs(p.x-pier.p.x)<3.5f&&std::abs(p.z-pier.p.z)<10.f;
        }))continue;
        float d=arena.shore(p);
        if(d>1.25f||d< -7)continue;
        if(arena.beach(p)&&d>-3.25f)continue;
        float y=std::max(-.53f,point(p.x,p.z).y);
        if(d<-.65f){
            if(rnd()<.19f)add(Scenery::Stone,p,.38f+rnd()*1.18f,6*rnd(),n,y-.07f);
            continue;
        }
        if(d<.65f&&!arena.beach(p)&&rnd()<.68f){
            add(Scenery::Stone,p,.73f+rnd()*1.46f,rnd()*6,n,y-.12f);continue;
        }
        if(d>.4f&&rnd()<.28f){
            add(Scenery::Palm,p,.57f+rnd()*.61f,rnd()*6,n,y);
            add(Scenery::Bush,p+P{.4f,.24f},.91f,rnd()*6,n+1,y);
        }else if(d<.4f&&rnd()<.37f)add(Scenery::Reeds,p,.78f+rnd()*.39f,rnd()*6,n,y);
        else if(rnd()<.7f)add(Scenery::Stone,p,.37f+rnd()*.8f,rnd()*6,n,y);
    }
    // Clusters sit along the lip of the islands, leaving the landing
    // beaches, house entrances and mineral footprints open.
    for(auto& isle:arena.islands){
        for(int cluster=0;cluster<5;cluster++){
            float a=2*pi*(cluster+.5f*rnd())/5;
            P axis{isle.w*std::cos(a),isle.h*std::sin(a)};
            auto from=isle.p+axis;
            for(int i=0;i<4;i++)from+=unit(axis)*(arena.shore(from)-1.12f);
            if(arena.shore(from)<.22f||arena.shore(from)>1.55f)continue;
            P side=unit(P{-axis.z,axis.x});
            auto frond=from+side*.84f;
            add(Scenery::Palm,from,.89f+.2f*rnd(),a,cluster);
            add(Scenery::Bush,from-side*.63f,.83f,a*.7f,cluster);
            if(arena.shore(frond)>.35f)add(Scenery::Palm,frond,.67f,a+1.3f,cluster+1);
            add(Scenery::Stone,from+side*.4f,.69f,a+pi,cluster);
        }
    }
    for(float s:{1.f,-1.f}){
        P p=large?P{s*51,s*25}:P{s*49,s*21};
        if(arena.shore(p)>0){
            add(Scenery::Crate,p,1.08f,.33f,0);
            add(Scenery::Crate,p+P{1.2f,.1f},.89f,-.14f,1);
            add(Scenery::Beacon,p+P{-.2f,-.9f},1.08f,0,1);
        }
    }
}
}
