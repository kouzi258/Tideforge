// Included inside forge in world.cpp. All clients (simulation, minimap and
// terrain mesh) sample the same analytic coast. -Z is north.
const Arena& northTheater(){
    static const Arena north=[](){
        Arena a;
        a.halfX=104;a.halfZ=188;a.large=a.north=true;
        a.bases={P{-5,96},P{-5,-30}};
        a.ports={P{12,149},P{-13,-84}};
        // Two belts per army. The open ends face the field, the deposits
        // face outwards. Each 12-cell loading lane has its own refinery.
        for(float z:{-46.f,-8.f,77.f,115.f})
            for(float x:{-49.f,-37.f,29.f,41.f})
                a.mines.push_back({{x,z},{x,z+(z==-46||z==77?12.f:-12.f)}});
        // Two cold-start mines behind the white harbour. The occupying
        // force has no mining crews. Recovery teams arrive on reclamation.
        for(float x:{-27.f,16.f})a.mines.push_back({{x,-161},{x,-149}});
        // Headlands, the broken outer bank of the east channel and the
        // uninhabited western skerries. The west bar closes at low tide.
        a.islands={
            {{-49,-141},17,20},{{39,-132},18,18},{{-31,-111},12,10},
            {{-56,-27},16,21},{{-53,100},21,24},{{-75,31},17,11},
            {{52,99},13,17},{{55,32},14,21},{{50,-38},14,17},
            {{102,135},15,21},{{99,75},20,25},{{101,6},14,27},
            {{102,-27},22,20},{{101,-83},16,30},{{79,-154},9,12},
            {{-99,34},14,17},{{-86,-64},10,16},{{-83,135},11,15}
        };
        a.shoals={
            {{-91,24},5,4},{{-78,-14},5,5},{{-72,-84},6,3},
            {{-56,147},4,3},{{-86,77},5,5},{{-32,167},5,3},
            {{-49,-92},5,4},{{-76,-139},4,6},{{-52,-181},4,3},
            {{86,121},5,4},{{96,107},7,7},{{101,99},5,6},
            {{100,49},6,6},{{93,41},6,7},{{94,29},7,6},{{100,24},6,6},
            {{81,61},3,4},{{60,63},4,6},{{83,-6},4,3},
            {{95,-48},6,6},{{99,-57},6,6},{{72,-65},5,5},
            {{81,-97},4,7},{{65,-121},4,3},{{34,-92},4,3},
            {{-34,-87},5,4},{{2,167},3,4},{{75,165},6,4}
        };
        a.ridges={
            {{-39,-158},5,4},{{-45,-120},4,5},{{25,-159},6,4},
            {{-30,-131},3,3},{{45,-137},4,3},{{41,-125},2,2},
            {{-45,-58},4,3},{{30,-62},5,3},{{-30,-55},3,3},
            {{-61,3},5,6},{{-47,19},5,3},{{-38,48},5,4},{{-51,63},4,4},
            {{-21,28},5,3},{{10,41},4,3},{{30,22},5,4},{{42,50},6,4},
            {{-45,123},5,3},{{30,126},5,3},{{-31,119},3,4},
            {{94,83},4,4},{{97,-26},3,5}
        };
        return a;
    }();
    return north;
}
static float northernShore(const Arena& a,P p){
    auto shelf=[&](P centre,float rx,float rz,float r){
        P q{std::abs(p.x-centre.x)-rx+r,std::abs(p.z-centre.z)-rz+r};
        return r-std::min(std::max(q.x,q.z),0.f)-norm({std::max(0.f,q.x),std::max(0.f,q.z)});
    };
    float port=shelf({-4,-140},54,35,24);
    // An inlet, not an arbitrary impassable line, separates the two islands.
    port=std::min(port,dist(p,{-14,-96})-14.f);
    float main=shelf({-6,31},62,109,29);
    main=std::min({main,dist(p,{70,69})-19.f,dist(p,{67,-4})-16.f,
                   dist(p,{-72,-2})-15.f,dist(p,{-72,74})-11.f});
    float d=std::max(port,main);
    for(auto& r:a.islands){
        P q=p-r.p;
        if(std::abs(q.x)>r.w+18||std::abs(q.z)>r.h+18)continue;
        d=std::max(d,(1.f-norm({q.x/r.w,q.z/r.h}))*std::min(r.w,r.h));
    }
    return d+1.24f*std::sin(.171f*p.z+.123f*p.x)+.78f*std::cos(.333f*p.x-.291f*p.z)
            +.36f*std::cos(.925f*p.z+.756f*p.x)+.18f*std::sin(1.61f*p.x-.52f*p.z);
}
