#include "app.hpp"
#include "protocol_targets.hpp"

namespace forge {
namespace {
using D=ProtocolId;
bool fieldVisible(const Game& g,const ProtocolField& a){
    return g.observerDraw||!a.side||g.visible(a.p);
}
RGB beam(D id,int side){
    if(side)return 0xff7054;
    switch(id){
    case D::Swarm:return 0x69ffbc;
    case D::EMP:return 0xb9a0ff;
    case D::Mines:case D::Run:case D::Reactor:case D::Flare:return 0xffb154;
    default:return 0x5eedff;
    }
}
// Render corridor geometry from the actual spawn. A remote east player
// controls UI side zero but still flies in from the eastern edge.
ProtocolField physical(const App& app,ProtocolField field){
    if(app.east())field.side=1-field.side;
    return field;
}
P targetAt(const App& app,const ProtocolField& a,int n){
    return strikePoint(app.sim().arena,physical(app,a),n);
}
P swarmAt(P p,float age,int i){
    return p+aim(age*.052f+i*pi*.5f)*(5.88f+std::cos(age*.07f+i)*1.7f);
}
float swarmHeight(float age,int i){return 2.95f+.51f*std::cos(age*.09f+i);}
float strikeTime(int n){return float(strikeTick(n));}
// Align the run, the release point and the falling bombs in simulation time.
P flightVector(const App& app,const ProtocolField& a){
    return (targetAt(app,a,1)-targetAt(app,a,0))*(1.f/impactStrideTicks);
}
P minePos(P p,int j){return p+(j?aim((j-1)*pi*.5f+.55f)*3.42f:P{});}
}
void App::collectProtocolFields(){
    auto& g=sim();
    for(auto& a:g.protocolFields){
        if(!fieldVisible(g,a))continue;
        float age=g.frame-a.begin+tween();
        auto& spec=protocolSpec(a.id);
        P p=a.p;
        int s=a.side;
        auto object=[&](int mesh,P t,float y,float yaw,float size,float bank=0,float pitch=0){
            if(view.area.inset(-100).contains(view.project(t,y)))
                figures.push_back({mesh,{t.x,y,t.z},yaw,{size,size,size},Mat::Solid,0,bank,pitch});
        };
        if(a.id==D::Drop&&age<spec.delay){
            for(int i=0;i<4;++i){
                float t=age/spec.delay,drift=.65f*std::sin(age*.23f+i*3);
                P at=p+aim(.78f+i*pi*.5f)*(2.45f+drift*(1-t))+P{(1-t)*(1-t)*-4,0};
                float y=(1-t)*(9.85f+.74f*i),yaw=angle(at-p);
                object(Art::part(i==3?K::Sapper:i==1?K::Rocket:K::Rifle,livery(s)),at,y,yaw,1,drift*.12f);
                object(Art::canopy+s,at,y,yaw,1,drift*.12f);
            }
        }else if(a.id==D::Run){
            P v=flightVector(*this,a);
            float run=age-strikeTime(0)+9;
            P path=targetAt(*this,a,0)+v*run;
            if(run>-33){
                float flyby=std::max(0.f,run-24);
                object(Art::part(K::Bomber,livery(s)),path,9+flyby*flyby*.092f,angle(v),1.23f,
                       flyby*.058f,flyby*.062f);
            }
            for(int n=0;n<corridorCount;++n){
                float remaining=strikeTime(n)-age;
                if(remaining>0&&remaining<=9&&g.arena.inside(targetAt(*this,a,n))){
                    float fall=1-remaining/9.f;
                    object(Art::bomb+s,targetAt(*this,a,n)-v*remaining,8.5f*(1-fall*fall),angle(v),1.22f,0,-fall*1.21f);
                }
            }
        }else if(a.id==D::Mines){
            for(int j=0;j<5;++j){
                float t=bound((age-j)*1.f/(spec.delay-j),0.f,1.f);
                object(Art::mine+livery(s),minePos(p,j),8*(1-t*t),age*.2f,1.3f);
            }
        }else if(a.id==D::Swarm){
            for(int i=0;i<4;++i)object(Art::drone+livery(s),swarmAt(p,age,i),swarmHeight(age,i),age*.052f+(i+1)*pi*.5f,1.2f,.19f);
        }
    }
}
void App::protocolOnMap(){
    const auto& g=sim();
    auto rect=miniMap();
    auto draw=[&](const ProtocolField& a,RGB c,bool preview){
        if(!fieldVisible(g,a))return;
        auto& d=protocolSpec(a.id);
        XY q=miniPoint(a.p);
        float sz=std::max(3.f,d.radius*rect.w/g.arena.spanX());
        if(a.id==D::Run){
            StrikeFootprint hits(g.arena,physical(*this,a),g.frame);
            if(!hits.count)return;
            XY p1=miniPoint(hits.points[0]),p2=miniPoint(hits.points[hits.count-1]);
            if(hits.count==1){art.circle(p1,sz,sz,c,2.1f);return;}
            art.line(p1,p2,c,2*sz,.46f);
            art.line(p1,p2,paper,1.2f,.85f);
            art.circle(p2,2,2,paper);
        }else{
            art.circle(q,sz,sz,c,0,preview?.23f:.12f);
            art.circle(q,sz,sz,c,preview?1.9f:1.4f,.92f);
        }
    };
    for(auto& a:g.protocolFields)draw(a,beam(a.id,a.side),false);
    if(mode==Mode::Protocol&&!popup()&&(rect.contains(mouse)||battlefieldAt(mouse))){
        P p=rect.contains(mouse)?miniWorld(mouse):view.world(mouse);
        if(g.arena.inside(p))draw({supportId,0,p,g.frame},g.protocolIssue(0,supportId,p).empty()?gold:danger,true);
    }
}
void App::collectProtocolEffects(){
    const auto& g=sim();
    const float z=view.zoom,sy=std::sin(view.elevation);
    auto at=[&](P p,float h=0.f){return view.project(p,h);};
    auto mark=[&](XY o,std::wstring_view name,RGB c){
        float length=std::max(76.f,14.f*name.length()+20);
        o.x=bound(o.x,view.area.x+length*.5f+8,view.area.right()-length*.5f-8);
        Rect frame{o.x-length*.5f,o.y-12,length,25};
        if(frame.y<view.area.y+2||frame.bottom()>h()-66)return;
        battleCaptions.push_back({frame,std::wstring(name),c});
    };
    auto draw=[&](ProtocolField a,bool preview){
        if(!fieldVisible(g,a))return;
        D id=a.id;const auto& d=protocolSpec(id);
        const float age=preview?0:g.frame-a.begin+tween();
        const float r=d.radius,pixels=r*z;
        P p=a.p;
        XY center=at(p);
        if(!view.area.inset(-pixels-15*z).contains(center))return;
        auto issue=preview?g.protocolIssue(0,id,p):std::wstring{};
        RGB c=!issue.empty()?danger:preview?gold:beam(id,a.side);
        float seconds=preview?wall:age*timeStep;
        bool warning=d.delay&&age<d.delay;
        float fraction=d.delay?bound(age/d.delay,0.f,1.f):1;
        float fade=preview||warning?1.f:bound((d.duration+d.delay-age)*.14f,0.f,1.f);
        auto edge=[&](float a0,float h=0.f,float scale=1.f){
            return at(p+aim(a0)*(r*scale),h);
        };
        auto sweep=[&](float rr,float h,float a0,float span,RGB tone,float thickness,float alpha,int steps=14){
            auto prev=edge(a0,h,rr);
            for(int i=1;i<=steps;i++){
                auto q=edge(a0+span*i/steps,h,rr);
                particles.line(prev,q,tone,thickness,alpha*fade);
                prev=q;
            }
        };
        auto elapsedRing=[&](){
            float left=1-bound((age-d.delay)/d.duration,0.f,1.f);
            if(left>.003f)sweep(1.02f,0,pi*.5f,2*pi*left,c,2.15f,.88f,55);
        };
        // Keep the entire footprint of isolated targets. For troops packed
        // shoulder-to-shoulder, use a small hollow diamond at each pair of
        // feet instead of stacking brackets over the neighbouring sprites.
        struct Target {XY point;float x,y;RGB tone;bool structure;};
        std::vector<Target> targets;
        auto bracket=[&](const Entity& u,RGB tone){
            if(z<6.5f||!g.shown(u))return;
            XY point=at(u.p,u.altitude);
            if(!view.area.inset(-90).contains(point))return;
            bool structure=building(u.kind);
            float x=std::max(6.f,z*(structure?u.spec().width*.5f+.13f:collider(u.kind)+.24f));
            float y=std::max(4.f,z*sy*(structure?u.spec().depth*.5f+.13f:collider(u.kind)+.24f));
            targets.push_back({point,x,y,tone,structure});
        };
        auto drawBrackets=[&](bool dangerZone){
            float pulse=dangerZone?.91f+.09f*std::sin(seconds*13):.91f;
            for(auto& target:targets){
                auto [point,x,y,tone,structure]=target;
                bool crowded=targets.size()>=6&&!structure&&std::any_of(targets.begin(),targets.end(),[&](const Target& other){
                    return &target!=&other&&std::abs(other.point.x-point.x)<x+other.x+3
                        &&std::abs(other.point.y-point.y)<y+other.y+3;
                });
                if(crowded){
                    float dim=bound(y*.54f,3.5f,dangerZone?6.f:4.5f);
                    XY corners[]={point-XY{dim,0},point-XY{0,dim},point+XY{dim,0},point+XY{0,dim}};
                    for(int j=0;j<4;j++)particles.line(corners[j],corners[(j+1)%4],ink,4.5f,.85f);
                    for(int j=0;j<4;j++)particles.line(corners[j],corners[(j+1)%4],tone,2.3f,pulse);
                    continue;
                }
                float size=std::clamp(std::min(x,y)*(dangerZone?.72f:.58f),3.f,dangerZone?16.f:8.f);
                for(float dx:{-1.f,1.f})for(float dy:{-1.f,1.f}){
                    XY corner=point+XY{x*dx,y*dy};
                    for(XY leg:{XY{0,-dy*size},XY{-dx*size,0}}){
                        particles.line(corner,corner+leg,ink,dangerZone?6.1f:3.5f,dangerZone?.9f:.65f);
                        particles.line(corner,corner+leg,tone,dangerZone?3.7f:1.84f,pulse);
                    }
                }
            }
        };
        if(id==D::Run){
            StrikeFootprint hits(g.arena,physical(*this,a),g.frame);
            if(!hits.count){
                if(!issue.empty())mark(center,issue,danger);
                return;
            }
            bool risk=false;
            auto exposed=[&](const auto& group){
                for(auto& u:group)if(u.side==0&&hits.hits(u)){
                    risk=true;bracket(u,0xff5836);
                }
            };
            if(!spectator&&issue.empty()){exposed(g.entities);exposed(g.houses);exposed(g.relays);}
            auto v=unit(flightVector(*this,a));P side{-v.z,v.x};
            P from=hits.points[0],to=hits.points[hits.count-1];
            float phase=std::fmod(seconds*.88f,1.f);
            if(hits.count>1)for(float s:{-1.f,1.f}){
                P lo=from+side*(r*s),hi=to+side*(r*s);
                particles.line(at(lo),at(hi),ink,4.6f,.58f);
                particles.line(at(lo),at(hi),c,2.15f,.95f);
                for(int i=0;i<9;++i){
                    P startMark=lo+(to-lo)*((i+phase)/9);
                    particles.line(at(startMark),at(startMark+v*.92f),paper,2.65f,.79f);
                }
            }
            auto endCap=[&](P t,float offset){
                XY prev=at(t+side*(r*offset));
                for(int i=1;i<=18;++i){
                    float theta=i*pi/18;
                    XY next=at(t+(side*std::cos(theta)+v*std::sin(theta))*(r*offset));
                    particles.line(prev,next,ink,4.6f,.58f);
                    particles.line(prev,next,c,2.15f,.95f);prev=next;
                }
            };
            endCap(from,-1);endCap(to,1);
            for(int index=0;index<hits.count;++index){
                int n=index+hits.first;
                float until=strikeTime(n)-age;
                P hit=hits.points[index];auto q=at(hit);
                particles.glow(q,pixels*1.08f,pixels*sy,c,preview?.28f:.17f+.24f*bound(1-until*.05f,0.f,1.f));
                const float indicator=preview?1.f:bound(until/19.f,.07f,1.f);
                if(until<19&&!preview)particles.circle(q,pixels*indicator,pixels*sy*indicator,c,2.4f,.82f);
                if(n%2){
                    for(float s:{-1.f,1.f}){
                        XY tail=at(hit+side*(s*1.58f)-v*.8f),tip=at(hit+v*.85f);
                        particles.line(tail,tip,ink,5.f,.58f);
                        particles.line(tail,tip,paper,2.4f,.91f);
                    }
                }else particles.circle(q,3,3,c);
            }
            if(!preview){
                P velocity=flightVector(*this,a);
                float time=age-strikeTime(0)+9;
                if(time>-33){
                    float up=std::max(0.f,time-24);
                    P head=targetAt(*this,a,0)+velocity*time;
                    for(float s:{-1.f,1.f}){
                        P engine=head-v*1.5f+side*(s*.85f);
                        XY light=at(engine,9+up*up*.092f);
                        particles.glow(light,z*.7f,z*.68f,0xff661d,.9f);
                        particles.line(light,at(engine-v*1.1f,9+up*up*.092f),0xffdfa6,2.4f,.9f);
                        for(int n=1;n<=16;++n){
                            float trailUp=std::max(0.f,up-.63f*n);
                            XY puff=at(engine-v*(.65f*n),9+.092f*trailUp*trailUp);
                            particles.glow(puff,z*(.45f+n*.042f),z*.51f,0xffefd9,.31f*(1-n/17.f));
                        }
                    }
                }
            }
            drawBrackets(true);
            mark({center.x,center.y-std::min(pixels*sy+55,170.f)},!issue.empty()?issue:
                a.side?L"敌方轰炸  ·  立即疏散":risk?L"友军在轰炸区  ·  小心误伤":
                preview?L"连续轰炸  ·  注意友军":L"掠火走廊",risk?danger:c);
            return;
        }
        if(preview&&issue.empty()&&(id==D::EMP||id==D::Frenzy||id==D::Dome||id==D::Swarm)){
            for(auto& u:g.entities)if(u.alive&&close(u.p,p,r)){
                if(id==D::EMP){
                    if(u.side&&empTarget(u))bracket(u,0xe7b5ff);
                }else if(!u.side){
                    if(id==D::Frenzy&&rushingUnit(u))bracket(u,0xffb65a);
                    if(id==D::Dome&&!u.silenced())bracket(u,cyan);
                    if(id==D::Swarm&&mechanical(u)&&(u.ratio()<1||u.disarmed>0))bracket(u,good);
                }
            }
        }
        if(preview||warning){
            float intensity=preview?.89f:.71f+.19f*std::sin(8*seconds);
            particles.glow(center,pixels*1.16f,pixels*sy*1.16f,c,.19f);
            particles.circle(center,pixels,pixels*sy,c,1.35f,.71f);
            for(int j=0;j<8;j++){
                float t=j*pi/4;
                sweep(1,0,t-.118f,.236f,c,3.4f,intensity,5);
                particles.line(edge(t,0,.93f),edge(t,0,1.06f),paper,1.65f,.85f);
            }
            if(!preview){
                float size=pixels*(1-fraction);
                particles.circle(center,size,size*sy,c,2.4f,.84f);
                if(id==D::Reactor){
                    particles.glow(center,z*(1+fraction*2),z*2,0xff4321,.9f);
                    particles.circle(center,4,4,0xffdfac);
                }else if(id==D::EMP){
                    particles.glow(at(p,4*(1-fraction)),26,26,c,.9f);
                    for(int j=0;j<3;++j){
                        float t=seconds*3+j*2*pi/3;
                        particles.line(edge(t,0,1-fraction),at(p,4*(1-fraction)),c,1.5f,.64f);
                    }
                }
            }
            if(id==D::Mines||id==D::Drop){
                for(int j=0;j<(id==D::Drop?4:5);++j){
                    auto q=at(id==D::Mines?minePos(p,j):p+aim(.78f+j*pi*.5f)*2.45f);
                    particles.circle(q,z*.45f,z*.45f*sy,c,1.7f,.86f);
                }
            }
            if(preview){
                particles.line(center-XY{7,0},center+XY{7,0},c,1.7f);particles.line(center-XY{0,7},center+XY{0,7},c,1.7f);
            }
            drawBrackets(false);
            if(preview||a.side||id==D::Reactor)mark({center.x,center.y+std::min(pixels*sy+23,153.f)},
                !issue.empty()?issue:id==D::Reactor?L"残骸殉爆":a.side?L"敌方"+std::wstring(d.name):std::wstring(d.name),c);
            return;
        }
        if(d.duration<2)return;
        particles.circle(center,pixels,pixels*sy,c,1.5f,.44f*fade);
        elapsedRing();
        if(id==D::Dome){
            float unfold=bound(age/8.f,0.f,1.f);
            particles.dome(center,pixels,.82f*unfold*(2-unfold),sy,view.yaw,seconds,c,fade);
            for(int j=0;j<8;++j){
                float angle=j*pi*.25f+seconds*.6f;
                sweep(1,.08f,angle,.32f,0xc9fffe,3,.87f,8);
                auto q=edge(angle);particles.glow(q,z*1.8f,z*1.8f,c,.67f*fade);
            }
        }else if(id==D::Survey||id==D::Flare){
            float angle=seconds*(id==D::Flare?2.07f:1.68f);
            for(int j=1;j<=18;++j)
                particles.triangle(center,edge(angle-j*.043f),edge(angle-(j-1)*.043f),c,.18f*fade*(1.f-j/19.f));
            particles.line(center,edge(angle),c,2.25f,.81f*fade);
            for(int j=0;j<24;++j)particles.line(edge(j*pi/12),edge(j*pi/12,0,j%3?.961f:.915f),c,1.3f,.61f*fade);
            float spread=std::fmod(seconds*.77f,1.f);
            particles.circle(center,pixels*spread,pixels*sy*spread,c,1.6f,.57f*(1-spread)*fade);
            XY top=at(p,4.36f+.26f*std::sin(seconds*3.14f));
            particles.line(center,top,c,1.3f,.8f*fade);
            particles.glow(top,31,31,c,.96f*fade);
            particles.circle(top,3.5f,3.5f,paper,0,fade);
            particles.line(top-XY{14,0},top+XY{14,0},c,1.8f,.82f*fade);
            if(id==D::Flare)particles.glow(top,55,11,0xff682b,fade);
        }else if(id==D::Swarm){
            for(int j=0;j<4;++j){
                XY drone=at(swarmAt(p,age,j),swarmHeight(age,j));
                particles.glow(drone,16,16,c,.77f*fade);
                const Entity* best=nullptr;float near=1e7f;
                for(auto& u:g.entities){
                    if(!u.alive||u.side!=a.side||!g.shown(u)||infantry(u.kind)||u.kind==K::Wall||!close(p,u.p,r)||u.ratio()>.9999f)continue;
                    float d2=norm2(u.p-swarmAt(p,age,j));
                    if(d2<near){best=&u;near=d2;}
                }
                if(best){
                    XY target=at(best->p,best->top()*.7f);
                    particles.line(drone,target,c,4.4f,.14f*fade);particles.line(drone,target,c,1.34f,.75f*fade);
                    particles.glow(drone+(target-drone)*std::fmod(seconds*1.6f,1.f),12,12,paper,.91f*fade);
                }
            }
        }
    };
    for(auto& a:g.protocolFields)draw(a,false);
    if(mode==Mode::Protocol&&!popup()&&!spectator&&(battlefieldAt(mouse)||miniMap().contains(mouse))){
        P target=miniMap().contains(mouse)?miniWorld(mouse):view.world(mouse);
        draw({supportId,0,target,g.frame},true);
    }
}
}
