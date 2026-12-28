// Export the game's native flat-shaded meshes. No renderer or window is required.
// Format: https://registry.khronos.org/glTF/specs/2.0/glTF-2.0.html
#include "art/wing.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <filesystem>
#include <format>
#include <fstream>
#include <iostream>
#include <limits>
#include <map>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {
using namespace forge::art;
namespace fs = std::filesystem;
using U32 = std::uint32_t;
using XYZ = std::array<float,3>;
using Bytes = std::string;

U32 checked(std::size_t value) {
    if(value>std::numeric_limits<U32>::max()) throw std::length_error("GLB exceeds 4 GiB");
    return static_cast<U32>(value);
}

void word(Bytes& out,U32 value) {
    for(int i=0;i<4;++i) out.push_back(static_cast<char>((value>>(8*i))&255u));
}

std::string arrayOf(const std::vector<std::string>& values) {
    std::string result="[";
    for(const auto& value:values) {
        if(result.size()>1) result+=',';
        result+=value;
    }
    return result+']';
}

std::string vec3(const XYZ& v) {
    return std::format("[{:.9g},{:.9g},{:.9g}]",v[0],v[1],v[2]);
}

float linear(U32 channel) {
    const float x=static_cast<float>(channel&255u)/255.f;
    return x<=.04045f?x/12.92f:std::pow((x+.055f)/1.055f,2.4f);
}

// Group faces by colour into editable Blender material slots. The names include
// the original hex colours, while glTF baseColorFactor contains linear values.
std::string materialJson(Color c) {
    std::string name="Paint";
    for(int side=0;side<=1;++side) {
        const Paint p=paint(side);
        const std::string team=side?"Red_":"Blue_";
        if(c==p.team) name=team+"Body";
        else if(c==p.light) name=team+"Light";
        else if(c==p.dark) name=team+"Shadow";
        else if(c==p.trim) name="Signal";
        else if(c==p.glass) name=team+"Lens";
    }
    return std::format(R"({{"name":"{}_{:06X}","doubleSided":true,"pbrMetallicRoughness":{{"baseColorFactor":[{:.9g},{:.9g},{:.9g},1],"metallicFactor":0,"roughnessFactor":0.72}}}})",
                       name,c,linear(c>>16),linear(c>>8),linear(c));
}

struct Indexed {
    std::vector<XYZ> vertices;
    std::map<Color,std::vector<U32>> groups;
    XYZ lo{},hi{};

    explicit Indexed(const Mesh& input) {
        const auto& source=input.vertices;
        if(source.empty() || source.size()%3!=0) throw std::runtime_error("Invalid triangle count");
        std::map<XYZ,U32> indices;
        for(std::size_t i=0;i<source.size();i+=3) {
            const auto color=source[i].color;
            auto& face=groups[color];
            for(std::size_t j=i;j<i+3;++j) {
                const auto& v=source[j];
                if(v.color!=color) throw std::runtime_error("Non-flat face colour");
                const XYZ p{v.p.x,v.p.y,v.p.z};
                for(float x:p) if(!std::isfinite(x)) throw std::runtime_error("Invalid vertex");
                const auto [entry,added]=indices.try_emplace(p,checked(vertices.size()));
                if(added) {
                    if(vertices.empty()) lo=hi=p;
                    for(int a=0;a<3;++a) {
                        lo[a]=std::min(lo[a],p[a]);
                        hi[a]=std::max(hi[a],p[a]);
                    }
                    vertices.push_back(p);
                }
                face.push_back(entry->second);
            }
        }
    }
};

struct Glb {
    Bytes bin;
    std::vector<std::string> views,accessors,materials,meshes,nodes;
    std::map<Color,U32> materialIds;

    // One tightly packed view per accessor. Both float and uint32 are four bytes.
    U32 finishView(std::size_t start,U32 target) {
        const U32 id=checked(views.size());
        views.push_back(std::format(R"({{"buffer":0,"byteOffset":{},"byteLength":{},"target":{}}})",
                                    start,bin.size()-start,target));
        return id;
    }

