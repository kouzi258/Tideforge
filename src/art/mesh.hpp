#pragma once
#include <vector>
#include <cstdint>

namespace forge::art {
using Color = std::uint32_t; // 0xRRGGBB, sRGB
struct V { float x,y,z; };
constexpr V operator+(V a,V b){return {a.x+b.x,a.y+b.y,a.z+b.z};}
constexpr V operator-(V a,V b){return {a.x-b.x,a.y-b.y,a.z-b.z};}
constexpr V operator*(V a,float b){return {a.x*b,a.y*b,a.z*b};}
struct Vertex { V p,n; Color color; };
struct Mesh { std::vector<Vertex> vertices; };
struct Paint { Color team,light,dark,trim,glass; };
constexpr Paint paint(int side){
    return side==0?Paint{0x237ad6,0x63bbff,0x1a3b67,0xffbf47,0x62e8fa}
                  :Paint{0xd34734,0xff9160,0x712d32,0xffcb58,0x9cebec};
}
// Y up, +X forward, +Z towards viewer. Full sizes. Right handed normals. Radians. No backface cull.
void tri(Mesh&,V a,V b,V c,Color);
void quad(Mesh&,V a,V b,V c,V d,Color);
void box(Mesh&,V center,V size,Color,float yaw=0);
// Rectangle w/ clipped XZ corners and optional top chamfer. Clip and chamfer in world units.
void bevel(Mesh&,V center,V size,float clip,Color,float topChamfer=0,float yaw=0);
void rod(Mesh&,V from,V to,float radius,Color,int sides=10);
void cone(Mesh&,V from,V to,float rFrom,float rTo,Color,int sides=10);
// Rectangular beam between two points, width measured perpendicular to Y and beam.
void bar(Mesh&,V from,V to,float width,float height,Color);
void orb(Mesh&,V center,V radii,Color,int sides=10,int rows=6);
void append(Mesh&,const Mesh& src,V translation,float yaw=0,V scale={1,1,1});
// All assets centered on their footprint at y=0. World units. Hull and weapon share origin,
// weapon rotates about local (x=0,z=0) at run time. No ground, badges/UI or baked shadows.
enum class Vehicle { Scout,Tank,Howitzer,Harvester,Command };
Mesh vehicle(Vehicle kind,int side,bool loaded=false);
Mesh weapon(Vehicle kind,int side);
enum class Structure { Command,Power,Refinery,Barracks,Factory,Turret,Repair };
Mesh building(Structure kind,int side);
Mesh sentryHead(int side);
enum class Vessel { Cutter,Frigate,Cruiser,Submarine };
Mesh ship(Vessel kind,int side);
Mesh navalWeapon(Vessel kind,int side);
enum class Aircraft { Interceptor,Gunship,Bomber,Seeker };
Mesh aircraft(Aircraft kind,int side);
Mesh rotor(Aircraft kind,int side);
enum class Facility { Shipyard,Airfield,SAM };
Mesh facility(Facility kind,int side);
Mesh flakVehicle(int side);
Mesh flakHead(int side);
Mesh samHead(int side);
Mesh relayStation(int side);
Mesh serviceBuilding(int type,int side);
Mesh missionHouse(int variant,int side);
Mesh freightPier(bool west);
Mesh portStandard(int status);
Mesh fuelDrum();
Mesh courier(int side);
Mesh propeller();
Mesh goldWorks(bool water);
Mesh refineryApron(bool water);
Mesh relayRadar(int side);
Mesh lander(int side,bool loaded);
Mesh lift(int side,bool loaded);
Mesh guidedMissile(int side);
Mesh heavyTorpedo(int side);
Mesh aerialBomb(int side);
Mesh depthCharge(int side);
Mesh academy(int side);
Mesh academyHead(int side);
Mesh lab(int side);
Mesh labHead(int side);
Mesh orbital(int side);
Mesh orbitalHead(int side);
Mesh pulse(int side);
Mesh pulseHead(int side);
Mesh siegeTank(int side);
Mesh siegeHead(int side);
Mesh barrageTruck(int side);
Mesh barrageHead(int side);
Mesh mechanic(int side);
Mesh mechanicHead(int side);
Mesh carrier(int side);
Mesh carrierRadar(int side);
Mesh tender(int side);
Mesh mariner(int side);
Mesh sentinel(int side);
Mesh sentinelRadar(int side);
Mesh drone(int side);
Mesh marksman(int side,int stride=0,bool kneel=false);
Mesh medic(int side,int stride=0,bool kneel=false);
Mesh engineer(int side,int stride=0,bool kneel=false);
Mesh skyguard(int side,int stride=0,bool kneel=false);
Mesh sapper(int side,int stride=0,bool kneel=false);
Mesh mortar(int side,int stride=0,bool kneel=false);
Mesh warden(int side,int stride=0,bool kneel=false);
Mesh fieldMine(int side);
// Infantry stride -1,0,1, kneel when ability armed.
Mesh soldier(bool rocket,int side,int stride=0,bool kneel=false);
enum class Scenery { Palm,Pine,Bush,Outcrop,Stone,Ore,RichOre,Reeds,Crate,Beacon };
Mesh scenery(Scenery kind,int variant=0);
}
