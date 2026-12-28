#include "app.hpp"

namespace forge {
namespace {
constexpr RGB flame=0xff623a, ember=0xffaf45, ice=0x53e6ff;
struct Light { P p;float h; };
Light beaconAt(const Effect& f,float age){
    float t=bound(age/.75f,0.f,1.f);
    return {f.a+(f.b-f.a)*t,1+4*t+10*t*(1-t)-2.5f*std::max(0.f,age-.75f)/f.life};
}
float approachHeight(float before){return 2.46f+20.f*before+11.f*before*before;}
P orbit(P p,int n,float age){
    return p+aim(.27f+age*1.82f+n*(2*pi/3))*(6.f+bound(-age,0.f,3.f)*1.4f);
}
}
void App::collectOperations(){
    auto& g=sim();
    auto prop=[&](int type,int side,P p,float y,float rotation,float scale=1.f){
        if(!view.area.inset(-7*view.zoom).contains(view.project(p,y))||scale<.02f)return;
        figures.push_back({Art::signal+type*2+side,{p.x,y,p.z},rotation,{scale,scale,scale}});
    };
    auto cluster=[&](P p,int side,float age){
        for(int n=0;n<Rain::pieces;++n){
            float before=Rain::delay(n)-age;
            if(before<0||before>1.63f)continue;
            prop(2,side,p+Rain::offset(n),approachHeight(before),n+age*5.2f,n?.78f:1.2f);
        }
    };
    auto focus=[&](P p,int side,float age){
        float appear=bound(1+age/3,0.f,1.f)*bound(1-age/1.7f,0.f,1.f);
        for(int i=0;i<2;i++)prop(1,side,p,5.4f+i*4.5f+std::max(0.f,-age)*1.45f,
            age*(i?-1.f:1.f)*1.18f,appear*(i?1.08f:.73f));
    };
    auto pulse=[&](P p,int side,float age,bool wing){
        float k=bound(1+age/3.5f,0.f,1.f)*bound(1-age/1.32f,0.f,1.f);
        if(wing)for(int j=0;j<3;++j)
            prop(3,side,orbit(p,j,age),4.7f+std::cos(age*2.8f+j*2.1f),age*3+j*2.f,k*.82f);
        else prop(4,side,p,.02f+3*std::pow(std::max(0.f,-age-1),2.f),age,k);
    };
    for(const auto& b:g.missions){
        float age=g.clock-b.start-b.duration;
        if(b.kind==K::Pulse)pulse(b.p,b.side,age,b.wing);
        else if(b.wing)cluster(b.p,b.side,age);
        else focus(b.p,b.side,age);
    }
    for(auto& f:g.effects){
        float age=g.clock+tween()*timeStep-f.begin;
        if(f.kind==Fx::Signal&&(!f.side||g.visible(f.b))){
            auto pos=beaconAt(f,age);prop(0,f.side,pos.p,pos.h,age*.6f,bound(age*3,.3f,1.f));
        }
        if(f.kind==Fx::Shards)cluster(f.a,f.side,age);
        if(f.kind==Fx::Beam)focus(f.a,f.side,age);
        if(f.kind==Fx::Disrupt||f.kind==Fx::Shock)pulse(f.a,f.side,age,f.kind==Fx::Disrupt);
    }
}
void App::collectSkillEffects(){
    const auto& g=sim();
    const float z=view.zoom,sy=std::sin(view.elevation);
    auto at=[&](P p,float h=0.f){return view.project(p,h);};
    auto ring=[&](P p,float r,RGB color,float stroke,float alpha,float h=0.f){
        if(alpha>.002f&&r>.002f)particles.circle(at(p,h),r*z,r*z*sy,color,stroke,alpha);
    };
    auto glow=[&](XY p,float r,RGB color,float k){
        if(k<=.003f)return;
        particles.glow(p,r*1.39f,r*1.39f,color,k);
        particles.glow(p,r*.62f,r*.5f,0xfff5df,.95f*k);
        particles.glow(p,r*1.44f,r*.17f,0xfff7ee,.59f*k);
    };
    auto arc=[&](P p,float radius,float yaw,float length,float y,RGB color,float k,float width=2.f){
        XY prev=at(p+aim(yaw)*radius,y);
        for(int i=1;i<=10;i++){
            XY next=at(p+aim(yaw+length*.1f*i)*radius,y);
            particles.line(prev,next,color,width,k);prev=next;
        }
    };
    auto conduit=[&](XY a,XY b,int seed,float alpha){
        XY prev=a;
        for(int j=1;j<=9;j++){
            XY q=a+(b-a)*(j/9.f);
            if(j!=9){
                float t=float(int(g.clock*13)*7+seed*311+j*17);
                q=q+XY{std::sin(t*.85f),std::cos(t*.53f)}*(.42f*z);
            }
            particles.line(prev,q,flame,6.f,.5f*alpha);
            particles.line(prev,q,0xffeeb0,1.67f,alpha);prev=q;
        }
    };
    auto rain=[&](P centre,float age){
        for(int i=0;i<Rain::pieces;i++){
            float left=Rain::delay(i)-age;
            if(left<0||left>1.7f)continue;
            P p=centre+Rain::offset(i);
            float y=approachHeight(left);
            XY low=at(p,y+(i?1.94f:2.9f)),high=at(p,y+14);
            particles.line(high,low,flame,z*.91f,.27f);
            particles.line(high,low,ember,z*.43f,.6f);
            particles.line(at(p,y+10),low,paper,z*.14f,.94f);
            glow(low,z*.91f,flame,.93f);
            ring(p,.75f+left*2,ember,1.85f,.75f);
        }
    };
    for(auto& b:g.missions){
        float age=g.clock-b.start-b.duration;
        if(b.kind==K::Orbital){
            if(b.wing)rain(b.p,age);
            else if(age>-3){
                float k=1+age/3;
                for(int i=0;i<6;i++){
                    XY a=at(b.p+aim(i*pi/3+age*1.18f)*3.14f*k,5.4f-age*1.45f);
                    particles.line(a,at(b.p),ice,2.f,.75f*k);
                    glow(a,z*.32f,ice,k);
                }
                glow(at(b.p,.38f),z*2.9f*k,ice,k);
            }
        }else if(b.wing&&age>-3.5f){
            for(int n=0;n<3;++n){
                P a=orbit(b.p,n,age),b2=orbit(b.p,n+1,age);
                float y=4.7f+std::cos(age*2.8f+n*2.1f);
                particles.line(at(a,y),at(b2,4.7f+std::cos(age*2.8f+(n+1)*2.1f)),flame,2.3f,.75f);
                glow(at(a,y),1.1f*z,flame,.9f);
            }
        }else if(!b.wing&&age>-2.f){
            for(int i=0;i<3;i++)ring(b.p,2.f+.55f*i,ice,1.8f,.7f,1.f+age*.3f+i*.52f);
        }
    }
    for(auto& scan:g.scans)if(scan.wing&&!scan.side){
        float progress=bound((g.clock-scan.start)/scan.duration,0.f,1.f);
        ring(scan.p,blastRadius(scan.kind),ember,1.6f,1-progress);
        arc(scan.p,blastRadius(scan.kind)*.56f,g.clock*1.8f,1.72f,.12f,ember,.84f);
        if(g.find(scan.tracked))ring(scan.p,1.75f,ember,2.4f,.89f);
    }
    for(auto& area:g.zones){
        if(!g.visible(area.p)||!view.area.inset(-6*z).contains(at(area.p)))continue;
        float k=bound((area.until-g.clock)*1.3f,0.f,1.f);
        ring(area.p,4.25f,flame,0,.24f*k);
        ring(area.p,4.25f,flame,2,.81f*k);
        for(int j=0;j<29;j++){
            float phase=std::fmod(g.clock*1.3f+j*.707f,1.f);
            P p=area.p+aim(j*2.4f+phase*.1f)*std::sqrt(j*.54f);
            XY from=at(p,.14f),to=at(p+P{.31f*phase,0},phase*(1.5f+.4f*std::sin(float(j))));
            particles.line(from,to,j%3?flame:ember,z*.22f,(1-phase)*k);
            glow(to,z*.27f,ember,(1-phase)*k);
        }
    }
    for(auto& u:g.entities)if(u.ready()&&g.shown(u)&&view.area.inset(-z*11).contains(at(u.p))){
        if(u.bracedHull()){
            ring(u.p,shieldReach,ice,0,.075f);
            ring(u.p,shieldReach,ice,1.8f,.7f);
            for(int i=0;i<6;i++){
                float a=i*pi/3+g.clock*.31f;
                arc(u.p,shieldReach,a,.64f,.7f,ice,.76f,2.2f);
                arc(u.p,shieldReach,a,.64f,.22f,ice,.94f,1.4f);
                for(float step:{0.f,.64f}){
                    P edge=u.p+aim(a+step)*shieldReach;
                    particles.line(at(edge,.2f),at(edge,.72f),ice,2,.7f);
                }
            }
        }
        if(u.anchored){
            float t=std::fmod(g.clock*.52f,1.f);
            ring(u.p,2.8f+t*1.46f,good,1.7f,1.f-t);
            glow(at(u.p,4.16f),z*.51f,good,1.f-t*.5f);
        }
        if(u.guarding()||(u.deckScreen()&&!u.silenced()&&u.interceptTimer<=0)){
            float reach=collider(u.kind)+.77f;
            for(int j=0;j<3;j++)
                arc(u.p,reach,j*2*pi/3+g.clock,.95f,u.altitude+.46f,ice,.9f);
        }
        if(u.disarmed>0&&z>7){
            float t=(g.clock+tween()*timeStep)*3.1f+u.id;
            float spread=collider(u.kind)+(crowdedBattle?-.08f:.18f);
            int bolts=crowdedBattle?1:2;
            for(int i=0;i<bolts;++i){
                P last=u.p+aim(t+i*pi)*spread;
                auto prev=at(last,u.top()*.64f);
                for(int j=1;j<=6;++j){
                    float a=t+i*pi+j*.29f;
                    P next=u.p+aim(a)*(spread*(j%2?.78f:1.1f));
                    auto q=at(next,u.top()*(.59f+.32f*std::sin(t*6+j*2.73f)));
                    particles.line(prev,q,0xb279ff,3.8f,crowdedBattle?.35f:.51f);
                    particles.line(prev,q,0xe0cdff,1.2f,crowdedBattle?.78f:.94f);
                    prev=q;
                }
                particles.glow(prev,10,10,0xc082ff,.85f);
            }
        }
        if(u.marked>0&&z>8.3f){
            float reach=collider(u.kind)+.43f+.09f*std::sin(7*g.clock);
            for(int j=0;j<4;++j)arc(u.p,reach,.54f+j*pi/2,.51f,u.altitude+.27f,0xff753e,.92f,2.4f);
        }
        if(u.redline()||u.stimulant>0||u.momentum>0){
            RGB burn=u.redline()||u.stimulant>0?flame:ember;
            if(z>9.4f){
                float phase=g.clock+tween()*timeStep;
                for(float side:{-1.f,1.f}){
                    P p=u.p-aim(u.yaw)*(.68f*collider(u.kind))+aim(u.yaw+pi*.5f)*(side*collider(u.kind)*.65f);
                    XY pos=at(p,u.altitude+.45f);
                    float surge=.72f+.23f*std::sin(phase*10.4f+u.id);
                    particles.glow(pos,11,10,burn,surge);
                    if(u.moving)particles.line(pos,at(p-aim(u.yaw)*surge,u.altitude+.45f),burn,2.2f,surge);
                }
            }
            for(int i=0;i<2;i++){
                float a=std::fmod(g.clock*1.76f+i*.5f,1.f);
                XY tip=at(u.p,u.top()+.16f+.91f*a);
                for(float s:{-1.f,1.f})particles.line(tip+XY{4*s,4},tip,burn,2.55f,1.f-a);
            }
        }
        if(u.order.type==Act::BuildFort){
            float phase=u.channel/fortWork;
            for(int i=0;i<4;++i){
                P corner=u.order.dest+aim(.785f+i*pi*.5f)*2.21f;
                P next=u.order.dest+aim(.785f+(i+1)*pi*.5f)*2.21f;
                auto tip=at(corner,phase*2.48f);
                particles.line(at(corner),tip,good,1.5f,.79f);
                particles.line(tip,at(next,phase*2.48f),good,1.74f,.88f);
                glow(tip,7.5f,good,.85f);
            }
            XY pos=at(u.order.dest,3.5f);
            particles.fill({pos.x-36,pos.y,72,6},ink);
            particles.fill({pos.x-35,pos.y+1,70*u.channel/fortWork,4},good);
        }
        if(u.committing()){
            P to=u.order.dest;
            XY here=at(u.p,u.altitude+.35f);
            if(!u.side||g.visible(to)){
                particles.line(here,at(to),flame,1.7f,.84f);
                ring(to,impactSize(u.aimKind()),danger,2.4f,.75f);
            }
            glow(here,.9f*z,flame,.72f+.25f*std::sin(g.clock*15));
            float dx=u.kind==K::Interceptor?3.05f:1.25f;
            particles.line(here,at(u.p-aim(u.yaw)*dx,u.altitude+.91f),ember,z*.13f,.73f);
        }
    }
    for(auto& f:g.effects){
        float age=g.clock+tween()*timeStep-f.begin,t=bound(age/f.life,0.f,1.f),k=1.f-t;
        if(f.kind==Fx::Shards){rain(f.a,age);continue;}
        if(f.kind==Fx::Disrupt){
            for(int j=0;j<3;j++){
                P p=orbit(f.a,j,age);
                XY start=at(p,4.7f+std::cos(age*2.8f+j*2.1f));
                glow(start,z*1.48f,flame,k);
                for(int r=0;r<4;r++){
                    P dst=f.a+aim(j*(2*pi/3)+r*.52f+age*1.82f)*(f.radius*std::min(1.f,t*3.5f));
                    conduit(start,at(dst,.42f),j+r,k);
                }
                conduit(start,at(f.a),j,k);
            }
            ring(f.a,f.radius,flame,1.9f,k);
            ring(f.a,f.radius*std::min(1.f,t*3.5f),flame,5.f,k*.7f);
            continue;
        }
        if(f.kind==Fx::Shock){
            for(int n=0;n<3;n++){
                float radius=f.radius*bound((t-n*.145f)*1.46f,0.f,1.f);
                ring(f.a,radius,ice,2.5f,k,.57f);
            }
            glow(at(f.a,2.78f),z*3.2f,ice,k);
            continue;
        }
        if(f.kind==Fx::Signal&&(!f.side||g.visible(f.b))){
            Light lamp=beaconAt(f,age);
            XY core=at(lamp.p,lamp.h+.19f);
            auto tail=beaconAt(f,std::max(0.f,age-.10f));
            particles.line(core,at(tail.p,tail.h),gold,z*.11f,.9f);
            glow(core,z*(1.1f+.095f*std::sin(g.clock*18)),gold,bound(5*k,0.f,1.f));
            if(age>.74f){
                particles.line(core,at(f.b),gold,z*.6f,.17f);
                ring(f.b,f.radius,gold,1.42f,.66f*k);
                ring(f.b,f.radius,ember,0,.045f*k);
            }
            continue;
        }
        if(f.kind==Fx::Airburst||((f.kind==Fx::Impact||f.kind==Fx::Overload)&&g.visible(f.a))){
            float r=f.radius,wavefront=1.f-std::pow(k,4.f);
            if(f.kind==Fx::Overload){
                float swell=std::sqrt(t);
                particles.glow(at(f.a),r*z,r*z*sy,flame,.51f*k);
                for(int i=0;i<(r>4?14:5);++i){
                    P p=f.a+aim(i*2.4f)*(r*swell);
                    auto tip=at(p,(r>.5f?1.76f:1.f)*swell);
                    particles.line(at(p),tip,flame,2.53f,.87f*k);
                    particles.glow(tip,8,8,ember,k);
                }
                for(int j=0;j<3;j++)arc(f.a,r*wavefront,j*2*pi/3+t,1.23f,.19f+1.3f*t,flame,k);
                continue;
            }
            ring(f.a,r*wavefront,flame,0,.23f*k);
            ring(f.a,r*wavefront,ember,3.4f,.9f*k);
            glow(at(f.a,1.3f),z*r*.69f,flame,k*k);
            for(int i=0;i<23;i++){
                float v=.53f+.5f*std::abs(std::sin(i*5.3f));
                P d=aim(i*2.4f);
                float h=r*(.13f+v*.65f)*4*t*k;
                P landing=f.a+d*(r*v*t);
                XY pt=at(landing,h);
                particles.line(pt,at(landing-d*.28f,h-.68f),i%3?ember:paper,2.21f,k);
                if(i%4==0)particles.circle(pt,.43f*z,.39f*z,0x372729,0,.36f*k);
            }
        }
    }
}
}