    U32 positions(const Indexed& m) {
        const std::size_t start=bin.size();
        for(const XYZ& p:m.vertices) for(float x:p) word(bin,std::bit_cast<U32>(x));
        const U32 id=checked(accessors.size());
        accessors.push_back(std::format(R"({{"bufferView":{},"componentType":5126,"count":{},"type":"VEC3","min":{},"max":{}}})",
                                        finishView(start,34962),m.vertices.size(),vec3(m.lo),vec3(m.hi)));
        return id;
    }

    U32 triangles(const std::vector<U32>& indices) {
        const std::size_t start=bin.size();
        for(U32 index:indices) word(bin,index);
        const U32 id=checked(accessors.size());
        accessors.push_back(std::format(R"({{"bufferView":{},"componentType":5125,"count":{},"type":"SCALAR"}})",
                                        finishView(start,34963),indices.size()));
        return id;
    }

    // Object names are internal catalogue identifiers. No path or user text enters the JSON.
    void part(std::string_view name,const Mesh& src,bool hasChild=false) {
        const Indexed indexed(src);
        const U32 coords=positions(indexed);
        std::vector<std::string> groups;
        for(const auto& [color,faces]:indexed.groups) {
            const auto [material,added]=materialIds.try_emplace(color,checked(materials.size()));
            if(added) materials.push_back(materialJson(color));
            // Omit NORMAL so glTF clients compute the native flat face normals.
            // Sharing positions keeps adjoining armour faces editable as a connected patch.
            groups.push_back(std::format(R"({{"attributes":{{"POSITION":{}}},"indices":{},"material":{}}})",
                                         coords,triangles(faces),material->second));
        }
        nodes.push_back(std::format(R"({{"name":"{}","mesh":{}{}}})",name,meshes.size(),
                                    hasChild?R"(,"children":[1])":""));
        meshes.push_back(std::format(R"({{"name":"{}","primitives":{}}})",name,arrayOf(groups)));
    }

    Bytes finish() const {
        auto json=std::format(R"({{"asset":{{"version":"2.0","generator":"Tideforge native mesh exporter"}},"scene":0,"scenes":[{{"nodes":[0]}}],"nodes":{},"meshes":{},"materials":{},"buffers":[{{"byteLength":{}}}],"bufferViews":{},"accessors":{}}})",
                              arrayOf(nodes),arrayOf(meshes),arrayOf(materials),bin.size(),
                              arrayOf(views),arrayOf(accessors));
        while(json.size()%4) json+=' ';
        Bytes out;
        word(out,0x46546c67); word(out,2); word(out,checked(28+json.size()+bin.size()));
        word(out,checked(json.size())); word(out,0x4e4f534a);
        out+=json;
        word(out,checked(bin.size())); word(out,0x004e4942);
        out+=bin;
        return out;
    }
};

void writeFile(const fs::path& path,const Bytes& bytes) {
    fs::create_directories(path.parent_path());
    std::ofstream file(path,std::ios::binary);
    if(!file) throw std::runtime_error("Could not open "+path.filename().string());
    file.write(bytes.data(),static_cast<std::streamsize>(bytes.size()));
    file.close();
    if(!file) throw std::runtime_error("Could not finish "+path.filename().string());
}

struct Catalogue {
    const fs::path root;
    int files=0;
    std::size_t total=0;

    // Turning parts pivot around their host's local Y axis. Cargo shares the
    // parent origin too, so it can be hidden or edited without moving the hull.
    void save(const fs::path& dir,const std::string& name,const Mesh& fixed,
              const Mesh& moving={},std::string_view child="Turret") {
        Glb glb;
        const bool separate=!moving.vertices.empty();
        glb.part(name,fixed,separate);
        if(separate) glb.part(child,moving);
        const auto data=glb.finish();
        writeFile(dir/(name+".glb"),data);
        ++files;
        total+=data.size();
    }

