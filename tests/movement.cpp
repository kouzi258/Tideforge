#include "game.hpp"
#include <memory>
#include <iostream>
using namespace forge;
int main(){
    int failures=0;
    {
        auto world=std::make_unique<World>();
        auto original=world->walk;
        // The destination is surrounded on all four sides and cannot be
        // entered diagonally. Only the moving unit's temporary grid changes.
        Blocker ring[]={{{-30,4},.9f},{{-31,5},.9f},{{-30,6},.9f},{{-29,5},.9f}};
        auto path=world->routeAround({-40,5},{-30,5},ring);
        if(path.empty()||!close(path.back(),{-30,5},2)||world->walk!=original)return 4;
        if(world->metrics.expansions>200||world->metrics.fallback)return 5;
        auto inside=world->routeAround({-30,5},{-30,5},ring);
        if(inside.empty()||!close(inside.back(),{-30,5},.1f)||world->walk!=original)return 6;
    }
    {
        auto grid=std::make_unique<World>(false,true,true);
        const P origin={183.26f,8},end={180,6};
        Footprint walls[]={{{179,6},.2f,.2f},{{181,6},.2f,.2f},
                           {{180,5},.2f,.2f},{{180,7},.2f,.2f}};
        grid->rebuild(walls);
        auto isolated=grid->routeAround(origin,end,{});
        int seen=grid->metrics.expansions;
        if(grid->metrics.fallback!=1||isolated.empty()||isolated.back()==end)return 7;
        for(int i=0;i<20;i++)if(grid->routeAround(origin,end,{})!=isolated)return 8;
        if(grid->metrics.expansions!=seen)return 9;
        // A dynamic overlay never uses a cached path, including when it
        // only blocks an unrelated part of the map.
        Blocker obstacle[]={{{185,10},1.f}};
        auto detour=grid->routeAround(origin,end,obstacle);
        if(detour.empty()||grid->metrics.expansions==seen)return 10;
        grid->rebuild({});
        auto clear=grid->routeAround(origin,end,{});
        if(clear.empty()||clear.back()!=end)return 11;
    }
    for(int n:{12,36,72,100}){
        auto game=std::make_unique<Game>(-1,false);
        Game& g=*game;g.entities.clear();
        g.spawn(0,K::Base,{-45,-22});g.spawn(1,K::Base,{43,24});g.refresh();
        Group group;
        constexpr K mix[]={K::Rifle,K::Rocket,K::Tank,K::Scout,K::Tank,K::Gun};
        for(int i=0;i<n;++i){
            K kind=mix[i%6];
            P p=g.grid.nearest({-45.f+(i%10)*2.65f,-3.f+(i/10)*2.65f},12,[&](P pos){
                for(auto& e:g.entities)if(close(e.p,pos,collider(kind)+collider(e.kind)+.2f))return true;
                return false;
            });
            if(p==World::invalid)return 1;
            group.push_back(g.spawn(0,kind,p));
        }
        const P goals[]={{-10,-12},{10,12},{31,-7}};
        for(int i=0;i<3;i++)if(g.give(group,{Act::Move,goals[i]},i!=0)!=n)return 2;
        for(int i=0;i<2000;i++){g.tick();g.sounds.clear();}
        int done=0,arrived=0;
        for(Id id:group){
            auto* e=g.find(id);if(!e||!g.grid.pass(e->p))return 3;
            if(e->order.type==Act::Idle&&e->orders.empty())done++;
            if(close(e->p,goals[2],22.f))arrived++;
            else {
                std::cerr<<" missed "<<id<<" pos "<<e->p.x<<","<<e->p.z<<" dest "<<e->order.dest.x<<","<<e->order.dest.z<<" pending "<<e->orders.size()<<" path";
                for(auto point:e->path)std::cerr<<" ("<<point.x<<","<<point.z<<")";
                std::cerr<<"\n";
            }
        }
        std::cout<<n<<" units, 3 waypoints: "<<done<<" done, "<<arrived<<" arrived\n";
        if(arrived!=n||done!=n)++failures;
    }
    return failures;
}
