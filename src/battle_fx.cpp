#include "app.hpp"
#include "trajectory.hpp"

namespace forge {
namespace {
constexpr RGB amber=0xffae46,cream=0xfff3be,orange=0xff581c,steam=0xbcf6ff;
float sat(float q){return std::clamp(q,0.f,1.f);}
float noise(float seed,int i){
    float r=std::sin(52.83f*i+21.379f*seed)*4375.17f;
    return r-std::floor(r);
}
XY normScreen(XY p){float l=std::sqrt(p.x*p.x+p.y*p.y);return l<.001f?XY{1,0}:p*(1/l);}
struct BattleFX {
    Particles& pen;
    const Game& game;
    const View& view;
    float now;
    const float z=view.zoom,sy=std::sin(view.elevation),scale=bound(z*.053f,.52f,1.59f);
    const bool fine=z>9;
    XY pixel(P p,float y=0)const{return view.project(p,y);}
    bool onScreen(P p,float y,float pad=0)const{
        return view.area.inset(-pad).contains(pixel(p,y))&&game.visible(p);
    }
    void trail(XY a,XY b,float size,RGB tint,RGB tip,float alpha=1){
        if(alpha<=.006f)return;
        pen.line(a,b,tint,size*3.9f,.17f*alpha);
        pen.line(a,b,tint,size*1.77f,.79f*alpha);
        pen.line(a+(b-a)*.22f,b,tip,std::max(.73f,size*.74f),alpha);
    }
    void flare(XY pos,float size,RGB tint,float k) {
        if(size<.35f||k<=.005f)return;
        pen.glow(pos,size*2.8f,size*2.8f,tint,.88f*k);
        pen.glow(pos,size*2.27f,size*.59f,tint,.54f*k);
        pen.circle(pos,size*.31f,size*.31f,cream,0,k);
    }
    void muzzle(const Effect& f,XY end,float age,bool bullet,bool burn){
        if(age>.16f||!onScreen(f.a,f.h,75))return;
        XY p=pixel(f.a,f.h),front=normScreen(end-p),right{-front.y,front.x};
        float life=bullet?.071f:.151f,k=sat(1-age/life);
        if(k<.01f)return;
        float s=scale*(bullet?5.76f:burn?7.26f:11.74f)*(.64f+.46f*k);
        // The ignition cone points down the actual barrel, including the two
        // laterally offset muzzles on twin guns.
        for(float side:{-1.f,1.f}){
            XY edge=p+right*(s*side*.55f);
            pen.triangle(p-front*(s*.38f),edge,p+front*(s*1.95f),amber,k*.92f);
            if(!bullet&&!burn){
                XY tip=edge+right*(s*side*.78f)-front*(s*.61f);
                pen.line(p,tip,amber,s*.37f,.7f*k);
                pen.line(p,tip,cream,s*.13f,.95f*k);
            }
        }
        pen.glow(p+front*s,s*2.68f,s*2.56f,orange,.69f*k);
        pen.line(p-front*(.25f*s),p+front*(1.34f*s),cream,s*.53f,.94f*k);
        flare(p,s*.82f,amber,k);
    }
    void fire(const Effect& f){
        float age=now-f.begin,t=sat(age/f.life);
        if(age<0||t>=1.f)return;
        Hit h=f.ammo;
        bool rocket=guided(h)||h==Hit::Salvo||h==Hit::Rocket;
        bool below=h==Hit::Torpedo||h==Hit::Depth;
        bool flak=h==Hit::Flak,bomb=h==Hit::Bomb;
        bool laser=h==Hit::Rail||h==Hit::Ion;
        bool bullet=h==Hit::Rifle||h==Hit::Auto||h==Hit::Precision;
        Trajectory path(f,game);P head=path.at(t);
        float length=std::max(1.f,norm(path.delta));
        auto pos=[&](float x){return pixel(path.at(x),path.height(x));};
        XY p0=pos(0),last=pos(1),p=pos(t);
        if(!laser&&!below&&!bomb&&h!=Hit::Drone)muzzle(f,last,age,bullet,rocket);
        if(!onScreen(head,path.height(t),z*(rocket||below?16:9))&&!laser)return;
        if(laser){
            RGB tint=h==Hit::Rail?0xffb844:0x42fed3;
            float k=1-t*t;
            if(game.visible(f.a))flare(p0,10*scale,tint,k);
            XY dir=normScreen(last-p0),right{-dir.y,dir.x};
            int count=std::clamp(int(length*1.3f),8,40);
            for(int i=0;i<count;++i){
                float a=float(i)/count,b=float(i+1)/count;
                if(!game.visible(path.at(a))||!game.visible(path.at(b)))continue;
                auto lo=pos(a),hi=pos(b);
                trail(lo,hi,(h==Hit::Rail?3.55f:2.3f)*scale,tint,paper,k);
                if(fine&&i%3==0)for(float s:{-1.f,1.f}){
                    float r=s*scale*(2.6f+t*6.9f);
                    pen.line(lo+right*r,hi+right*r,tint,1.5f,.8f*k);
                }
            }
            if(game.visible(f.b))flare(last,15*scale,tint,k);
            return;
        }
        if(!game.visible(head))return;
        if(bullet){
            // Firearms are hitscan. Show a short moving streak immediately
            // and a second receding streak for automatic weapons.
            auto streak=[&](float end,float tail,float k){
                end=sat(end);float a=std::max(0.f,end-tail);
                while(a<end&&!game.visible(path.at(a)))a+=.038f;
                if(a>=end||!game.visible(path.at(end)))return;
                XY from=pos(a),to=pos(end);
                float width=scale*(h==Hit::Rifle?.93f:h==Hit::Auto?1.28f:1.58f);
                RGB tint=h==Hit::Precision?0x6aeaff:f.side?0xff9254:0xffca52;
                trail(from,to,width,tint,0xfffbe7,k);
                pen.glow(to,width*5,width*5,tint,.86f*k);
                pen.circle(to,width*1.17f,width*1.17f,paper,0,k);
            };
            float x=sat(.19f+t*1.03f);
            streak(x,h==Hit::Precision?.6f:.28f,(1-.35f*t));
            if(h==Hit::Auto&&t>.16f)streak(x-.33f,.14f,.82f);
            return;
        }
        if(h==Hit::Torpedo){
            P axis=unit(path.delta),orth{-axis.z,axis.x};
            for(float sign:{-1.f,1.f}){
                XY prev=p;
                int pieces=fine?18:8;
                for(int j=1;j<=pieces;++j){
                    float q=float(j)/pieces;
                    float a=t-q*std::min(.66f,11/length);
                    if(a<0||!game.visible(path.at(a)))break;
                    P at=path.at(a)+orth*((.05f+q*1.55f+.086f*std::sin(4.1f*j-age*10))*sign);
                    auto r=pixel(at,-.12f);
                    pen.line(prev,r,steam,scale*(1.7f+q*2.36f),.82f*(1-q));
                    if(j%2==0)pen.glow(r,z*.52f,z*.29f,steam,.81f*(1-q));
                    prev=r;
                }
            }
            pen.glow(p,z*.77f,z*.55f,0x70fff8,.79f);
            return;
        }
        if(rocket||h==Hit::Drone){
            bool jet=h==Hit::Drone;
            float offset=std::min(t,(h==Hit::Rocket?.38f:.59f)/length);
            float exhaust=t-offset;
            XY back=pos(exhaust);
            int steps=fine?19:8;
            // Older exhaust spreads, cools and drifts in a crosswind.
            float life=std::min({.61f,16/length,(jet?.24f:.58f)/f.life});
            for(int i=steps;i>0;--i){
                float s=float(i)/steps,x=exhaust-s*life;
                if(x<0||!game.visible(path.at(x)))continue;
                XY plume=pos(x);
                plume.x+=z*s*(.29f+.1f*std::sin(f.begin+31*s));
                plume.y-=z*s*s*.43f;
                float r=scale*(4.2f+13.f*s)*(jet?.67f:1.f);
                pen.glow(plume,r*1.43f,r*1.19f,jet?0x78eaff:0x4b4540,(1-s)*.42f);
                pen.glow(plume-XY{0,r*.18f},r*1.3f,r,jet?steam:0xfff5e2,(1-s)*.73f);
            }
            XY after=pos(std::max(0.f,exhaust-2.24f/length));
            RGB tint=jet?0x60d6ff:0xff701e;
            if(game.visible(path.at(exhaust))){
                trail(after,back,2.3f*scale,tint,jet?paper:cream);
                flare(back,6.46f*scale,tint,.94f);
            }
            return;
        }
        if(bomb||h==Hit::Depth){
            // Increasing separation of the bomb and its ground shadow
            // is reversed as the height follows its parabolic trajectory.
            if(!below)pen.glow(pixel(head),z*.59f,z*.35f,0x16121a,.75f);
            float span=below?.17f:traceSpan(h,length);
            trail(pos(std::max(0.f,t-span)),p,.95f*scale,steam,paper,.46f);
            if(z<11)pen.circle(p,2.2f,2.8f,ink);
            return;
        }
        const bool arc=h==Hit::HE||h==Hit::Naval;
        RGB tint=flak?0x61d9ff:arc?0xff7424:0xff9627;
        int n=arc?10:4;
        float span=std::min(t,arc?traceSpan(h,length):flak?.26f:.31f);
        XY prev=p;
        for(int i=1;i<=n;++i){
            float q=float(i)/n,x=t-span*q;
            if(!game.visible(path.at(x)))break;
            XY a=pos(x);
            float k=(1.06f-q);
            float thick=scale*((arc?3.3f:2.48f)*k+.57f);
            trail(a,prev,thick,tint,flak?steam:cream,.14f+.86f*k);
            if(fine&&arc&&i>3)pen.glow(a,scale*(4+i),scale*(3+i),0xffdeac,k*.49f);
            prev=a;
        }
        flare(p,scale*(arc?8.44f:5.89f),tint,1);
        pen.circle(p,scale*(arc?2.71f:1.97f),scale*(arc?2.71f:1.97f),0xfffadd);
        if(arc&&fine)pen.glow(pixel(head),z*.33f,z*.21f,0x2e211a,.63f);
    }
    void debris(const Effect& f,float age,float seed,float size,bool sparks,RGB tint,int count){
        P away=unit(f.a-f.b);
        float base=angle(away);
        for(int i=0;i<count;++i){
            float j=noise(seed,i+1),v=noise(seed,i+21);
            float life=f.life*(.42f+.49f*v);
            float t=age/std::max(.04f,life);
            if(t>=1)continue;
            float dir=norm2(away)<.09f?i*2.398f+seed:base+(j-.5f)*4.6f;
            P ejection=aim(dir)*(size*(.59f+1.37f*j));
            float lift=size*(.25f+.75f*v);
            auto point=[&](float at){
                float h=std::max(.04f,f.h*(1-at)+4*at*(1-at)*lift);
                return pixel(f.a+ejection*at,h);
            };
            XY q=point(t),tail=point(std::max(0.f,t-(sparks?.19f:.1f)));
            float fade=1-t*t;
            if(!sparks&&(i%3)==0){
                pen.line(tail,q,0x2f241f,scale*(1.5f+j*3),fade);
                pen.line(tail,q,0x967256,scale*1.5f,.86f*fade);
                continue;
            }
            pen.line(tail,q,tint,scale*(1.7f+1.57f*j),.75f*fade);
            pen.line(tail+(q-tail)*.47f,q,0xfffacc,scale*(1.f+.65f*j),fade);
            if(fine)pen.glow(q,scale*6.21f,scale*6.21f,tint,.79f*fade);
        }
    }
    void impact(const Effect& f){
        float age=now-f.begin,t=sat(age/f.life);
        if(age<0||t>=1||!onScreen(f.a,f.h,(f.radius*2.6f+2)*z))return;
        const float r=f.radius,px=std::max(4.f,r*z);
        const float seed=f.a.x*.8f+f.a.z+f.begin;
        const bool direct=f.kind==Fx::Hit;
        const bool ballistic=f.ammo==Hit::Rifle||f.ammo==Hit::Auto||f.ammo==Hit::Precision;
        bool cold=f.ammo==Hit::Ion||f.ammo==Hit::Flak||f.ammo==Hit::Precision;
        RGB tint=cold?0x5cdeff:amber;
        auto origin=pixel(f.a,f.h);
        float k=(1-t)*(1-t),blast=sat(1-t*3.8f);
        if(ballistic){
            flare(origin,scale*(f.ammo==Hit::Rifle?4.1f:6.67f),tint,k);
            debris(f,age,seed,r*1.37f,true,tint,fine?5:3);
            if(fine)pen.glow(origin-XY{0,px*t},px*(.53f+t),px,0x4d4843,.52f*std::sin(pi*t));
            return;
        }
        const bool large=!direct&&r>=1.27f;
        float spread=std::sqrt(t);
        // Separate ground shock, dust and incandescent fragments. The soot
        // underneath this fireball is projected by the terrain shader.
        if(f.h<1.65f&&r>.72f){
            float ring=px*1.68f*std::sqrt(std::min(1.f,t*1.46f));
            pen.circle(pixel(f.a),ring,ring*sy,tint,scale*(2.52f+5.45f*k),.42f*k);
            pen.circle(pixel(f.a),ring,ring*sy,0xfff4d6,scale*1.65f,k);
            if(large&&fine)for(int i=0;i<12;++i){
                float turn=seed+i*.5236f;
                P offset=aim(turn)*(r*spread*(.93f+.46f*noise(seed,i)));
                float extent=px*(.27f+.39f*t);
                pen.glow(pixel(f.a+offset,.11f+t*.72f),extent*1.5f,extent,0xd6ae80,k*.84f);
            }
        }
        int plumes=large?(fine?10:6):4;
        for(int i=0;i<plumes;++i){
            float u=noise(seed,i),v=noise(seed,i+9);
            float life=sat((t-u*.125f)*1.14f);
            if(life<=0)continue;
            float angle=seed+i*2.3964f+.53f*life;
            P drift=aim(angle)*(r*(.26f+.74f*u)*std::sqrt(life))+P{life*life*r*.65f,0};
            float rise=f.h+.04f+r*(.4f+.91f*v)*life;
            XY smoke=pixel(f.a+drift,rise);
            float diameter=px*(.36f+.51f*life+.14f*v);
            float soot=std::sin(pi*life)*(.73f-.36f*life);
            pen.glow(smoke,diameter*1.58f,diameter*1.48f,0x2f271f,soot);
            if(large)pen.glow(smoke-XY{diameter*.13f,diameter*.2f},diameter,diameter,0x897567,soot*.56f);
            float burn=sat(1-life*(1.52f+v*.77f));
            if(burn>0){
                float radius=px*(.24f+.49f*v)*(.33f+std::sin(pi*std::sqrt(burn)));
                pen.glow(smoke,radius*1.38f,radius*1.35f,cold?0x52afff:0xff3908,burn);
                pen.glow(smoke,radius*.89f,radius*.95f,cold?steam:0xffae22,std::min(1.f,burn*1.66f));
                if(burn>.37f)pen.glow(smoke,.54f*radius,.63f*radius,0xffefaa,burn);
            }
        }
        float bright=std::max(blast,.88f*k);
        pen.glow(origin,px*1.31f,px*1.27f,cold?0x32adff:orange,bright);
        pen.glow(origin,px*.93f,px*.98f,cold?steam:0xffad24,bright);
        pen.glow(origin,px*.56f,px*.51f,0xfff5cb,bright);
        if(blast>0){
            pen.glow(origin,px*2.28f,px*.18f,tint,.77f*blast);
            pen.circle(origin,px*.29f*blast,px*.26f*blast,cream,0,blast);
        }
        debris(f,age,seed,r*1.11f,direct,tint,large?(fine?22:13):fine?11:6);
        if(cold&&t<.6f)pen.circle(origin,px*spread,px*spread,steam,1.81f,1-t/.6f);
    }
    void water(const Effect& f){
        float t=sat((now-f.begin)/f.life);
        if(t>=1||!onScreen(f.a,f.h,(f.radius*2.6f+2)*z))return;
        float r=std::max(5.f,f.radius*z),fade=1-t;
        XY o=pixel(f.a,-.15f);
        float seed=f.a.z+f.begin;
        pen.glow(o,1.26f*r,r,0x3cc2f5,fade);
        for(int j=0;j<3;++j){
            float u=t-.105f*j;
            if(u<0)continue;
            float radius=std::sqrt(u)*r*1.6f;
            pen.circle(o,radius,radius*sy,steam,(4-j)*scale,fade*.92f);
            pen.circle(o,radius*.92f,radius*.92f*sy,paper,scale,fade*.66f);
        }
        for(int i=0;i<(fine?28:14);++i){
            float w=noise(seed,i),v=noise(seed,i+30);
            float q=sat(t/(.59f+v*.41f));
            if(q>=1)continue;
            P dir=aim(i*2.4f+seed)*((.33f+1.04f*w)*f.radius);
            auto arc=[&](float u){
                return pixel(f.a+dir*u,-.1f+(1.91f-w+.31f*v)*f.radius*u*(1-u)*4);
            };
            float drop=scale*(.67f+v*1.94f);
            auto head=arc(q);
            pen.line(arc(std::max(0.f,q-.102f)),head,0x89e5ff,drop*1.9f,fade);
            pen.line(arc(std::max(0.f,q-.073f)),head,paper,drop,.93f*fade);
            pen.glow(head,drop*3.58f,drop*3.81f,steam,fade);
            if(i%3==0){
                XY base=pixel(f.a+dir*(.58f*t),f.radius*.56f*std::sin(pi*q));
                pen.glow(base,r*.78f,r*(.59f+.61f*v),0xd2f8ff,.61f*fade);
            }
        }
    }
    void dust(const Effect& f){
        float t=sat((now-f.begin)/f.life);
        if(t>=1||!onScreen(f.a,.1f,f.radius*z*1.8f))return;
        for(int j=0;j<7;++j){
            float r=f.radius;
            P dir=aim(f.a.x+j*2.386f);
            auto mid=pixel(f.a+dir*(r*std::sqrt(t)*.92f),.12f+t*.46f*r);
            float size=z*r*(.29f+.44f*t);
            pen.glow(mid,size*1.5f,size,0xc59871,(1-t)*.83f);
            pen.glow(mid-XY{0,3},size,size*.82f,0xffe0ad,(1-t)*.74f);
        }
    }
};
}
void App::collectBattleEffects(){
    auto& g=sim();BattleFX scene{particles,g,view,g.clock+tween()*timeStep};
    for(auto& f:g.effects){
        if(f.kind==Fx::Boom||f.kind==Fx::Hit)scene.impact(f);
        else if(f.kind==Fx::Splash)scene.water(f);
        else if(f.kind==Fx::Dust)scene.dust(f);
    }
    for(auto& f:g.effects)if(f.kind==Fx::Fire)scene.fire(f);
}
void App::collectUnitEffects(){
    const auto& g=sim();
    auto r=view.area;
    const float size=view.zoom,sy=std::sin(view.elevation);
    auto cam=[&](P p,float y=0.f){return view.project(p,y);};
    auto ring=[&](P p,float radius,RGB color,float thick,float a){
        float d=radius*size;XY at=cam(p);
        if(thick>0)particles.circle(at,d,d*sy,ink,thick+2,.57f*a);
        particles.circle(at,d,d*sy,color,thick,a);
    };
    for(auto& e:g.entities)if(e.alive&&g.shown(e)&&r.inset(-170).contains(cam(e.p,e.altitude))){
        auto& info=e.spec();
        if(e.shield>0&&size>=8.f){
            const float range=collider(e.kind)+.48f;
            float alpha=bound(e.shield,0.f,1.f);
            XY top=cam(e.p,e.altitude+info.height*.58f);
            float impact=(g.clock+tween()*timeStep-e.lastHit)/.34f;
            if(impact>=0&&impact<1){
                float light=(1-impact)*(1-impact)*(crowdedBattle?.55f:1.f);
                float radius=range*size*(.55f+.63f*std::sqrt(impact));
                particles.glow(top,range*size*1.55f,range*size*1.21f,0x70efff,.6f*light);
                particles.circle(top,radius,radius*.93f,0xbaffff,2.9f,.91f*light);
                alpha=std::max(alpha,light);
            }
            particles.circle(top,range*size,range*size,cyan,0,.096f*alpha);
            particles.circle(top,range*size,range*size,0x99edff,1.67f,.71f*alpha);
            for(int i=0;i<3;i++){
                float phi=g.clock*1.45f+i*2*pi/3;
                P left=e.p+aim(phi)*range,right=e.p+aim(phi+.57f)*range;
                particles.line(cam(left,e.altitude+info.height*.61f),cam(right,e.altitude+info.height*.61f),paper,2.51f,.87f*alpha);
            }
        }
        if(e.moving&&(g.atSea(e)||flying(e.kind))&&!e.hiddenSub()){
            bool water=g.atSea(e);P fwd=aim(e.yaw),right{-fwd.z,fwd.x};
            float beam=water?info.depth*.28f:info.depth*.36f;
            float aft=info.width*.4f;
            for(float side:{-1.f,1.f})for(int n=0;n<4;n++){
                auto tail=[&](float t){
                    float spread=water?t*.43f+.06f*std::sin(8*t+wall*3):0.f;
                    return cam(e.p-fwd*(aft+t)+right*((beam+spread)*side),water?-.53f:e.altitude+.22f);
                };
                float t=n*(water?.94f:1.25f);
                particles.line(tail(t),tail(t+(water?.94f:1.25f)),water?0xbaeffb:0xe8fafa,
                    water?2.25f:1.66f,(4-n)*(water?.105f:.061f));
            }
        }
        if(e.moving&&vehicle(e.kind)){
            for(int j=0;j<3;j++){
                float t=std::fmod(wall*1.79f+.32f*j,1.f);
                XY p=cam(e.p-aim(e.yaw)*(info.width*.4f+t*1.48f),.08f);
                particles.glow({p.x+std::sin(t*5+e.id)*4,p.y},size*(.32f+t*.63f),size*(.24f+t*.39f),0xffdda3,.46f*(1-t));
            }
        }
    }
    P pulseOrigin{};
    float pulseTime=-1;
    unsigned activeRays=0;
    for(auto& f:g.effects){
        if(!g.visible(f.a)&&!g.visible(f.b))continue;
        float t=bound((g.clock+tween()*timeStep-f.begin)/f.life,0.f,1.f),fade=1-t;
        XY p=cam(f.a,f.h);
        float radius=f.radius*size;
        switch(f.kind){
        case Fx::Bulwark:{
            particles.glow(p,radius,radius*sy,f.side?danger:cyan,.41f*fade);
            float wave=std::sqrt(t);
            RGB tint=f.side?0xff9663:0x72dfff;
            // Segmented armour plates travel out along the shock front.
            for(int j=0;j<20;++j){
                float a=j*2*pi/20+.14f*t;
                P startPlate=f.a+aim(a)*(f.radius*wave),endPlate=f.a+aim(a+.299f)*(f.radius*wave);
                float ht=(j%2?.88f:1.29f)*std::sin(wave*pi);
                XY lower=cam(startPlate),lip=cam(startPlate,ht),end=cam(endPlate),corner=cam(endPlate,ht);
                particles.triangle(lower,lip,end,tint,.26f*fade);
                particles.triangle(lip,corner,end,tint,.26f*fade);
                particles.line(lip,corner,paper,2.2f,fade);particles.line(lower,lip,tint,1.5f,fade);
            }
            ring(f.a,f.radius*wave,tint,4.5f,fade);
            ring(f.a,f.radius*wave*.87f,gold,2.22f,fade);
            break;
        }
        case Fx::Dash:{
            P line=f.b-f.a,dir=unit(line),right{-dir.z,dir.x};
            RGB tint=f.side?0xff885b:0x4ef1ce;
            for(float s:{-1.f,1.f}){
                XY prev=cam(f.a,1.f);
                for(int j=1;j<=15;j++){
                    float a=j/15.f;
                    P q=f.a+line*a+right*(std::sin(a*pi)*s*(.44f+t*1.48f));
                    XY tip=cam(q,.88f+.62f*std::sin(a*pi));
                    particles.line(prev,tip,tint,9.55f*fade,.35f*fade);
                    particles.line(prev,tip,paper,1.9f,fade);
                    prev=tip;
                }
            }
            particles.line(cam(f.a,.81f),cam(f.b,.81f),tint,4.28f,fade);
            ring(f.b,.57f+2.47f*t,tint,3.2f,fade);
            ring(f.a,.46f+1.65f*t,paper,1.77f,fade);
            break;
        }
        case Fx::Arc:{
            XY end=cam(f.b,f.h2);
            if(!g.visible(f.a)||!g.visible(f.b))break;
            particles.glow(end,25,25,f.side?0xff7cb2:0x4fdbff,.87f*fade);
            // A pulse affects every vehicle, but a knot of thirty long
            // bolts would hide the entire column. Retain every endpoint
            // and one bolt in each direction. Weapon arcs are independent.
            if(f.ammo==Hit::None){
                if(f.a!=pulseOrigin||f.begin!=pulseTime){
                    pulseOrigin=f.a;pulseTime=f.begin;activeRays=0;
                }
                unsigned sector=unsigned((angle(f.b-f.a)+pi)*6/pi)%12;
                if(activeRays&(1u<<sector))break;
                activeRays|=1u<<sector;
            }
            XY prior=p;
            RGB hue=f.side?0xff97ca:0x65ecff;
            for(int i=1;i<=11;i++){
                float a=i/11.f,phase=i*17.61f+float(g.frame)*3.41f+f.a.x;
                float offset=bound(size*.21f,2.5f,10.f)*std::sin(pi*a);
                XY dest=p+(end-p)*a+XY{std::sin(phase),std::cos(phase*2.7f)}*offset;
                particles.line(prior,dest,hue,8,.27f*fade);
                particles.line(prior,dest,hue,3.85f,fade);
                particles.line(prior,dest,0xf4fdff,1.57f,fade);
                if(i%3==2&&size>9)particles.glow(dest,11,11,hue,.65f*fade);
                prior=dest;
            }
            particles.circle(end,5+4*t,5+4*t,hue,2,fade);
            break;
        }
        case Fx::Sonar:
            for(int i=0;i<3;i++)if(t>.155f*i)ring(f.a,f.radius*(t-.155f*i),0x63ffdb,2.24f,1-t*t);
            break;
        case Fx::Emp:{
            particles.glow(p,radius*1.2f,radius*sy,0x684dff,.43f*fade);
            particles.glow(p,radius*.26f,radius*.44f,0xbe89ff,.86f*fade);
            float wave=std::sqrt(t);
            ring(f.a,f.radius*wave,0xd196ff,6.5f,fade*.52f);
            ring(f.a,f.radius*wave,0xf4dcff,2.2f,fade);
            particles.circle(p,radius*t,radius*t*sy,0x8b72ff,2.25f,fade);
            for(int i=0;i<16;i++){
                P unitDir=aim(i*.3927f);
                XY outer=cam(f.a+unitDir*(f.radius*std::sqrt(t)));
                XY mid=cam(f.a+unitDir*(f.radius*t*.75f),f.h*.55f);
                mid.x+=std::sin(t*41+i)*size;
                particles.glow(outer,18,18,0xc88fff,.96f*fade);
                particles.line(outer,mid,0xe9baff,1.55f,fade*.9f);particles.line(mid,p,0xafacff,1.43f,fade*.76f);
            }
            break;
        }
        case Fx::Flare:
            for(int i=0;i<9;i++){
                P d=aim(i*2.42f);
                XY end=cam(f.a+d*(t*f.radius),f.h*(1-t*t));
                XY behind=cam(f.a+d*(t*f.radius*.69f),f.h*(1-.53f*t*t));
                particles.glow(end,23,23,0xff8225,.94f*fade);
                particles.line(behind,end,0xff632d,2.7f,.81f*fade);particles.circle(end,4.4f,4.4f,0xff9931,0,fade);
                particles.circle(end,2.27f,2.27f,0xfff6ac,0,fade);
            }
            break;
        case Fx::Pulse:
            particles.glow(p,radius*1.24f,radius*sy,cyan,.58f*fade);
            ring(f.a,f.radius*std::sqrt(t),cyan,2.4f,fade);
            ring(f.a,f.radius*t,paper,1.47f,fade);
            break;
        case Fx::Deploy:{
            float frontRadius=f.radius*(1+.4f*t);
            ring(f.a,frontRadius,good,2.3f,fade);
            for(int j=0;j<8;++j){
                P marker=f.a+aim(j*pi*.25f)*frontRadius;
                auto tip=cam(marker,2.46f*(1-fade*fade));
                particles.line(cam(marker),tip,good,2.6f,.81f*fade);
                particles.glow(tip,14,14,good,.92f*fade);
            }
            break;
        }
        case Fx::Heal:{
            XY cross=p-XY{0,17*t};
            particles.glow(cross,18,18,good,.73f*fade);
            float s=bound(size*.23f,3.5f,7.f);
            particles.line(cross-XY{0,s},cross+XY{0,s},good,2.76f,fade);
            particles.line(cross-XY{s,0},cross+XY{s,0},good,2.76f,fade);
            if(size>12)particles.circle(cam(f.a),size*(.6f+.51f*t),size*(.6f+.51f*t)*sy,good,1.4f,fade);
            break;
        }
        default:break;
        }
    }
}
}