    void landingCraft(const fs::path& navy,int side) {
        const auto hull=lander(side,false);
        auto full=lander(side,true);
        // The carrier is appended to the unmodified hull. It shares team paint
        // with the vessel, so splitting by material would lose parts of the cargo.
        const auto same=[](const Vertex& a,const Vertex& b) {
            return a.color==b.color && a.p.x==b.p.x && a.p.y==b.p.y && a.p.z==b.p.z;
        };
        if(full.vertices.size()<=hull.vertices.size() ||
           !std::equal(hull.vertices.begin(),hull.vertices.end(),full.vertices.begin(),same))
            throw std::runtime_error("Loaded landing craft must start with the complete hull");
        full.vertices.erase(full.vertices.begin(),full.vertices.begin()+hull.vertices.size());
        save(navy,"lander",hull);
        save(navy,"lander_loaded",hull,full,"Cargo");
    }

    void teamModels(int side) {
        const auto team=root/(side?"red":"blue");
        const auto transports=team/"vehicles";
        constexpr std::pair<Vehicle,const char*> vehicles[]={
            {Vehicle::Scout,"scout"},{Vehicle::Tank,"tank"},{Vehicle::Howitzer,"howitzer"},
            {Vehicle::Harvester,"harvester"},{Vehicle::Command,"mcv"}
        };
        for(auto [kind,name]:vehicles) {
            const auto hull=vehicle(kind,side);
            save(transports,name,hull,weapon(kind,side));
            if(kind==Vehicle::Harvester) {
                // The mineral palette is unique to the full hopper. Keep the exact
                // loaded geometry, including removal of the now-hidden floor ribs.
                std::set<Color> emptyPalette;
                for(const auto& v:hull.vertices) emptyPalette.insert(v.color);
                const Mesh full=vehicle(kind,side,true);
                Mesh body,ore;
                for(const auto& v:full.vertices)
                    (emptyPalette.contains(v.color)?body:ore).vertices.push_back(v);
                if(ore.vertices.empty()) throw std::runtime_error("Missing ore load");
                save(transports,"harvester_loaded",body,ore,"Cargo");
            }
        }
        save(transports,"flak",flakVehicle(side),flakHead(side));
        save(transports,"siege",siegeTank(side),siegeHead(side));
        save(transports,"barrage",barrageTruck(side),barrageHead(side));
        save(transports,"mechanic",mechanic(side),mechanicHead(side),"RepairArm");

        const auto navy=team/"navy";
        constexpr std::pair<Vessel,const char*> vessels[]={
            {Vessel::Cutter,"cutter"},{Vessel::Frigate,"frigate"},
            {Vessel::Cruiser,"cruiser"},{Vessel::Submarine,"submarine"}
        };
        for(auto [kind,name]:vessels)
            save(navy,name,ship(kind,side),navalWeapon(kind,side));
        landingCraft(navy,side);
        save(navy,"carrier",carrier(side),carrierRadar(side),"Radar");
        save(navy,"tender",tender(side));

        const auto air=team/"aircraft";
        constexpr std::pair<Aircraft,const char*> planes[]={
            {Aircraft::Interceptor,"interceptor"},{Aircraft::Gunship,"gunship"},
            {Aircraft::Bomber,"bomber"},{Aircraft::Seeker,"seeker"}
        };
        for(auto [kind,name]:planes)
            save(air,name,aircraft(kind,side),rotor(kind,side),
                 kind==Aircraft::Seeker?"Radar":"Rotor");
        save(air,"lift",lift(side,false));
        save(air,"lift_loaded",lift(side,true));
        save(air,"mariner",mariner(side));
        save(air,"sentinel",sentinel(side),sentinelRadar(side),"Radar");
        save(air,"drone",drone(side));

        const auto ordnance=team/"ordnance";
        save(ordnance,"guided_missile",guidedMissile(side));
        save(ordnance,"heavy_torpedo",heavyTorpedo(side));
        save(ordnance,"aerial_bomb",aerialBomb(side));
        save(ordnance,"depth_charge",depthCharge(side));
        save(ordnance,"field_mine",fieldMine(side));

        const auto infantry=team/"infantry";
        const auto poses=[&](const std::string& name,auto make) {
            save(infantry,name,make(0,false));
            save(infantry,name+"_stride_a",make(-1,false));
            save(infantry,name+"_stride_b",make(1,false));
            save(infantry,name+"_braced",make(0,true));
        };
        for(bool rocket:{false,true})
            poses(rocket?"rocket":"rifle",[=](int stride,bool kneel) {
                return soldier(rocket,side,stride,kneel);
            });
        poses("marksman",[=](int stride,bool kneel) {return marksman(side,stride,kneel);});
        poses("medic",[=](int stride,bool kneel) {return medic(side,stride,kneel);});
        poses("engineer",[=](int stride,bool kneel) {return engineer(side,stride,kneel);});
        poses("skyguard",[=](int stride,bool kneel) {return skyguard(side,stride,kneel);});
        poses("sapper",[=](int stride,bool kneel) {return sapper(side,stride,kneel);});
        poses("mortar",[=](int stride,bool kneel) {return mortar(side,stride,kneel);});
        poses("warden",[=](int stride,bool kneel) {return warden(side,stride,kneel);});
        poses("hero",[=](int stride,bool kneel){return hero(false,side,stride,kneel);});

        constexpr std::pair<Structure,const char*> structures[]={
            {Structure::Command,"headquarters"},{Structure::Power,"power"},
            {Structure::Refinery,"refinery"},{Structure::Barracks,"barracks"},
            {Structure::Factory,"factory"},{Structure::Turret,"sentry"},{Structure::Repair,"repair"}
        };
        const auto buildings=team/"buildings";
        for(auto [kind,name]:structures) {
            save(buildings,name,building(kind,side),
                 kind==Structure::Turret?sentryHead(side):Mesh{});
        }
        save(buildings,"shipyard",facility(Facility::Shipyard,side));
        save(buildings,"airfield",facility(Facility::Airfield,side));
        save(buildings,"sam",facility(Facility::SAM,side),samHead(side));
        save(buildings,"academy",academy(side),academyHead(side),"ObservatoryDome");
        save(buildings,"lab",lab(side),labHead(side),"AcceleratorRings");
        save(buildings,"orbital",orbital(side),orbitalHead(side),"OrbitalGuideRails");
        save(buildings,"pulse",pulse(side),pulseHead(side),"PulseEmitterRotor");
        relay(buildings,side);
    }

