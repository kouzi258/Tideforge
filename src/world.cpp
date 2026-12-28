#include "world.hpp"
#include <queue>
namespace forge {
const std::array<Rock,20> rocks=[](){
    std::array<Rock,20> a{{
        {{-13,10},3.3f,2.9f},{{-26,-8},3.4f,3.6f},{{-41,26},3.7f,1.95f},
        {{-49,-17},2.5f,1.8f},{{-7,-22},3.4f,1.82f},{{-6,27},2.6f,1.5f},
        {{-29,28},2.3f,1.6f},{{-34,-26},2.8f,1.6f},{{-51,5},1.9f,3.2f},{{-21,5},1.62f,1.24f}
    }};
    for(int i=0;i<10;i++){a[i+10]=a[i];a[i+10].p=a[i].p*(-1);}
    return a;
}();
float inland(P p){
    float x=std::abs(p.x)-34,z=std::abs(p.z)-15;
    float d=19.9f-(std::min(std::max(x,z),0.f)+norm({std::max(x,0.f),std::max(z,0.f)}));
    return d+1.45f*std::cos(p.x*.265f+p.z*.211f)+.75f*std::cos(p.z*.75f-p.x*.596f)+.38f*std::cos(1.55f*p.z+1.44f*p.x);
}
const Arena& battlefield(bool large){
    auto clearRoutes=[](Arena map){
        auto intersects=[&](const Rock& r){
            for(auto& o:map.mines){
                P d=(o.p+o.pad)*.5f-r.p,extent=o.pad-o.p;
                if(std::abs(d.x)<std::abs(extent.x)*.5f+4.1f+r.w&&
                   std::abs(d.z)<std::abs(extent.z)*.5f+3.1f+r.h)return true;
            }
            for(P s:map.stations)if(rectDistance(s-r.p,2*r.w,2*r.h)<5)return true;
            return false;
        };
        std::erase_if(map.ridges,intersects);std::erase_if(map.shoals,intersects);
        return map;
    };
    static const Arena bay=clearRoutes(Arena{82,59,{start[0],start[1]},{portSites[0],portSites[1]},
        {ore.begin(),ore.end()},{rocks.begin(),rocks.end()},{std::begin(reefs),std::end(reefs)},
        {relaySites[0],relaySites[1],{-6,-20},{-39,-24},{39,24},{-26,-25},{26,25}},
        false,{{-16,-26},{16,26}}, {}});
    static const Arena strait=[&](){
        Arena m;
        m.large=true;m.halfX=World::halfX;m.halfZ=World::halfZ;
        m.bases={P{-174,26},P{174,-26}};m.ports={P{-201,26},P{201,-26}};
        m.stations={{0,-116},{0,116},{-6,-40},{-98,31},{98,-31},{-104,-49},{104,49}};
        for(P p:std::initializer_list<P>{{-146,15},{-101,-29},{-54,22},{-18,-43},{-108,149},{-25,-154}}){
            m.towns.push_back(p);m.towns.push_back(p*(-1));
        }
        auto pair=[&](P p,P pad){
            m.mines.push_back({p,pad});m.mines.push_back({p*(-1),pad*(-1)});
        };
        pair({-180,-10},{-180,2});pair({-112,56},{-124,56});
        pair({-78,-51},{-90,-51});m.mines.push_back({{0,0},{0,12}});
        pair({-226,54},{-214,54});pair({-16,-160},{-16,-148});
        pair({-84,-118},{-84,-106});pair({-117,155},{-117,143});
        auto rockPair=[](std::vector<Rock>& out,P p,float w,float h){
            out.push_back({p,w,h});out.push_back({p*(-1),w,h});
        };
        rockPair(m.islands,{-117,155},27,18);
        rockPair(m.islands,{-16,-160},24,21);
        rockPair(m.islands,{-240,-101},28,24);
        for(int i:{1,3,6,7,8,9}){
            const auto& r=rocks[i];rockPair(m.ridges,m.home(0,r.p),r.w,r.h);
        }
        for(auto& r:rocks)if(std::abs(r.p.x)<30)m.ridges.push_back(r);
        for(const auto& r:std::initializer_list<Rock>{
            {{-17,38},4.1f,3.7f},{{-3,50},5.2f,2.7f},{{-42,-20},5.4f,3.9f},
            {{-47,-13},3.7f,4.5f},{{-57,6},3.8f,4.2f},{{-51,29},6.4f,3.3f},
            {{-63,45},3.3f,5.1f},{{-86,39},3.8f,2.1f},{{-75,-43},5.7f,3.f},
            {{-92,-32},3.6f,2.9f},{{-37,42},3.6f,3.7f},{{-10,-44},2.6f,3.7f},
            {{-33,-2},4.1f,2.4f},{{-31,17},2.3f,4.7f},{{-11,-3},2.4f,2.f}
        })rockPair(m.ridges,{r.p.x*1.85f,r.p.z*1.72f},r.w*1.26f,r.h*1.24f);
        for(const auto& r:std::initializer_list<Rock>{
            {{-136,-12},4.7f,3.1f},{{-125,32},3.4f,5.1f},{{-96,68},4.3f,3.f},
            {{-54,88},7.4f,3.6f},{{-23,-70},4.8f,3.7f},{{-44,-92},5.2f,3.9f},
            {{-119,-28},3.2f,5.8f},{{-76,-68},3.2f,3.7f},{{-6,94},3.9f,3.2f},
            {{-129,-81},3.7f,3.7f},{{-31,76},4.7f,3.2f},{{-115,84},4.8f,2.4f}
        })rockPair(m.shoals,r.p*2.f,r.w*1.26f,r.h*1.28f);
        // Keep the coastal channels and all buildable platforms clear.
        auto overlap=[&](const Rock& r){
            for(auto& o:m.mines)if(rectDistance(o.p-r.p,2*r.w,2*r.h)<o.r+4)return true;
            for(auto p:m.stations)if(rectDistance(p-r.p,2*r.w,2*r.h)<9)return true;
            for(auto p:m.towns)if(rectDistance(p-r.p,2*r.w,2*r.h)<6)return true;
            return false;
        };
        std::erase_if(m.ridges,[&](const Rock& r){return overlap(r)||m.shore(r.p)<std::max(r.w,r.h)+1;});
        std::erase_if(m.shoals,[&](const Rock& r){return overlap(r)||m.shore(r.p)>-std::max(r.w,r.h)-3;});
        return clearRoutes(std::move(m));
    }();
    return large?strait:bay;
}
#include "north_coast.inl"
float Arena::shore(P p)const{
    if(north)return northernShore(*this,p);
    if(!large)return inland(p);
    // Four indented bays give naval artillery cover at the approaches to
    // the central mines. The main landmass remains connected in every lane.
    float x=std::abs(p.x)-151,z=std::abs(p.z)-59;
    float d=42.5f-(std::min(std::max(x,z),0.f)+norm({std::max(x,0.f),std::max(z,0.f)}));
    P q=p.z<0?p:p*(-1);
    d=std::min({d,dist(q,{-82,-113})-42.f,dist(q,{56,-118})-36.f});
    for(auto& isle:islands){
        P v=p-isle.p;
        float radial=norm({v.x/isle.w,v.z/isle.h});
        d=std::max(d,(1-radial)*std::min(isle.w,isle.h));
    }
    return d+1.85f*std::cos(p.x*.165f+p.z*.151f)+.94f*std::cos(p.z*.48f-p.x*.36f)+.41f*std::cos(p.z*1.55f+p.x*1.44f);
}
bool Arena::beach(P p)const{
    if(north){
        if((p.z< -96&&p.z> -135&&p.x> -27)||(p.z< -66&&p.z> -88&&std::abs(p.x)<40)||
           (p.z>125&&p.x> -35))return true;
        return std::sin(.125f*p.x-.094f*p.z)+.58f*std::cos(p.z*.21f+.057f*p.x)>.08f;
    }
    // Both harbour approaches have a broad, unbroken slipway. Break up
    // other stretches of sand with rocky banks, mirrored across the origin.
    if(std::abs(p.x)>(large?171:44)&&std::abs(p.z)<(large?47:24))return true;
    if(large&&std::abs(p.z)>125)return true;
    float s=large?.088f:.18f;
    return std::cos(s*(p.x+p.z*.63f))+.6f*std::cos(1.62f*s*(p.z-p.x*.32f))>-.32f;
}
// Permanent sea landmarks give A* a lower bound that accounts for the
// island. Straight-line distance alone sends the search across both oceans
// for orders around a headland. Buildings and units can only block cells,
// so distances on the unoccupied map remain admissible for every ship.
struct SeaIndex {
    static constexpr std::uint16_t unreachable=65535;
    // Include the four approaches to the northern and southern stations.
    // Otherwise the first south-to-north fleet order explores both capes.
    static constexpr P landmarks[]={
        {-96,-133},{96,-133},{-96,133},{96,133},{-221,0},{221,0},
        {-24,-116},{24,-116},{-24,116},{24,116}
    };
    using Entry=std::array<std::uint16_t,std::size(landmarks)>;
    std::array<Entry,World::cells> table;
    explicit SeaIndex(const World& water){
        for(auto& e:table)e.fill(unreachable);
        struct Node{int cost,cell;bool operator<(Node other)const{return cost>other.cost;}};
        for(std::size_t i=0;i<std::size(landmarks);++i){
            P startAt=water.nearest(landmarks[i]);
            if(startAt==World::invalid)continue;
            int source=World::id(startAt);
            std::priority_queue<Node> frontier;
            frontier.push({0,source});table[source][i]=0;
            while(!frontier.empty()){
                auto [cost,cell]=frontier.top();frontier.pop();
                if(table[cell][i]!=cost)continue;
                for(int dz=-1;dz<=1;++dz)for(int dx=-1;dx<=1;++dx){
                    int next=cell+dx+dz*World::width;
                    if(!water.land[next])continue;
                    if(dx&&dz&&(!water.land[cell+dx]||!water.land[cell+dz*World::width]))continue;
                    int d=cost+(dx&&dz?14:10);
                    if(d>=table[next][i])continue;
                    table[next][i]=static_cast<std::uint16_t>(d);
                    frontier.push({d,next});
                }
            }
        }
    }
    int lowerBound(int a,int b,int direct)const{
        for(std::size_t i=0;i<std::size(landmarks);++i){
            int x=table[a][i],y=table[b][i];
            if(x!=unreachable&&y!=unreachable)direct=std::max(direct,std::abs(x-y));
        }
        return direct;
    }
};
namespace {
struct Navigation {
    ByteMap surface{World::cells},ground{World::cells},ocean{World::cells},mixed{World::cells};
    std::vector<unsigned short> landmass=std::vector<unsigned short>(World::cells);
    explicit Navigation(const Arena& arena){
        for(int i=0;i<World::cells;i++){
            P p=World::pos(i);
            if(std::abs(p.x)>=arena.halfX-1||std::abs(p.z)>=arena.halfZ-1)continue;
            float d=arena.shore(p);
            surface[i]=d>2.1f?3:d< -1.85f?0:arena.beach(p)?2:1;
            auto blocked=[&](const std::vector<Rock>& rocksAt,float padding){
                for(auto& r:rocksAt){
                    P v=p-r.p;
                    if(norm2({v.x/(r.w+padding),v.z/(r.h+padding)})<1)return true;
                }
                return false;
            };
            if((d>=-3&&blocked(arena.ridges,1.f))||(d<=3&&blocked(arena.shoals,1.6f)))continue;
            if(std::any_of(arena.mines.begin(),arena.mines.end(),[&](const Ore& o){return close(p,o.p,o.r+.58f);}))continue;
            if(arena.north&&std::any_of(std::begin(northPiers),std::end(northPiers),[&](auto& r){
                return std::abs(p.x-r.p.x)<r.w+1.25f&&std::abs(p.z-r.p.z)<r.h+1.25f;
            }))continue;
            ground[i]=d>=1.6f;
            ocean[i]=d<=-1.85f;
            mixed[i]=ground[i]||ocean[i]||arena.beach(p);
        }
        // Four-neighbour connectivity matches A*'s diagonal corner rule.
        // These ids belong to the map, independent of buildings and units.
        std::vector<int> frontier;
        unsigned short region=0;
        for(int i=0;i<World::cells;++i)if(ground[i]&&!landmass[i]){
            frontier.push_back(i);landmass[i]=++region;
            while(!frontier.empty()){
                int cell=frontier.back();frontier.pop_back();
                for(int offset:{-1,1,-World::width,World::width}){
                    int j=cell+offset;
                    if(ground[j]&&!landmass[j]){
                        landmass[j]=region;
                        frontier.push_back(j);
                    }
                }
            }
        }
    }
};
const Navigation& navigation(const Arena& a){
    if(a.north){static const Navigation north(northTheater());return north;}
    if(a.large){static const Navigation strait(battlefield(true));return strait;}
    static const Navigation bay(battlefield(false));return bay;
}
}
const std::vector<std::uint8_t>& Arena::overview()const{return navigation(*this).surface;}
World::World(bool ocean,bool large,bool amphibious,const Arena* theater):arena(theater?*theater:battlefield(large)),groundOnly(!ocean&&!amphibious){
    auto& terrain=navigation(arena);
    land=amphibious?terrain.mixed:ocean?terrain.ocean:terrain.ground;
    walk=land;
    if(ocean&&arena.large&&!arena.north){
        static const SeaIndex index(*this);
        seaIndex=&index;
    }
}
unsigned World::landRegion(P p)const{
    return within(p)?navigation(arena).landmass[id(p)]:0;
}
bool World::separateIslands(P a,P b)const{
    if(!arena.large||!within(a)||!within(b))return false;
    auto& mass=navigation(arena).landmass;
    auto left=mass[id(a)],right=mass[id(b)];
    return left&&right&&left!=right;
}
void World::rebuild(std::span<const Footprint> buildings){
    walk=land;++revision;
    for(auto& miss:misses)miss.path.clear();
    nextMiss=0;
    for(auto b:buildings){
        int w=int(std::floor(b.w*.5f+.65f)),h=int(std::floor(b.h*.5f+.65f));
        for(int z=-h;z<=h;z++)for(int x=-w;x<=w;x++){
            P p=b.p+P{float(x),float(z)};
            if(within(p))walk[id(p)]=0;
        }
    }
}
P World::nearest(P p,int maxRadius,const std::function<bool(P)>& blocked) const{
    P base=arena.confine(snapped(p));
    for(int r=0;r<=maxRadius;r++){
        P best=invalid;float minD=1e9f;
        for(int i=-r;i<=r;i++)for(int j=-r;j<=r;j+=(std::abs(i)==r||r==0)?1:2*r){
            P b=base+P{float(i),float(j)};
            if(!pass(b)||(blocked&&blocked(b)))continue;
            float d=norm2(p-b);if(d<minD){minD=d;best=b;}
        }
        if(best!=invalid)return best;
    }
    return invalid;
}
bool World::line(P a,P b)const{
    int n=std::max(1,int(std::ceil(dist(a,b)*2.5f)));
    if(std::abs(a.x)>=X-1||std::abs(a.z)>=Z-1)return false;
    int prevX=int(std::round(a.x)),prevZ=int(std::round(a.z));
    for(int i=1;i<=n;i++){
        P at=a+(b-a)*(float(i)/n);
        int x=int(std::round(at.x)),z=int(std::round(at.z));
        if(std::abs(x)>=halfX-1||std::abs(z)>=halfZ-1||!walk[id(x,z)])return false;
        if(prevX!=x&&prevZ!=z&&(!walk[id(prevX,z)]||!walk[id(x,prevZ)]))return false;
        prevX=x;prevZ=z;
    }
    return true;
}
std::vector<P> World::routeAround(P a,P b,std::span<const Blocker> dynamic){
    if(dynamic.empty()){
        // A hauler outside a sealed perimeter can reach exactly the same
        // closest cell each tick. The optimal fallback and path smoothing
        // are functions of the exact endpoints and of the current walk grid.
        for(const auto& miss:misses)
            if(!miss.path.empty()&&miss.from==a&&miss.to==b)return miss.path;
        int failures=metrics.fallback;
        auto path=route(a,b);
        if(metrics.fallback!=failures&&!path.empty()){
            misses[nextMiss]={a,b,path};
            nextMiss=(nextMiss+1)%unsigned(misses.size());
        }
        return path;
    }
    // Temporarily overlay just the enemies this mover cannot run over. The permanent
    // terrain grid is restored before any other unit starts planning.
    struct Restore {
        World& grid;
        std::vector<int> touched;
        void block(int cell){if(grid.walk[cell]){touched.push_back(cell);grid.walk[cell]=0;}}
        ~Restore(){for(int cell:touched)grid.walk[cell]=1;}
    } restore{*this,{}};
    int origin=id(a);
    for(auto o:dynamic){
        int x0=std::max(2-halfX,int(std::ceil(o.p.x-o.radius))),x1=std::min(halfX-2,int(std::floor(o.p.x+o.radius)));
        int z0=std::max(2-halfZ,int(std::ceil(o.p.z-o.radius))),z1=std::min(halfZ-2,int(std::floor(o.p.z+o.radius)));
        float rr=o.radius*o.radius;
        for(int z=z0;z<=z1;z++){
            float dz=float(z)-o.p.z;
            for(int x=x0;x<=x1;x++){
                float dx=float(x)-o.p.x;
                if(dx*dx+dz*dz<=rr&&id(x,z)!=origin)restore.block(id(x,z));
            }
        }
    }
    // Dense formations contain tiny, isolated gaps. A target in one of these
    // pockets would make A* exhaust the entire map. Flood a bounded number
    // of cells backwards first. Discard only *proven* disconnected pockets.
    // Four neighbours suffice because diagonal steps may not cut corners.
    if(dynamic.size()>=4){
        constexpr int trialLimit=64;
        int trial[trialLimit];
        for(int attempt=0;attempt<12;++attempt){
            P to=nearest(b);
            if(to==invalid||id(to)==origin)break;
            int head=0,tail=1;
            trial[0]=id(to);restore.block(trial[0]);
            bool reached=false;
            while(head<tail&&tail<trialLimit&&!reached){
                int here=trial[head++];
                for(int step:{-1,1,-width,width}){
                    int cell=here+step;
                    if(cell==origin){reached=true;break;}
                    if(!walk[cell])continue;
                    trial[tail++]=cell;restore.block(cell);
                    if(tail==trialLimit)break;
                }
            }
            if(reached||tail==trialLimit){
                for(int j=0;j<tail;++j)walk[trial[j]]=1;
                break;
            }
        }
    }
    return route(a,b);
}
std::vector<P> World::route(P a,P b){
    metrics.plans++;
    P begin=nearest(a),end=nearest(b);
    if(begin==invalid||end==invalid)return {};
    if(groundOnly&&separateIslands(begin,end))return {};
    if(line(a,end))return {end};
    int origin=id(begin),goal=id(end),best=origin;
    auto h=[&](int j){
        int x=std::abs(j%width-goal%width),z=std::abs(j/width-goal/width);
        return std::max(x,z)*10+std::min(x,z)*4;
    };
    const bool voyage=seaIndex&&h(origin)>650;
    struct Step{
        int key,cell,remaining;
        bool operator<(Step o)const{return key==o.key?remaining>o.remaining:key>o.key;}
    };
    std::priority_queue<Step> open;
    if(costs.empty()){costs.resize(cells);parent.resize(cells);}
    if(closedTag>=254){visited.fill(0);closedTag=0;}
    openTag=closedTag+1;closedTag=openTag+1;
    costs[origin]=0;parent[origin]=-1;
    open.push({h(origin),origin,0});
    while(!open.empty()){
        int u=open.top().cell;open.pop();
        if(visited[u]==closedTag)continue;
        visited[u]=closedTag;metrics.expansions++;
        if(h(u)<h(best))best=u;
        if(u==goal)break;
        for(int z=-1;z<=1;z++)for(int x=-1;x<=1;x++){
            int v=u+x+z*width;
            if(!walk[v]||visited[v]==closedTag)continue;
            if(x&&z&&(!walk[u+x]||!walk[u+z*width]))continue;
            int d=costs[u]+(x&&z?14:10);
            if(visited[v]!=openTag||d<costs[v]){
                costs[v]=d;parent[v]=u;visited[v]=openTag;
                int estimate=voyage?seaIndex->lowerBound(v,goal,h(v)):h(v);
                open.push({d+estimate,v,voyage?estimate:0});
            }
        }
    }
    if(best!=goal)metrics.fallback++;
    if(best==origin)return {begin};
    std::vector<P> raw,path;
    for(int i=best;i!=origin;i=parent[i])raw.push_back(pos(i));
    std::reverse(raw.begin(),raw.end());
    for(std::size_t i=0;i<raw.size();){
        auto j=i;
        while(j+1<raw.size()&&line(a,raw[j+1]))++j;
        a=raw[j];path.push_back(a);i=j+1;
    }
    return path;
}
}
