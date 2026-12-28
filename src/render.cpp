#include "render.hpp"
#include "shader.hpp"
#include "art/wing.hpp"
#include <windows.h>
#include <d3d11.h>
#include <d3dcompiler.h>
#include <dxgi1_6.h>
#include <DirectXMath.h>
#include <d2d1.h>
#include <dwrite.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <map>
#include <stdexcept>
#include <format>
#include <tuple>
#include <cstring>
using Microsoft::WRL::ComPtr;
using namespace DirectX;
namespace forge {
namespace {
void require(HRESULT hr,const char* what){
    if(FAILED(hr))throw std::runtime_error(std::format("{} (HRESULT {:08X})",what,unsigned(hr)));
}
#define HR(x) require((x),#x)
D2D1_COLOR_F color(RGB c,float a=1){return D2D1::ColorF(c,a);}
D2D1_RECT_F bounds(Rect r){return {r.x,r.y,r.x+r.w,r.y+r.h};}
D2D1_POINT_2F pt(XY p){return {p.x,p.y};}
struct Batch {int index;UINT first,count;};
struct Stream {float px,py,pz,c,sx,sy,sz,s,mat,flash,unused1,unused2;};
struct alignas(16) BattleLight{
    XMFLOAT4 source,energy;
};
struct alignas(16) Uniforms{
    XMFLOAT4X4 vp,sun;
    XMFLOAT4 env,eye;
    BattleLight points[8];
    XMFLOAT4 burns[12];
    XMUINT4 used;
    XMFLOAT4 battleView;
};
void battleLights(Uniforms& c,const Game& g,const View& view,float seconds){
    // Sort only the bounded visible set. The cost on the GPU is independent
    // of the number of simultaneous volleys on a large map.
    constexpr unsigned limit=unsigned(std::size(Uniforms{}.points));
    std::array<float,limit> power{};
    auto light=[&](P where,float y,float r,float energy,RGB rgb){
        if(energy<.018f||!g.visible(where)||!view.area.inset(-r*view.zoom).contains(view.project(where,y)))return;
        float rank=r*r*energy;
        unsigned slot=0;
        if(c.used.x<limit)slot=c.used.x++;
        else{
            slot=unsigned(std::min_element(power.begin(),power.end())-power.begin());
            if(power[slot]>=rank)return;
        }
        power[slot]=rank;
        c.points[slot]={{where.x,y,where.z,1/(r*r)},{((rgb>>16)&255)*energy/255.f,((rgb>>8)&255)*energy/255.f,(rgb&255)*energy/255.f,0}};
    };
    if(view.zoom<3.1f)return;
    for(auto it=g.effects.rbegin();it!=g.effects.rend();++it){
        const auto& e=*it;
        float age=g.clock+seconds-e.begin;
        if(age<0||age>=e.life)continue;
        float t=age/e.life;
        float decay=(1-t)*(1-t);
        switch(e.kind){
        case Fx::Scorch:
            if(c.used.y<std::size(c.burns)&&g.visible(e.a)&&view.area.inset(-view.zoom*e.radius).contains(view.project(e.a)))
                c.burns[c.used.y++]={e.a.x,e.a.z,1.f/(e.radius*e.radius),std::min(1.f,(1-t)*2.2f)};
            break;
        case Fx::Fire:
            if(age<.119f&&e.ammo!=Hit::Torpedo&&e.ammo!=Hit::Depth&&e.ammo!=Hit::Bomb&&e.ammo!=Hit::Drone){
                bool smallArm=e.ammo==Hit::Auto||e.ammo==Hit::Rifle;
                RGB tint=e.ammo==Hit::Ion?0x29faff:e.ammo==Hit::Rail?0xffde52:0xff9c44;
                light(e.a,e.h+.22f,smallArm?2.1f:4.2f,(smallArm?.39f:.93f)*(1-age/.119f),tint);
            }
            break;
        case Fx::Hit:
            light(e.a,e.h+.18f,1.f+e.radius*2.35f,.58f*decay,
                  e.ammo==Hit::Ion||e.ammo==Hit::Flak?0x54caff:0xff8938);break;
        case Fx::Boom:
            light(e.a,e.h+.58f+e.radius*t*.34f,2.67f+1.58f*e.radius,1.18f*decay,t<.16f?0xffaa55:0xff641a);break;
        case Fx::Splash:
            light(e.a,.81f,1.2f+1.48f*e.radius,.56f*decay,0x6bdbff);break;
        case Fx::Arc:case Fx::Intercept:
            light(e.b,e.h2,3.15f,.69f*decay,e.side?0xff6299:0x69dcff);break;
        case Fx::Emp:case Fx::Shock:case Fx::Bulwark:case Fx::Pulse:
            light(e.a,.8f,2+e.radius*(1+t),.61f*decay,e.kind==Fx::Emp?0x9e64ff:0x39eeff);break;
        case Fx::Deploy:case Fx::Heal:
            light(e.a,e.h,2.5f,.38f*decay,0x20ff9a);break;
        case Fx::Overload:case Fx::Airburst:case Fx::Impact:
            light(e.a,e.h,2+e.radius,.51f*decay,0xff4d17);break;
        case Fx::Beam:
            light(e.a,2,11,1.2f*std::sin(pi*t),0xffac43);break;
        default:break;
        }
    }
    for(auto& field:g.protocolFields)if(field.id==ProtocolId::Dome||field.id==ProtocolId::Swarm){
        const auto& d=protocolSpec(field.id);
        float fade=bound((d.duration-(g.frame-field.begin))*.1f,0.f,1.f);
        light(field.p,2.2f,d.radius*1.34f,.245f*fade,field.side?0xff5529:field.id==ProtocolId::Dome?0x29dcff:0x2affa7);
    }
}
ComPtr<ID3DBlob> compile(const char* entry,const char* target){
    ComPtr<ID3DBlob> bin,messages;
    HRESULT hr=D3DCompile(shaderCode,sizeof(shaderCode)-1,nullptr,nullptr,nullptr,entry,target,
        D3DCOMPILE_ENABLE_STRICTNESS|D3DCOMPILE_OPTIMIZATION_LEVEL3,0,&bin,&messages);
    if(FAILED(hr)&&messages)throw std::runtime_error(static_cast<const char*>(messages->GetBufferPointer()));
    require(hr,"HLSL compile");return bin;
}
struct Shape {ComPtr<ID3D11Buffer> buffer;UINT count=0;};
constexpr int thumbWidth=192,thumbHeight=124,thumbRows=(Art::liveries*kinds+6)/7;
}
struct Renderer::Impl{
    HWND hwnd;
    int width=0,height=0;
    std::wstring adapterName;
    UINT samples=1;
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> ctx;
    ComPtr<IDXGISwapChain1> swap;
    ComPtr<ID3D11Texture2D> buffer,colorTex,depthTex,shadowTex,fogTex;
    ComPtr<ID3D11RenderTargetView> target;
    ComPtr<ID3D11DepthStencilView> depth,shadow;
    ComPtr<ID3D11ShaderResourceView> shadowRead,fogRead,shores[3];
    ByteMap fogPixels{World::cells};
    ComPtr<ID3D11SamplerState> shadowSample,fogSample;
    ComPtr<ID3D11RasterizerState> raster;
    ComPtr<ID3D11InputLayout> layout;
    ComPtr<ID3D11VertexShader> vs,depthVS;
    ComPtr<ID3D11PixelShader> ps;
    ComPtr<ID3D11Buffer> uniforms,stream,particleStream;
    ComPtr<ID3D11InputLayout> particleLayout;
    ComPtr<ID3D11VertexShader> particleVS;
    ComPtr<ID3D11PixelShader> particlePS;
    ComPtr<ID3D11BlendState> particleBlend;
    UINT particleCapacity=0;
    std::array<Shape,Art::count> objects;
    std::vector<Instance> scenery,wideScenery,northScenery,visible;
    std::vector<Stream> data;
    std::vector<Batch> batches;
    std::vector<std::uint8_t> atlasData;
    ComPtr<ID2D1Factory> d2;
    ComPtr<IDWriteFactory> write;
    ComPtr<ID2D1RenderTarget> ui;
    ComPtr<ID2D1Bitmap> atlas;
    ComPtr<ID2D1SolidColorBrush> pen;
    std::map<RGB,ComPtr<ID2D1RadialGradientBrush>> lights;
    std::map<std::tuple<int,bool,int,bool>,ComPtr<IDWriteTextFormat>> fonts;
    unsigned capacity=0;
    int lastFog=-1;
    const Game* lastGame=nullptr;
    void uploadCoast(const Arena& map,int n){
        std::vector<P> coastData(World::cells,{-30,0});
        for(int row=-map.halfZ;row<=map.halfZ;row++)for(int x=-map.halfX;x<=map.halfX;x++){
            P sampleAt{float(x),float(row)};
            coastData[World::id(x,row)]={map.shore(sampleAt),map.beach(sampleAt)?1.f:0.f};
        }
        auto t=textureDesc(World::width,World::height,DXGI_FORMAT_R32G32_FLOAT,D3D11_BIND_SHADER_RESOURCE);
        t.Usage=D3D11_USAGE_IMMUTABLE;
        D3D11_SUBRESOURCE_DATA pixels{coastData.data(),UINT(World::width*sizeof(P)),0};
        ComPtr<ID3D11Texture2D> texture;
        HR(device->CreateTexture2D(&t,&pixels,&texture));
        HR(device->CreateShaderResourceView(texture.Get(),nullptr,&shores[n]));
    }
    Impl(HWND h):hwnd(h){
        ComPtr<IDXGIFactory6> factory;HR(CreateDXGIFactory1(IID_PPV_ARGS(&factory)));
        ComPtr<IDXGIAdapter1> adapter;
        factory->EnumAdapterByGpuPreference(0,DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE,IID_PPV_ARGS(&adapter));
        const D3D_FEATURE_LEVEL levels[]={D3D_FEATURE_LEVEL_11_1,D3D_FEATURE_LEVEL_11_0};
        auto create=[&](IDXGIAdapter* gpu,D3D_DRIVER_TYPE type){
            return D3D11CreateDevice(gpu,type,nullptr,D3D11_CREATE_DEVICE_BGRA_SUPPORT,levels,2,D3D11_SDK_VERSION,&device,nullptr,&ctx);
        };
        if(!adapter||FAILED(create(adapter.Get(),D3D_DRIVER_TYPE_UNKNOWN))){
            adapter.Reset();
            if(FAILED(create(nullptr,D3D_DRIVER_TYPE_HARDWARE)))HR(create(nullptr,D3D_DRIVER_TYPE_WARP));
        }
        ComPtr<IDXGIDevice> dx;HR(device.As(&dx));ComPtr<IDXGIAdapter> current;
        HR(dx->GetAdapter(&current));DXGI_ADAPTER_DESC desc{};current->GetDesc(&desc);adapterName=desc.Description;
        DXGI_SWAP_CHAIN_DESC1 sd{};
        sd.Format=DXGI_FORMAT_B8G8R8A8_UNORM;sd.SampleDesc.Count=1;
        sd.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;sd.BufferCount=2;
        sd.SwapEffect=DXGI_SWAP_EFFECT_FLIP_DISCARD;sd.Scaling=DXGI_SCALING_STRETCH;
        HR(factory->CreateSwapChainForHwnd(device.Get(),hwnd,&sd,nullptr,nullptr,&swap));
        factory->MakeWindowAssociation(hwnd,DXGI_MWA_NO_ALT_ENTER);
        UINT quality=0;
        if(SUCCEEDED(device->CheckMultisampleQualityLevels(sd.Format,4,&quality))&&quality>0)samples=4;
        HR(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,d2.GetAddressOf()));
        HR(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,__uuidof(IDWriteFactory),reinterpret_cast<IUnknown**>(write.GetAddressOf())));
        pipeline();buildArt();makeAtlas();
    }
    void pipeline(){
        auto v=compile("vs","vs_5_0"),p=compile("ps","ps_5_0"),z=compile("depthVS","vs_5_0");
        HR(device->CreateVertexShader(v->GetBufferPointer(),v->GetBufferSize(),nullptr,&vs));
        HR(device->CreateVertexShader(z->GetBufferPointer(),z->GetBufferSize(),nullptr,&depthVS));
        HR(device->CreatePixelShader(p->GetBufferPointer(),p->GetBufferSize(),nullptr,&ps));
        D3D11_INPUT_ELEMENT_DESC attrs[]={
            {"POSITION",0,DXGI_FORMAT_R32G32B32_FLOAT,0,0,D3D11_INPUT_PER_VERTEX_DATA,0},
            {"NORMAL",0,DXGI_FORMAT_R32G32B32_FLOAT,0,12,D3D11_INPUT_PER_VERTEX_DATA,0},
            {"COLOR",0,DXGI_FORMAT_R32_UINT,0,24,D3D11_INPUT_PER_VERTEX_DATA,0},
            {"INSTANCE",0,DXGI_FORMAT_R32G32B32A32_FLOAT,1,0,D3D11_INPUT_PER_INSTANCE_DATA,1},
            {"INSTANCE",1,DXGI_FORMAT_R32G32B32A32_FLOAT,1,16,D3D11_INPUT_PER_INSTANCE_DATA,1},
            {"INSTANCE",2,DXGI_FORMAT_R32G32B32A32_FLOAT,1,32,D3D11_INPUT_PER_INSTANCE_DATA,1}
        };
        HR(device->CreateInputLayout(attrs,UINT(std::size(attrs)),v->GetBufferPointer(),v->GetBufferSize(),&layout));
        static_assert(sizeof(Particles::Item)==40&&offsetof(Particles::Item,rgb)==32);
        auto fxV=compile("fxVS","vs_5_0"),fxP=compile("fxPS","ps_5_0");
        HR(device->CreateVertexShader(fxV->GetBufferPointer(),fxV->GetBufferSize(),nullptr,&particleVS));
        HR(device->CreatePixelShader(fxP->GetBufferPointer(),fxP->GetBufferSize(),nullptr,&particlePS));
        D3D11_INPUT_ELEMENT_DESC attributes[]={
            {"PARTICLE",0,DXGI_FORMAT_R32G32B32A32_FLOAT,0,0,D3D11_INPUT_PER_INSTANCE_DATA,1},
            {"PARTICLE",1,DXGI_FORMAT_R32G32B32A32_FLOAT,0,16,D3D11_INPUT_PER_INSTANCE_DATA,1},
            {"PARTICLE",2,DXGI_FORMAT_R32G32_UINT,0,32,D3D11_INPUT_PER_INSTANCE_DATA,1}
        };
        HR(device->CreateInputLayout(attributes,UINT(std::size(attributes)),fxV->GetBufferPointer(),fxV->GetBufferSize(),&particleLayout));
        D3D11_BLEND_DESC blend{};
        blend.RenderTarget[0]={TRUE,D3D11_BLEND_SRC_ALPHA,D3D11_BLEND_INV_SRC_ALPHA,D3D11_BLEND_OP_ADD,
                              D3D11_BLEND_ONE,D3D11_BLEND_INV_SRC_ALPHA,D3D11_BLEND_OP_ADD,D3D11_COLOR_WRITE_ENABLE_ALL};
        HR(device->CreateBlendState(&blend,&particleBlend));
        D3D11_BUFFER_DESC b{};b.ByteWidth=sizeof(Uniforms);b.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
        HR(device->CreateBuffer(&b,nullptr,&uniforms));
        D3D11_RASTERIZER_DESC r{};r.FillMode=D3D11_FILL_SOLID;r.CullMode=D3D11_CULL_NONE;
        r.MultisampleEnable=TRUE;r.DepthClipEnable=TRUE;
        HR(device->CreateRasterizerState(&r,&raster));
        auto t=textureDesc(2048,2048,DXGI_FORMAT_R32_TYPELESS,D3D11_BIND_DEPTH_STENCIL|D3D11_BIND_SHADER_RESOURCE);
        HR(device->CreateTexture2D(&t,nullptr,&shadowTex));
        D3D11_DEPTH_STENCIL_VIEW_DESC d{};d.Format=DXGI_FORMAT_D32_FLOAT;d.ViewDimension=D3D11_DSV_DIMENSION_TEXTURE2D;
        HR(device->CreateDepthStencilView(shadowTex.Get(),&d,&shadow));
        D3D11_SHADER_RESOURCE_VIEW_DESC sr{};sr.Format=DXGI_FORMAT_R32_FLOAT;
        sr.ViewDimension=D3D11_SRV_DIMENSION_TEXTURE2D;sr.Texture2D.MipLevels=1;
        HR(device->CreateShaderResourceView(shadowTex.Get(),&sr,&shadowRead));
        t=textureDesc(World::width,World::height,DXGI_FORMAT_R8_UNORM,D3D11_BIND_SHADER_RESOURCE);
        HR(device->CreateTexture2D(&t,nullptr,&fogTex));
        HR(device->CreateShaderResourceView(fogTex.Get(),nullptr,&fogRead));
        // The coastline is sampled directly from the pathfinder's terrain.
        // The two channels describe the shoreline distance and the slipways.
        for(int n=0;n<2;n++)uploadCoast(battlefield(n!=0),n);
        D3D11_SAMPLER_DESC a{};
        a.AddressU=a.AddressV=a.AddressW=D3D11_TEXTURE_ADDRESS_CLAMP;a.MaxLOD=D3D11_FLOAT32_MAX;
        a.Filter=D3D11_FILTER_COMPARISON_MIN_MAG_LINEAR_MIP_POINT;a.ComparisonFunc=D3D11_COMPARISON_LESS_EQUAL;
        HR(device->CreateSamplerState(&a,&shadowSample));
        a.Filter=D3D11_FILTER_MIN_MAG_LINEAR_MIP_POINT;a.ComparisonFunc=D3D11_COMPARISON_ALWAYS;
        HR(device->CreateSamplerState(&a,&fogSample));
    }
    static D3D11_TEXTURE2D_DESC textureDesc(int w,int h,DXGI_FORMAT fmt,UINT flags,UINT count=1){
        D3D11_TEXTURE2D_DESC d{};d.Width=w;d.Height=h;d.MipLevels=1;d.ArraySize=1;
        d.Format=fmt;d.SampleDesc.Count=count;d.BindFlags=flags;return d;
    }
    void geometry(int id,const art::Mesh& m){
        if(m.vertices.empty())return;
        D3D11_BUFFER_DESC b{};b.ByteWidth=UINT(m.vertices.size()*sizeof(art::Vertex));b.Usage=D3D11_USAGE_IMMUTABLE;b.BindFlags=D3D11_BIND_VERTEX_BUFFER;
        D3D11_SUBRESOURCE_DATA init{m.vertices.data(),0,0};
        auto& obj=objects[id];obj.count=UINT(m.vertices.size());
        HR(device->CreateBuffer(&b,&init,&obj.buffer));
    }
    void buildArt(){
        using namespace art;
        for(int s=0;s<2;s++){
            for(K k:{K::Rifle,K::Rocket})for(int pose=0;pose<4;pose++){
                geometry(Art::part(k,s,pose),soldier(k==K::Rocket,s,pose==1?1:pose==2?-1:0,pose==3));
            }
            for(int i=0;i<5;i++){
                K k=K(i+ix(K::Scout));geometry(Art::part(k,s),vehicle(Vehicle(i),s));
                if(k==K::Hauler)geometry(Art::part(k,s,4),vehicle(Vehicle(i),s,true));
                if(Art::head(k))geometry(Art::part(k,s,5),weapon(Vehicle(i),s));
            }
            for(int i=0;i<7;i++)geometry(Art::part(K(i+ix(K::Base)),s),art::building(Structure(i),s));
            geometry(Art::part(K::Turret,s,5),sentryHead(s));
            geometry(Art::part(K::Flak,s),flakVehicle(s));
            geometry(Art::part(K::Flak,s,5),flakHead(s));
            for(int i=0;i<4;i++){
                K boat=fleet[i],planeType=squadron[i];
                geometry(Art::part(boat,s),art::ship(Vessel(i),s));
                geometry(Art::part(boat,s,5),navalWeapon(Vessel(i),s));
                geometry(Art::part(planeType,s),aircraft(Aircraft(i),s));
                geometry(Art::part(planeType,s,5),rotor(Aircraft(i),s));
            }
            for(int i=0;i<3;i++)geometry(Art::part(K(ix(K::Shipyard)+i),s),facility(Facility(i),s));
            geometry(Art::part(K::Sam,s,5),samHead(s));
            for(int pose:{0,4}){
                geometry(Art::part(K::Lander,s,pose),lander(s,pose!=0));
                geometry(Art::part(K::Lift,s,pose),lift(s,pose!=0));
            }
            for(int pose=0;pose<4;++pose){
            int stride=pose==1?1:pose==2?-1:0;
            geometry(Art::part(K::Marksman,s,pose),marksman(s,stride,pose==3));
            geometry(Art::part(K::Medic,s,pose),medic(s,stride,pose==3));
            geometry(Art::part(K::Engineer,s,pose),engineer(s,stride,pose==3));
            geometry(Art::part(K::Skyguard,s,pose),skyguard(s,stride,pose==3));
            geometry(Art::part(K::Sapper,s,pose),sapper(s,stride,pose==3));
            geometry(Art::part(K::Mortar,s,pose),mortar(s,stride,pose==3));
            geometry(Art::part(K::Warden,s,pose),warden(s,stride,pose==3));
            geometry(Art::part(K::Hero,s,pose),hero(false,s,stride,pose==3));
        }
        geometry(Art::mine+s,fieldMine(s));
            auto parts=[&](K k,Mesh(*base)(int),Mesh(*rotorPart)(int)=nullptr){
                geometry(Art::part(k,s),base(s));
                if(rotorPart)geometry(Art::part(k,s,5),rotorPart(s));
            };
            parts(K::Academy,academy,academyHead);parts(K::Lab,lab,labHead);
            parts(K::Orbital,orbital,orbitalHead);parts(K::Pulse,pulse,pulseHead);
            parts(K::Mechanic,mechanic,mechanicHead);parts(K::Siege,siegeTank,siegeHead);
            parts(K::Barrage,barrageTruck,barrageHead);parts(K::Tender,tender);
            parts(K::Carrier,carrier,carrierRadar);parts(K::Sentinel,sentinel,sentinelRadar);
            parts(K::Mariner,mariner);
            geometry(Art::drone+s,drone(s));
            geometry(Art::canopy+s,parachute(s));
            geometry(Art::missile+s,guidedMissile(s));
            geometry(Art::torpedo+s,heavyTorpedo(s));
            geometry(Art::bomb+s,aerialBomb(s));
            geometry(Art::charge+s,depthCharge(s));
            geometry(Art::drone+s+2,wingDrone(s));
            geometry(Art::mine+s+2,wingMine(s));
            for(auto k:{K::Wall,K::Bastion,K::Citadel,K::Bombard}){
                geometry(Art::part(k,s),coastModel(k,false,s,0));
                if(Art::head(k))geometry(Art::part(k,s,5),coastModel(k,false,s,5));
            }
            for(int skin:{s,s+2}){
                for(int mask=0;mask<16;mask++)geometry(Art::wallMesh(skin,mask),wallSection(skin>=2,s,mask));
                for(K k:{K::Scout,K::Hauler,K::MCV,K::Mechanic,K::Hero,K::Engineer})
                    geometry(Art::part(k,skin,6),swimKit(k,skin>=2,s));
                for(bool champion:{false,true})for(int pose:{0,1})
                    geometry(Art::body(skin,champion,pose),fallenSoldier(skin>=2,s,champion,pose));
                geometry(Art::platform+skin,pontoon(skin>=2,s));
                geometry(Art::part(K::Tank,skin,7),alternateTankHead(skin>=2,s));
                geometry(Art::part(K::Siege,skin,7),assaultRig(skin>=2,s));
                geometry(Art::part(K::Hauler,skin,7),fieldRelay(skin>=2,s));
            }
            geometry(Art::wetOre+s,offshoreOre(s!=0));
            geometry(Art::goldMine+s,goldWorks(s!=0));
            geometry(Art::apron+s,refineryApron(s!=0));
            for(int full:{0,1})geometry(Art::bunker+2*s+full,fieldBunker(s,full));
            for(int type=0;type<5;type++)geometry(Art::signal+2*type+s,signalProp(type,s));
            for(int full:{0,1})geometry(Art::pad+2*s+full,parkingPad(s,full!=0));
            for(int n=0;n<kinds;n++){
                K k=K(n);
                auto part=[&](int pose){
                    auto mesh=galeModel(k,s,pose);
                    if(mesh.vertices.empty())throw std::runtime_error(std::format("Missing Gale model {} pose {}",n,pose));
                    geometry(Art::part(k,s+2,pose),mesh);
                };
                part(0);
                if(infantry(k))for(int pose=1;pose<=3;pose++)part(pose);
                if(transport(k)||k==K::Hauler)part(4);
                if(Art::head(k))part(5);
            }
        }
        for(int s=-1;s<=1;s++){
            for(int v=0;v<3;v++)geometry(Art::house(v,s),civilianHouse(v,s));
            geometry(Art::relay+s+1,relayStation(s));
            for(int type=0;type<3;++type)geometry(Art::service+3*type+s+1,serviceBuilding(type,s));
            geometry(Art::radar+s+1,relayRadar(s));
        }
        for(int i=0;i<10;i++)for(int j=0;j<3;j++)geometry(Art::plant(Scenery(i),j),art::scenery(Scenery(i),j));
        Landscape l;
        geometry(Art::land,l.land);geometry(Art::sea,l.sea);geometry(Art::slab,l.slab);geometry(Art::studio,l.studio);
        scenery=std::move(l.scenery);
        Landscape large(true);
        geometry(Art::strait,large.land);wideScenery=std::move(large.scenery);
    }
    void upload(){
        std::sort(visible.begin(),visible.end(),[](auto& a,auto& b){return a.mesh<b.mesh;});
        batches.clear();data.clear();
        for(auto& v:visible){
            if(v.mesh<0||v.mesh>=Art::count||!objects[v.mesh].count)continue;
            if(batches.empty()||batches.back().index!=v.mesh)batches.push_back({v.mesh,UINT(data.size()),0});
            batches.back().count++;
            data.push_back({v.p.x,v.p.y,v.p.z,std::cos(v.yaw),v.scale.x,v.scale.y,v.scale.z,std::sin(v.yaw),float(v.mat),v.flash,v.bank,v.pitch});
        }
        writeInstances(stream,capacity,data);
    }
    template<class T>
    void writeInstances(ComPtr<ID3D11Buffer>& storage,UINT& count,const std::vector<T>& values){
        if(values.empty())return;
        if(values.size()>count){
            count=std::max(2048u,UINT(values.size()*2));
            D3D11_BUFFER_DESC b{};b.ByteWidth=count*sizeof(T);
            b.BindFlags=D3D11_BIND_VERTEX_BUFFER;b.CPUAccessFlags=D3D11_CPU_ACCESS_WRITE;b.Usage=D3D11_USAGE_DYNAMIC;
            storage.Reset();HR(device->CreateBuffer(&b,nullptr,&storage));
        }
        D3D11_MAPPED_SUBRESOURCE mapped{};
        HR(ctx->Map(storage.Get(),0,D3D11_MAP_WRITE_DISCARD,0,&mapped));
        std::memcpy(mapped.pData,values.data(),values.size()*sizeof(T));ctx->Unmap(storage.Get(),0);
    }
    void drawParticles(const Particles& fx){
        if(fx.items.empty())return;
        writeInstances(particleStream,particleCapacity,fx.items);
        const UINT stride=sizeof(Particles::Item),offset=0;
        ctx->IASetVertexBuffers(0,1,particleStream.GetAddressOf(),&stride,&offset);
        ctx->IASetInputLayout(particleLayout.Get());
        ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
        ctx->OMSetRenderTargets(1,target.GetAddressOf(),nullptr);
        ctx->OMSetBlendState(particleBlend.Get(),nullptr,0xffffffffu);
        ctx->VSSetShader(particleVS.Get(),nullptr,0);ctx->PSSetShader(particlePS.Get(),nullptr,0);
        ctx->DrawInstanced(4,UINT(fx.items.size()),0,0);
        ctx->OMSetBlendState(nullptr,nullptr,0xffffffffu);
        ctx->OMSetRenderTargets(0,nullptr,nullptr);
    }
    void pass(bool isShadow){
        for(auto& b:batches){
            if(isShadow&&(b.index==Art::sea||b.index==Art::land||b.index==Art::strait||b.index==Art::north||b.index==Art::slab||b.index==Art::studio))continue;
            auto& o=objects[b.index];ID3D11Buffer* buffers[]={o.buffer.Get(),stream.Get()};
            UINT sizes[]={sizeof(art::Vertex),sizeof(Stream)},off[]={0,0};
            ctx->IASetVertexBuffers(0,2,buffers,sizes,off);
            ctx->DrawInstanced(o.count,b.count,0,b.first);
        }
    }
    void draw(const View& v,float dpi,float time,bool mist,bool island,bool thumb=false,bool large=false,const Game* game=nullptr,float interpolation=0){
        auto& r=v.area;
        float w=r.w/v.zoom,h=r.h/v.zoom;
        XMVECTOR center=XMVectorSet(v.center.x,v.focus,v.center.z,1);
        XMVECTOR eyeDir=XMVectorSet(std::sin(v.yaw)*std::cos(v.elevation),std::sin(v.elevation),std::cos(v.yaw)*std::cos(v.elevation),0);
        XMVECTOR up=XMVectorSet(0,1,0,0);
        XMMATRIX vp=XMMatrixLookAtRH(XMVectorAdd(center,XMVectorScale(eyeDir,168)),center,up)
            *XMMatrixOrthographicRH(w,h,.1f,390);
        float mapSize=island?(large?bound(std::max(w,h)*1.55f,136.f,390.f):203.f):19.f;
        auto origin=large?XMVectorSet(v.center.x,0,v.center.z,1):XMVectorSet(0,0,0,1);
        XMMATRIX light=XMMatrixLookAtRH(XMVectorAdd(origin,XMVectorSet(-133,201,94,0)),origin,up)
            *XMMatrixOrthographicRH(mapSize,mapSize,1,545);
        Uniforms c{};XMStoreFloat4x4(&c.vp,vp);XMStoreFloat4x4(&c.sun,light);
        c.env={time,mist?1.f:0.f,game&&game->arena.north?2.f:large?1.f:0.f,thumb?0.f:1.f};XMStoreFloat4(&c.eye,eyeDir);
        c.battleView={r.x,r.y,2/r.w,-2/r.h};c.eye.w=dpi;
        if(game)battleLights(c,*game,v,interpolation);
        ctx->UpdateSubresource(uniforms.Get(),0,nullptr,&c,0,0);
        ctx->VSSetConstantBuffers(0,1,uniforms.GetAddressOf());ctx->PSSetConstantBuffers(0,1,uniforms.GetAddressOf());
        ctx->IASetInputLayout(layout.Get());ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        ctx->RSSetState(raster.Get());
        upload();
        if(!thumb){
            D3D11_VIEWPORT shadowView{0,0,2048,2048,0,1};ctx->RSSetViewports(1,&shadowView);
            ctx->OMSetRenderTargets(0,nullptr,shadow.Get());
            ctx->ClearDepthStencilView(shadow.Get(),D3D11_CLEAR_DEPTH,1,0);
            ctx->VSSetShader(depthVS.Get(),nullptr,0);ctx->PSSetShader(nullptr,nullptr,0);
            pass(true);
        }
        D3D11_VIEWPORT port{r.x*dpi,r.y*dpi,r.w*dpi,r.h*dpi,0,1};ctx->RSSetViewports(1,&port);
        ctx->OMSetRenderTargets(1,target.GetAddressOf(),depth.Get());
        ID3D11ShaderResourceView* maps[]={shadowRead.Get(),fogRead.Get(),shores[game&&game->arena.north?2:int(large)].Get()};
        ID3D11SamplerState* filters[]={shadowSample.Get(),fogSample.Get()};
        ctx->PSSetShaderResources(0,3,maps);ctx->PSSetSamplers(0,2,filters);
        ctx->VSSetShader(vs.Get(),nullptr,0);ctx->PSSetShader(ps.Get(),nullptr,0);
        pass(false);
        maps[0]=nullptr;maps[1]=maps[2]=nullptr;ctx->PSSetShaderResources(0,3,maps);
        ctx->OMSetRenderTargets(0,nullptr,nullptr);
    }
    void surface(int w,int h){
        target.Reset();depth.Reset();colorTex.Reset();depthTex.Reset();
        auto d=textureDesc(w,h,DXGI_FORMAT_B8G8R8A8_UNORM,D3D11_BIND_RENDER_TARGET,samples);
        HR(device->CreateTexture2D(&d,nullptr,&colorTex));
        HR(device->CreateRenderTargetView(colorTex.Get(),nullptr,&target));
        d.Format=DXGI_FORMAT_D24_UNORM_S8_UINT;d.BindFlags=D3D11_BIND_DEPTH_STENCIL;
        HR(device->CreateTexture2D(&d,nullptr,&depthTex));
        HR(device->CreateDepthStencilView(depthTex.Get(),nullptr,&depth));
    }
    void clear(float red,float green,float blue,float alpha){
        float bg[]={red,green,blue,alpha};
        ctx->ClearRenderTargetView(target.Get(),bg);ctx->ClearDepthStencilView(depth.Get(),D3D11_CLEAR_DEPTH,1,0);
    }
    void resolve(ID3D11Texture2D* out){
        if(samples==1)ctx->CopyResource(out,colorTex.Get());
        else ctx->ResolveSubresource(out,0,colorTex.Get(),0,DXGI_FORMAT_B8G8R8A8_UNORM);
    }
    std::vector<std::uint8_t> pixels(ID3D11Texture2D* src){
        D3D11_TEXTURE2D_DESC d{};src->GetDesc(&d);
        d.Usage=D3D11_USAGE_STAGING;d.BindFlags=d.MiscFlags=0;d.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
        ComPtr<ID3D11Texture2D> cpu;HR(device->CreateTexture2D(&d,nullptr,&cpu));ctx->CopyResource(cpu.Get(),src);
        std::vector<std::uint8_t> out(std::size_t(d.Width)*d.Height*4);
        D3D11_MAPPED_SUBRESOURCE map{};HR(ctx->Map(cpu.Get(),0,D3D11_MAP_READ,0,&map));
        for(UINT j=0;j<d.Height;j++)std::memcpy(out.data()+std::size_t(j)*d.Width*4,static_cast<const std::uint8_t*>(map.pData)+j*map.RowPitch,d.Width*4);
        ctx->Unmap(cpu.Get(),0);return out;
    }
    void makeAtlas(){
        constexpr int sw=thumbWidth*7,sh=thumbHeight*thumbRows;
        surface(sw,sh);clear(0,0,0,0);
        constexpr float fit[]={2.58f,2.77f,3.17f,4.13f,4.66f,3.96f,5.37f,9.79f,6.57f,7.11f,5.76f,8.42f,5.06f,6.34f,
            4.16f,4.13f,5.21f,6.37f,4.95f,4.35f,4.97f,5.31f,4.72f,9.39f,8.92f,5.55f,5.96f,6.15f,
            2.75f,4.21f,5.96f,5.23f,5.4f,8.39f,5.36f,6.29f,7.34f,8.55f,10.2f,8.82f,
            2.64f,2.64f,3.1f,2.65f,2.75f,2.89f,3.44f,3.48f,6.62f,8.35f,7.08f};
        static_assert(std::size(fit)==kinds);
        for(int s=0;s<Art::liveries;s++)for(int i=0;i<kinds;i++){
            K k=K(i);int n=s*kinds+i;
            visible.clear();float yaw=building(k)?.39f:-.65f;
            visible.push_back({Art::part(k,s,k==K::Hauler?4:0),{},yaw});
            if(Art::head(k))visible.push_back({Art::part(k,s,5),{},yaw});
            Rect r{float(n%7*thumbWidth),float(n/7*thumbHeight),float(thumbWidth),float(thumbHeight)};
            draw({r,{},thumbHeight/fit[i],.55f,0,rule(k).height*.47f},1,0,false,false,true);
        }
        auto d=textureDesc(sw,sh,DXGI_FORMAT_B8G8R8A8_UNORM,0);
        ComPtr<ID3D11Texture2D> thumb;HR(device->CreateTexture2D(&d,nullptr,&thumb));resolve(thumb.Get());
        atlasData=pixels(thumb.Get());
    }
    void size(int w,int h){
        if((w==width&&h==height)||!w||!h)return;
        width=w;height=h;ctx->OMSetRenderTargets(0,nullptr,nullptr);
        lights.clear();pen.Reset();atlas.Reset();ui.Reset();buffer.Reset();
        HR(swap->ResizeBuffers(0,w,h,DXGI_FORMAT_UNKNOWN,0));
        HR(swap->GetBuffer(0,IID_PPV_ARGS(&buffer)));
        surface(w,h);
        ComPtr<IDXGISurface> surf;HR(buffer.As(&surf));
        auto props=D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_DEFAULT,
              D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_IGNORE),96,96);
        HR(d2->CreateDxgiSurfaceRenderTarget(surf.Get(),&props,&ui));
        HR(ui->CreateSolidColorBrush(color(0xffffff),&pen));
        auto bitmap=D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED));
        HR(ui->CreateBitmap(D2D1::SizeU(thumbWidth*7,thumbHeight*thumbRows),atlasData.data(),thumbWidth*7*4,&bitmap,&atlas));
    }
    ID2D1Brush* brush(RGB c,float a){
        pen->SetColor(color(c,bound(a,0.f,1.f)));return pen.Get();
    }
};
void Renderer::prepareCampaign(){
    if(impl->objects[Art::drum].count)return;
    for(int i=0;i<3;i++)for(int side=-1;side<2;side++)
        impl->geometry(Art::port+3*i+side+1,art::missionHouse(i,side));
    for(int side=0;side<2;side++)impl->geometry(Art::courier+side,art::courier(side));
    for(int i=0;i<3;++i)impl->geometry(Art::standard+i,art::portStandard(i));
    impl->geometry(Art::propeller,art::propeller());
    impl->geometry(Art::drum,art::fuelDrum());
}
Renderer::Renderer(void* h,int w,int heightPx):impl(std::make_unique<Impl>(static_cast<HWND>(h))){resize(w,heightPx);}
Renderer::~Renderer()=default;
void Renderer::resize(int w,int h){
    if(w<=0||h<=0)return;
    impl->size(w,h);scale=std::min(w/1210.f,h/900.f);width=w/scale;height=h/scale;
}
const std::wstring& Renderer::gpu()const{return impl->adapterName;}
void Renderer::scene(const View& v,const Game* game,std::span<const Instance> list,float time,bool island,float interpolation,const Particles* particles){
    auto& s=*impl;
    bool fog=game&&game->mist;
    if(fog&&(s.lastGame!=game||s.lastFog!=game->fogRevision)){
        auto& pixels=s.fogPixels;
        for(int i=0;i<World::cells;i++){
            int acc=0,weights=0;
            for(int z=-1;z<=1;z++)for(int x=-1;x<=1;x++){
                int j=i+x+z*World::width;
                if(j<0||j>=World::cells)continue;
                int weight=(x==0?2:1)*(z==0?2:1);
                acc+=(game->fog[j]==2?255:game->fog[j]==1?102:0)*weight;weights+=weight;
            }
            pixels[i]=static_cast<unsigned char>(acc/weights);
        }
        s.ctx->UpdateSubresource(s.fogTex.Get(),0,nullptr,pixels.data(),World::width,0);
        s.lastFog=game->fogRevision;s.lastGame=game;
    }else if(!fog){s.lastGame=nullptr;s.lastFog=-1;}
    s.clear(.048f,.088f,.126f,1);
    s.visible.clear();
    bool large=game&&game->arena.large;
    bool north=game&&game->arena.north;
    if(island){
        if(north&&!s.shores[2]){
            const auto& map=northTheater();
            Landscape coast(map);
            s.geometry(Art::north,coast.land);
            if(!coast.docks.vertices.empty())s.geometry(Art::docks,coast.docks);
            s.northScenery=std::move(coast.scenery);
            s.uploadCoast(map,2);
        }
        if(north&&s.objects[Art::docks].count)s.visible.push_back({Art::docks,{}});
        s.visible.push_back({north?Art::north:large?Art::strait:Art::land,{},0,{1,1,1},Mat::Ground});
        s.visible.push_back({Art::sea,{},0,{1,1,1},Mat::Sea});
        for(auto& obj:(north?s.northScenery:large?s.wideScenery:s.scenery)){
            if(!game&&close({obj.p.x,obj.p.z},{48,-8},8.1f))continue;
            XY p=v.project({obj.p.x,obj.p.z});
            if(v.area.inset(-7.5f*v.zoom).contains(p))s.visible.push_back(obj);
        }
    }
    s.visible.insert(s.visible.end(),list.begin(),list.end());
    s.draw(v,scale,time,fog,island,false,large,game,interpolation);
    if(particles)s.drawParticles(*particles);
    s.resolve(s.buffer.Get());
}
void Renderer::beginUI(){
    auto* t=impl->ui.Get();
    t->BeginDraw();t->SetTransform(D2D1::Matrix3x2F::Scale(scale,scale));
    t->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
}
void Renderer::endUI(){HR(impl->ui->EndDraw());}
void Renderer::present(bool vsync){HR(impl->swap->Present(vsync?1:0,0));}
void Renderer::waitForGPU(){
    auto& s=*impl;
    D3D11_QUERY_DESC desc{D3D11_QUERY_EVENT,0};
    ComPtr<ID3D11Query> q;HR(s.device->CreateQuery(&desc,&q));
    s.ctx->End(q.Get());s.ctx->Flush();
    ULONGLONG limit=GetTickCount64()+15000;
    HRESULT hr;
    while((hr=s.ctx->GetData(q.Get(),nullptr,0,D3D11_ASYNC_GETDATA_DONOTFLUSH))==S_FALSE){
        if(GetTickCount64()>limit)throw std::runtime_error("GPU fence timeout");
        SwitchToThread();
    }
    HR(hr);
}
std::vector<std::uint8_t> Renderer::readFrame(){return impl->pixels(impl->buffer.Get());}
void Renderer::capture(const std::filesystem::path& path){
    auto& s=*impl;
    auto pixels=readFrame();
    for(std::size_t i=3;i<pixels.size();i+=4)pixels[i]=255;
    ComPtr<IWICImagingFactory> wic;HR(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&wic)));
    ComPtr<IWICStream> stream;HR(wic->CreateStream(&stream));HR(stream->InitializeFromFilename(path.c_str(),GENERIC_WRITE));
    ComPtr<IWICBitmapEncoder> encoder;HR(wic->CreateEncoder(GUID_ContainerFormatPng,nullptr,&encoder));
    HR(encoder->Initialize(stream.Get(),WICBitmapEncoderNoCache));
    ComPtr<IWICBitmapFrameEncode> frame;HR(encoder->CreateNewFrame(&frame,nullptr));
    HR(frame->Initialize(nullptr));HR(frame->SetSize(s.width,s.height));
    auto fmt=GUID_WICPixelFormat32bppBGRA;HR(frame->SetPixelFormat(&fmt));
    HR(frame->WritePixels(s.height,s.width*4,UINT(pixels.size()),pixels.data()));
    HR(frame->Commit());HR(encoder->Commit());
}
void Renderer::fill(Rect r,RGB c,float a,float radius){
    if(r.w<=0||r.h<=0||a<=0)return;
    auto* pen=impl->brush(c,a);
    if(radius<=0)impl->ui->FillRectangle(bounds(r),pen);
    else impl->ui->FillRoundedRectangle(D2D1::RoundedRect(bounds(r),radius,radius),pen);
}
void Renderer::gradient(Rect r,RGB c,RGB d,float a,float b,bool horizontal){
    D2D1_GRADIENT_STOP stops[]={{0,color(c,a)},{1,color(d,b)}};
    ComPtr<ID2D1GradientStopCollection> palette;
    HR(impl->ui->CreateGradientStopCollection(stops,2,&palette));
    auto prop=D2D1::LinearGradientBrushProperties({r.x,r.y},horizontal?pt({r.right(),r.y}):pt({r.x,r.bottom()}));
    ComPtr<ID2D1LinearGradientBrush> brush;HR(impl->ui->CreateLinearGradientBrush(prop,palette.Get(),&brush));
    impl->ui->FillRectangle(bounds(r),brush.Get());
}
void Renderer::stroke(Rect r,RGB c,float thick,float alpha,float radius){
    if(r.w<=0||r.h<=0||alpha<=0)return;
    auto* pen=impl->brush(c,alpha);
    if(radius<=0)impl->ui->DrawRectangle(bounds(r),pen,thick);
    else impl->ui->DrawRoundedRectangle(D2D1::RoundedRect(bounds(r),radius,radius),pen,thick);
}
void Renderer::line(XY a,XY b,RGB c,float thick,float alpha){impl->ui->DrawLine(pt(a),pt(b),impl->brush(c,alpha),thick);}
void Renderer::circle(XY center,float rx,float ry,RGB c,float thick,float alpha){
    if(rx<=0||ry<=0)return;
    auto shape=D2D1::Ellipse(pt(center),rx,ry);auto* pen=impl->brush(c,alpha);
    if(thick>0)impl->ui->DrawEllipse(shape,pen,thick);else impl->ui->FillEllipse(shape,pen);
}
void Renderer::glow(XY p,float rx,float ry,RGB c,float a){
    if(a<.003f||rx<=0||ry<=0||p.x+rx<0||p.x-rx>width||p.y+ry<0||p.y-ry>height)return;
    auto& spot=impl->lights[c];
    if(!spot){
        D2D1_GRADIENT_STOP stops[]={{0,color(c)},{.17f,color(c,.79f)},{.43f,color(c,.34f)},
                                    {.76f,color(c,.067f)},{1,color(c,0)}};
        ComPtr<ID2D1GradientStopCollection> palette;
        HR(impl->ui->CreateGradientStopCollection(stops,UINT32(std::size(stops)),&palette));
        auto spec=D2D1::RadialGradientBrushProperties(pt(p),{0,0},rx,ry);
        HR(impl->ui->CreateRadialGradientBrush(spec,palette.Get(),&spot));
    }
    spot->SetCenter(pt(p));spot->SetRadiusX(rx);spot->SetRadiusY(ry);
    spot->SetOpacity(std::min(1.f,a));
    impl->ui->FillEllipse(D2D1::Ellipse(pt(p),rx,ry),spot.Get());
}
void Renderer::triangle(XY a,XY b,XY c,RGB k,float alpha){
    ComPtr<ID2D1PathGeometry> geom;HR(impl->d2->CreatePathGeometry(&geom));
    ComPtr<ID2D1GeometrySink> sink;HR(geom->Open(&sink));
    sink->BeginFigure(pt(a),D2D1_FIGURE_BEGIN_FILLED);
    sink->AddLine(pt(b));sink->AddLine(pt(c));sink->EndFigure(D2D1_FIGURE_END_CLOSED);
    HR(sink->Close());impl->ui->FillGeometry(geom.Get(),impl->brush(k,alpha));
}
void Renderer::text(std::wstring_view str,Rect r,float size,RGB c,bool bold,Align align,float alpha,bool wrap){
    if(str.empty()||r.w<=0||r.h<=0)return;
    auto key=std::make_tuple(int(size*10+.5f),bold,int(align),wrap);
    auto& font=impl->fonts[key];
    if(!font){
        HR(impl->write->CreateTextFormat(L"Microsoft YaHei UI",nullptr,
            bold?DWRITE_FONT_WEIGHT_BOLD:DWRITE_FONT_WEIGHT_REGULAR,
            DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,size,L"zh-cn",&font));
        font->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        font->SetTextAlignment(align==Align::Left?DWRITE_TEXT_ALIGNMENT_LEADING:align==Align::Right?DWRITE_TEXT_ALIGNMENT_TRAILING:DWRITE_TEXT_ALIGNMENT_CENTER);
        font->SetWordWrapping(wrap?DWRITE_WORD_WRAPPING_WRAP:DWRITE_WORD_WRAPPING_NO_WRAP);
    }
    impl->ui->DrawText(str.data(),UINT32(str.size()),font.Get(),bounds(r),impl->brush(c,alpha),D2D1_DRAW_TEXT_OPTIONS_CLIP);
}
void Renderer::portrait(K k,int side,Rect r,float opacity){
    if(civic(k)||k==K::None||side<0||side>=Art::liveries)return;
    int index=side*kinds+ix(k);
    float factor=std::min(r.w/thumbWidth,r.h/thumbHeight);
    float w=thumbWidth*factor,h=thumbHeight*factor;
    auto dest=bounds({r.center().x-w*.5f,r.center().y-h*.5f,w,h});
    auto src=bounds({float((index%7)*thumbWidth),float((index/7)*thumbHeight),float(thumbWidth),float(thumbHeight)});
    impl->ui->DrawBitmap(impl->atlas.Get(),dest,opacity,D2D1_BITMAP_INTERPOLATION_MODE_LINEAR,src);
}
}