    void galeModels(int side){
        using forge::K;
        const auto team=root/"gale"/(side?"red":"blue");
        // Mirrored file names permit swapping an entire faction in a model viewer.
        constexpr const char* names[]={
            "rifle","rocket","scout","tank","howitzer","harvester","mcv","headquarters","power","refinery","barracks","factory","sentry","repair",
            "flak","cutter","frigate","cruiser","submarine","interceptor","gunship","bomber","seeker","shipyard","airfield","sam","lander","lift",
            "marksman","mechanic","siege","barrage","tender","carrier","mariner","sentinel","academy","lab","orbital","pulse",
            "medic","engineer","skyguard","sapper","mortar","warden","hero","wall","bastion","citadel","bombard"};
        static_assert(std::size(names)==forge::kinds);
        for(int i=0;i<forge::kinds;i++){
            K k=K(i);std::string name=names[i];
            auto dir=team/(forge::infantry(k)?"infantry":forge::building(k)?"buildings":forge::vehicle(k)?"vehicles":forge::ship(k)?"navy":"aircraft");
            auto base=galeModel(k,side);
            if(forge::infantry(k)){
                save(dir,name,base);
                save(dir,name+"_stride_a",galeModel(k,side,2));
                save(dir,name+"_stride_b",galeModel(k,side,1));
                save(dir,name+"_braced",galeModel(k,side,3));
                continue;
            }
            const char* joint=k==K::Gunship?"Rotor":k==K::Mechanic?"RepairArm":
                (k==K::Carrier||k==K::Sentinel||k==K::Seeker)?"Radar":k==K::Lab?"AcceleratorRings":
                k==K::Academy?"ObservatoryDome":k==K::Orbital?"OrbitalGuideRails":k==K::Pulse?"PulseEmitterRotor":"Turret";
            save(dir,name,base,k==K::Wall?Mesh{}:galeModel(k,side,5),joint);
            if(forge::transport(k)||k==K::Hauler){
                auto loaded=galeModel(k,side,4);
                auto same=[](const Vertex& a,const Vertex& b){
                    return a.color==b.color&&a.p.x==b.p.x&&a.p.y==b.p.y&&a.p.z==b.p.z&&
                        a.n.x==b.n.x&&a.n.y==b.n.y&&a.n.z==b.n.z;
                };
                if(loaded.vertices.size()<=base.vertices.size()||
                   !std::equal(base.vertices.begin(),base.vertices.end(),loaded.vertices.begin(),same))
                    throw std::runtime_error("Cargo prefix mismatch: "+name);
                loaded.vertices.erase(loaded.vertices.begin(),loaded.vertices.begin()+base.vertices.size());
                save(dir,name+"_loaded",base,loaded,"Cargo");
            }
        }
        save(team/"aircraft","drone",wingDrone(side));
        save(team/"ordnance","field_mine",wingMine(side));
    }

