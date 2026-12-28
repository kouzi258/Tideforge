#include "mesh.hpp"
#include <cmath>
#include <algorithm>
#include <array>
#include <numbers>
namespace forge::art {
namespace {
constexpr float pi=std::numbers::pi_v<float>;
V rotate(V p,float a) {
    float c=std::cos(a),s=std::sin(a);
    return {c*p.x+s*p.z,p.y,c*p.z-s*p.x};
}
V cross(V a,V b) { return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x}; }
float dot(V a,V b){return a.x*b.x+a.y*b.y+a.z*b.z;}
V normalized(V a){float s=dot(a,a);return s<1e-14f?V{0,1,0}:a*(1/std::sqrt(s));}
void flat(Mesh& m,V a,V b,V c,V n,Color k) {
    m.vertices.insert(m.vertices.end(),{{a,n,k},{b,n,k},{c,n,k}});
}
void hull(Mesh& m,V o,V w,V h,V d,Color k) {
    V a=o-w-h-d,b=o+w-h-d,c=o+w-h+d,l=o-w-h+d;
    V e=a+h*2,f=b+h*2,g=c+h*2,r=l+h*2;
    quad(m,a,b,c,l,k);quad(m,e,r,g,f,k);quad(m,a,e,f,b,k);
    quad(m,b,f,g,c,k);quad(m,c,g,r,l,k);quad(m,l,r,e,a,k);
}
}
void tri(Mesh& m,V a,V b,V c,Color k) {
    V n=cross(b-a,c-a); if(dot(n,n)<1e-15f)return;
    flat(m,a,b,c,normalized(n),k);
}
void quad(Mesh& m,V a,V b,V c,V d,Color k) {
    tri(m,a,b,c,k);tri(m,a,c,d,k);
}
void box(Mesh& m,V p,V size,Color k,float yaw) {
    hull(m,p,rotate({size.x*.5f,0,0},yaw),{0,size.y*.5f,0},rotate({0,0,size.z*.5f},yaw),k);
}
void bevel(Mesh& m,V o,V size,float clip,Color k,float ch,float yaw) {
    float x=size.x*.5f,z=size.z*.5f,y=size.y*.5f;
    ch=std::clamp(ch,0.f,std::max(0.f,std::min({x,z,size.y})*.91f));
    auto ring=[&](float h,float offset) {
        float a=x-offset,b=z-offset;
        float c=std::clamp(clip-.59f*offset,0.f,std::max(0.f,std::min(a,b)));
        std::array<V,8> r={V{-a+c,h,-b},{a-c,h,-b},{a,h,-b+c},{a,h,b-c},
                                  {a-c,h,b},{-a+c,h,b},{-a,h,b-c},{-a,h,-b+c}};
        for(auto& v:r)v=o+rotate(v,yaw);
        return r;
    };
    auto low=ring(-y,0),mid=ring(y-ch,0),top=ring(y,ch);
    for(int i=0;i<8;i++){
        int j=(i+1)%8;
        quad(m,low[i],mid[i],mid[j],low[j],k);
        if(ch>0)quad(m,mid[i],top[i],top[j],mid[j],k);
        tri(m,o+V{0,y,0},top[j],top[i],k);
        tri(m,o-V{0,y,0},low[i],low[j],k);
    }
}
void cone(Mesh& m,V a,V b,float ra,float rb,Color k,int sides) {
    V axis=normalized(b-a);
    V w=normalized(cross(axis,std::abs(axis.y)<.96f?V{0,1,0}:V{0,0,1}));
    V h=cross(axis,w);
    V prev=w;
    for(int i=1;i<=sides;i++) {
        float t=i*(2*pi/sides); V next=w*std::cos(t)+h*std::sin(t);
        V a0=a+prev*ra,a1=a+next*ra,b0=b+prev*rb,b1=b+next*rb;
        quad(m,a0,a1,b1,b0,k);
        if(ra>0)tri(m,a,a1,a0,k);
        if(rb>0)tri(m,b,b0,b1,k);
        prev=next;
    }
}
void rod(Mesh& m,V a,V b,float r,Color k,int sides){cone(m,a,b,r,r,k,sides);}
void bar(Mesh& m,V a,V b,float w,float h,Color k) {
    V along=normalized(b-a);
    V side=normalized(cross(along,std::abs(along.y)<.9999f?V{0,1,0}:V{0,0,1}));
    V up=cross(side,along);
    hull(m,(a+b)*.5f,(b-a)*.5f,up*(h*.5f),side*(w*.5f),k);
}
void orb(Mesh& m,V center,V r,Color k,int sides,int rows) {
    auto xyz=[&](int i,int j){
        float t=2*pi*i/sides,h=pi*(float(j)/rows-.5f);
        return center+V{r.x*std::cos(h)*std::cos(t),r.y*std::sin(h),r.z*std::cos(h)*std::sin(t)};
    };
    for(int i=0;i<sides;i++)for(int j=0;j<rows;j++)
        quad(m,xyz(i,j),xyz(i,j+1),xyz(i+1,j+1),xyz(i+1,j),k);
}
void append(Mesh& m,const Mesh& src,V d,float yaw,V s) {
    m.vertices.reserve(m.vertices.size()+src.vertices.size());
    for(const auto& v:src.vertices){
        V p{v.p.x*s.x,v.p.y*s.y,v.p.z*s.z},n{v.n.x/s.x,v.n.y/s.y,v.n.z/s.z};
        m.vertices.push_back({d+rotate(p,yaw),normalized(rotate(n,yaw)),v.color});
    }
}
}