    void relay(const fs::path& buildings,int side) {
        save(buildings,"relay",relayStation(side),relayRadar(side),"Radar");
        save(buildings,"supply_yard",serviceBuilding(0,side));
        save(buildings,"hospital",serviceBuilding(1,side));
        save(buildings,"workshop",serviceBuilding(2,side));
    }

    void coastModels(int side) {
        using forge::K;
        const auto team=root/(side?"red":"blue");
        for(bool wing:{false,true}){
            auto pack=wing?root/"gale"/(side?"red":"blue"):team;
            auto civil=pack/"buildings",parts=pack/"coast";
            if(!wing){
                save(civil,"wall",wallSection(false,side,0));
                save(civil,"bastion",bastion(false,side,false),bastion(false,side,true));
                save(civil,"citadel",citadel(false,side,false),citadel(false,side,true));
                save(pack/"vehicles","bombard",bombard(false,side,false),bombard(false,side,true));
            }
            for(int mask=1;mask<16;mask++)
                save(parts,std::format("wall_{:02}",mask),wallSection(wing,side,mask));
            save(parts,"pontoon",pontoon(wing,side));
            for(auto [kind,name]:std::initializer_list<std::pair<K,const char*>>{
                {K::MCV,"mcv"},{K::Hauler,"harvester"},{K::Mechanic,"mechanic"},
                {K::Scout,"scout"},{K::Engineer,"engineer"},{K::Hero,"hero"}})
                save(parts,std::string(name)+"_swim",swimKit(kind,wing,side));
            for(bool champion:{false,true})for(int pose:{0,1})
                save(parts,std::format("fallen_{}_{}",champion?"hero":"troop",pose),fallenSoldier(wing,side,champion,pose));
        }
        for(int variant=0;variant<3;variant++){
            auto name=std::format("house_{}",variant);
            save(team/"buildings",name,civilianHouse(variant,side));
            if(!side)save(root/"neutral"/"buildings",name,civilianHouse(variant,-1));
        }
        save(team/"buildings","pad_open",parkingPad(side,false));
        save(team/"buildings","pad_occupied",parkingPad(side,true));
    }

    void doctrineModels(int side){
        using forge::K;
        for(bool wing:{false,true}){
            auto dir=(wing?root/"gale":root)/(side?"red":"blue")/"doctrine";
            const auto heavy=wing?galeModel(K::Siege,side,5):siegeHead(side);
            auto chassis=wing?galeModel(K::Siege,side):siegeTank(side);
            const auto rig=assaultRig(wing,side);
            chassis.vertices.insert(chassis.vertices.end(),rig.vertices.begin(),rig.vertices.end());
            save(dir,"siege_active",chassis,heavy);
            save(dir,"tank_alternate",wing?galeModel(K::Tank,side):vehicle(Vehicle::Tank,side),
                 alternateTankHead(wing,side));
            save(dir,"harvester_beacon",wing?galeModel(K::Hauler,side):vehicle(Vehicle::Harvester,side),
                 fieldRelay(wing,side),"FieldRelay");
            if(!wing){
                save(dir,"bunker",fieldBunker(side,0));
                save(dir,"bunker_occupied",fieldBunker(side,1));
                save(dir,"flare",signalProp(0,side));
                save(dir,"focus_array",signalProp(1,side));
                save(dir,"pulse_emitter",signalProp(4,side));
            }else{
                save(dir,"cluster_warhead",signalProp(2,side));
                save(dir,"pulse_drone",signalProp(3,side));
                save(dir,"parachute",parachute(side));
            }
        }
    }

    void props() {
        save(root/"scenery","gold_mine",goldWorks(false));
        save(root/"scenery","offshore_gold_mine",goldWorks(true));
        save(root/"scenery","refinery_pad",refineryApron(false));
        save(root/"scenery","offshore_refinery_pad",refineryApron(true));
        save(root/"scenery","offshore_ore",offshoreOre(false));
        save(root/"scenery","offshore_rich_ore",offshoreOre(true));
        constexpr std::pair<Scenery,const char*> sceneryTypes[]={
            {Scenery::Palm,"palm"},{Scenery::Pine,"pine"},{Scenery::Bush,"bush"},
            {Scenery::Outcrop,"outcrop"},{Scenery::Stone,"stone"},{Scenery::Ore,"ore"},
            {Scenery::RichOre,"rich_ore"},{Scenery::Reeds,"reeds"},{Scenery::Crate,"crate"},
            {Scenery::Beacon,"beacon"}
        };
        for(auto [kind,name]:sceneryTypes)
            for(int i=0;i<3;++i)
                save(root/"scenery",std::format("{}_{}",name,i),scenery(kind,i));
    }
};

constexpr const char* guide=R"md(# 铸潮 · 原生模型

这 545 个 GLB 文件由游戏的 C++ 几何生成，包含本版的新设施和旧版矿石素材。每个文件都能单独导入，已包含材质，无需外部纹理。

## 查找模型

海堤工业使用 [blue](blue/) 和 [red](red/) 两种涂装，每套 133 个文件。岚翼联邦的 [gale/blue](gale/blue/) 和 [gale/red](gale/red/) 每套有 118 个文件。阵营使用同名文件表示同职能模型。岚翼另有专属舰载机、伞具与磁雷，中立设施、制导导弹、重型鱼雷、航空炸弹与深水炸弹在两阵营共用，按队色读取海堤目录。

`infantry/hero.glb` 在海堤工业对应镇澜，在岚翼联邦对应流萤。两人的武器、背负装备和释放技能姿势不同。下表为海堤目录，省略 `.glb` 后缀。

| 目录 | 数量 | 文件名与模型 |
| --- | --- | --- |
| `vehicles/` | 11 | `bombard` 裂陆攻城炮、 `scout` 沙鸥侦察车、`tank` 砺石主战坦克、`howitzer` 滚雷自行火炮、`flak` 风墙防空车、`siege` 磐岳超重坦克、`barrage` 骤雨火箭车、`mechanic` 缝合维修车、`mcv` 潮汐基地车、`harvester` 和 `harvester_loaded` 岩蟹采矿车 |
| `infantry/` | 40 | `rifle` 岸防步兵、`rocket` 反甲射手、`marksman` 寒鸦狙击手、`medic` 白芷医疗兵、`engineer` 桥钉工程师、`skyguard` 隼眼防空兵、`sapper` 伏砂布雷兵、`mortar` 山雀迫击炮兵、`warden` 霆卫磁暴兵、`hero` 镇澜，每种有四个姿态 |
| `navy/` | 8 | `cutter` 飞沫防空艇、`frigate` 听潮猎潜舰、`cruiser` 断崖巡洋舰、`submarine` 黑鳍潜艇、`carrier` 海嵴无人航母、`tender` 港湾补给舰、`lander` 和 `lander_loaded` 渡礁登陆艇 |
| `aircraft/` | 9 | `interceptor` 折翼截击机、`gunship` 火蜂武装直升机、`bomber` 沉云轰炸机、`seeker` 白鹭反潜机、`mariner` 鱼鹰鱼雷机、`sentinel` 长明预警机、`drone` 舰载攻击无人机、`lift` 和 `lift_loaded` 苍鹭运输机 |
| `buildings/` | 26 | `supply_yard` 陆上补给站、`hospital` 医院、`workshop` 汽修厂、 `wall` 围墙、`bastion` 二级炮塔、`citadel` 三级炮塔、`house_0` 至 `house_2` 三种驻军楼、`pad_open` 与 `pad_occupied` 机场机位、 `headquarters` 海堤指挥部、`power` 涡流发电站、`refinery` 矿石精炼厂、`barracks` 岸防兵营、`factory` 装甲重工厂、`sentry` 哨戒炮塔、`repair` 野战维修站、`shipyard` 潮门船厂、`airfield` 云栈机场、`sam` 长弓防空塔、`relay` 海上补给站、`academy` 远望研究所、`lab` 深蓝实验室、`orbital` 天穹轨道炮、`pulse` 静海脉冲塔 |
| `coast/` | 26 | `pontoon` 平台、6 套 `*_swim` 两栖附加部件、4 种 `fallen_*` 倒地姿态，及 `wall_01` 至 `wall_15` 各种连接方向的墙段 |
| `ordnance/` | 5 | `guided_missile` 制导导弹、`heavy_torpedo` 重型鱼雷、`aerial_bomb` 航空炸弹、`depth_charge` 深水炸弹、`field_mine` 反载具磁雷 |

## 矿区争夺

[中立设施](neutral/buildings/) 包含三种驻军楼、[海上补给站](neutral/buildings/relay.glb)、[陆上补给站](neutral/buildings/supply_yard.glb)、[医院](neutral/buildings/hospital.glb) 和 [汽修厂](neutral/buildings/workshop.glb)。接管后的蓝、红两种涂装分别在 `blue/buildings/` 和 `red/buildings/` 中。

[景物目录](scenery/) 有 36 个文件。新地图使用 `gold_mine` 和 `refinery_pad`，海上版本带 `offshore_` 前缀。游戏中矿体与地基的中心相距 12 格。目录保留了旧的贫、富矿模型供查看，新地图矿物价值统一。其余景物包括树木、灌木、岩石、芦苇、货箱和信标。

## 守势与突袭

每套涂装的 `doctrine/` 目录收录技能所用的装备。下表中，三种整车模型已经装配到车体上，炮塔保留独立转轴。

| 文件 | 用途 |
| --- | --- |
| `tank_alternate.glb` | 砺石短程榴弹炮，或飞镰反甲导弹组 |
| `siege_active.glb` | 磐岳护盾发生器，或裂穹超频散热架 |
| `harvester_beacon.glb` | 展开信标的两栖矿车，信标为独立的 FieldRelay 节点 |
| `bunker.glb`、`bunker_occupied.glb` | 海堤野战堡空置和驻军状态 |
| `flare.glb`、`focus_array.glb`、`pulse_emitter.glb` | 海堤伞降照明弹、聚焦环和电磁压制装置 |
| `cluster_warhead.glb`、`pulse_drone.glb` | 岚翼分弹与脉冲无人机 |
| `parachute.glb` | 岚翼「破阵空降」的伞衣与吊绳，与步兵模型共用原点 |

## 姿态与装载状态

- `*_swim` 是水中额外显示的装备，在原点与单位主体叠放使用。围墙连接编号可相加，+X 为 1，−X 为 2，+Z 为 4，−Z 为 8。

- 步兵无后缀表示待命。`_stride_a` 和 `_stride_b` 是两个行走姿态，`_braced` 是架枪、架设或作业姿态。每份文件都是独立的静态网格，尚未绑定骨骼。
- `_loaded` 表示满载状态。采矿车的矿斗装满矿石，登陆艇的甲板载有一辆六轮装甲运兵车。运输机通过机顶与舱门指示灯显示载员状态。

## 在 Blender 中编辑

通过 glTF 2.0 导入器打开选定的 GLB 文件，切换至材质预览。各颜色按材质槽区分，名称末尾的六位十六进制数是原始 sRGB 色值。

在大纲视图中展开根对象，可单独编辑以下部件。

| 子对象 | 对应部件 |
| --- | --- |
| `Turret` | 车载、舰载和防御建筑的可旋转炮塔或发射架 |
| `RepairArm` | 缝合维修车的折臂与维修钳 |
| `Rotor` | 火蜂武装直升机的主旋翼 |
| `Radar` | 白鹭反潜机、长明预警机、海嵴无人航母和海上补给站的雷达 |
| `Cargo` | 满载矿车的矿石、登陆艇上的运兵车或岚翼运输机的客舱，可单独隐藏 |
| `ObservatoryDome` | 远望研究所的观测穹顶与探镜 |
| `AcceleratorRings` | 深蓝实验室的双环与核心柱 |
| `OrbitalGuideRails` | 天穹轨道炮的三叉导引阵 |
| `PulseEmitterRotor` | 静海脉冲塔的三叶发射阵 |

GLB 采用 Y 轴向上的原始空间，移动单位局部前向为 +X。子对象与主体共用局部原点，在 Blender 中绕竖直轴旋转活动部件即可预览转动。模型未烘焙动画。

请把编辑成果另存到其他目录。再次运行导出工具会重新生成同名文件。目前游戏直接使用 `src/art/` 下的 C++ 几何，修改 GLB 后还需另行接入才能影响游戏画面。
)md";

int run(int argc,const fs::path& target) {
    if(argc>2||target=="-h"||target=="--help") {
        std::cout<<"Usage: TideForgeExport [output-directory]\n"
                    "Default: models. Existing named exports will be regenerated.\n";
        return argc>2?2:0;
    }
    try {
        if(target.empty()) throw std::runtime_error("Please specify a directory");
        Catalogue all{target};
        all.teamModels(0);
        all.teamModels(1);
        all.galeModels(0);all.galeModels(1);
        all.relay(target/"neutral"/"buildings",-1);
        all.coastModels(0);all.coastModels(1);
        all.doctrineModels(0);all.doctrineModels(1);
        all.props();
        if(all.files!=545)throw std::runtime_error("Incomplete model set");
        writeFile(target/"README_CN.md",guide);
        std::cout<<"Exported "<<all.files<<" GLB models ("<<all.total<<" bytes).\n";
        return 0;
    } catch(const std::exception& ex) {
        std::cerr<<"Model export failed: "<<ex.what()<<'\n';
        return 1;
    }
}
} // namespace

#ifdef _WIN32
int wmain(int argc,wchar_t** argv) { return run(argc,argc>1?argv[1]:L"models"); }
#else
int main(int argc,char** argv) { return run(argc,argc>1?argv[1]:"models"); }
#endif
