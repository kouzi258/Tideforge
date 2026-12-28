#pragma once
namespace forge {
static constexpr char shaderCode[]=R"HLSL(
struct BattleLight { float4 source; float4 energy; };
cbuffer Camera:register(b0) {
    row_major float4x4 vp;
    row_major float4x4 sunVP;
    float4 env;
    float4 eye;
    BattleLight points[8];
    float4 burns[12];
    uint4 used;
    float4 battleView; // logical viewport origin and reciprocal half extent
}
Texture2D<float> shadowTex:register(t0);
Texture2D<float> intel:register(t1);
Texture2D<float2> terrain:register(t2);
SamplerComparisonState shadowSampler:register(s0);
SamplerState linearClamp:register(s1);

struct In {
    float3 p:POSITION; float3 n:NORMAL; uint col:COLOR;
    float4 offset:INSTANCE0; float4 stretch:INSTANCE1; float4 extra:INSTANCE2;
};
struct Out {
    float4 pos:SV_Position;
    float3 world:TEXCOORD0;
    float3 n:TEXCOORD1;
    float3 base:TEXCOORD2;
    nointerpolation float2 data:TEXCOORD3;
    float4 shadow:TEXCOORD4;
};
float3 bankAircraft(float3 p,float2 angles) {
    if(any(angles!=0)){
        float sn=sin(angles.x),cs=cos(angles.x);
        p.yz=float2(p.y*cs-p.z*sn,p.y*sn+p.z*cs);
        sn=sin(angles.y);cs=cos(angles.y);
        p.xy=float2(p.x*cs-p.y*sn,p.x*sn+p.y*cs);
    }
    return p;
}
float3 rotateY(float3 p,float c,float s){
    return float3(p.x*c+p.z*s,p.y,p.z*c-p.x*s);
}
Out vs(In v){
    Out o;
    float3 p=rotateY(bankAircraft(v.p*v.stretch.xyz,v.extra.zw),v.offset.w,v.stretch.w)+v.offset.xyz;
    o.world=p;
    o.shadow=mul(float4(p,1),sunVP);
    o.pos=mul(float4(p,1),vp);
    o.n=normalize(rotateY(bankAircraft(v.n/max(v.stretch.xyz,.001),v.extra.zw),v.offset.w,v.stretch.w));
    o.base=float3((v.col>>16)&255,(v.col>>8)&255,v.col&255)/255.0;
    // Repaint the coloured armour and insignia, keeping the shadows,
    // windows and access hatches of the original models.
    if(v.extra.x>=9) {
        float3 c=o.base;
        float y=dot(c,float3(.28,.55,.17));
        float blue=smoothstep(.045,.24,c.b-c.r);
        float red=smoothstep(.12,.48,c.r-c.b);
        if(v.extra.x==9){
            float paint=max(blue,smoothstep(.29,.65,y)*.83)*(1-red);
            o.base=lerp(c,float3(.96,.98,1)*min(.99,.56+.69*y),paint);
        }else if(v.extra.x==10) o.base=lerp(c,float3(.07,.94,.61)*(.45+.91*y),blue);
        else o.base=lerp(c,float3(1,.58,.09)*(.61+.86*y),red);
    }
    o.data=v.extra.xy;
    return o;
}
float4 depthVS(In v):SV_Position {
    if(v.extra.x==8)return float4(0,0,-1,1); // an observation casts no shadow
    float3 p=rotateY(bankAircraft(v.p*v.stretch.xyz,v.extra.zw),v.offset.w,v.stretch.w)+v.offset.xyz;
    return mul(float4(p,1),sunVP);
}
float hash21(float2 v){
    float3 p=frac(float3(v.xyx)*float3(.1031,.11369,.13787));
    p+=dot(p,p.yzx+19.19);return frac((p.x+p.y)*p.z);
}
float noise(float2 v){
    float2 i=floor(v),f=frac(v); f=f*f*(3-2*f);
    return lerp(lerp(hash21(i),hash21(i+float2(1,0)),f.x),
        lerp(hash21(i+float2(0,1)),hash21(i+float2(1,1)),f.x),f.y);
}
float2 shoreline(float2 p) {
    uint columns,rows;
    terrain.GetDimensions(columns,rows);
    return terrain.SampleLevel(linearClamp,p/float2(columns,rows)+.5,0);
}
float sunlight(float4 lookup,float facing){
    if(env.w<.5)return 1;
    float3 uv=lookup.xyz/lookup.w;uv.xy=uv.xy*float2(.5,-.5)+.5;
    if(any(abs(uv.xy-.5)>.498))return 1;
    float result=0;
    [unroll]for(int i=0;i<4;i++){
        float2 off=float2((i&1)-.5,(i>>1)-.5)*.00054;
        result+=shadowTex.SampleCmpLevelZero(shadowSampler,uv.xy+off,uv.z-.00034-.00035*(1-facing));
    }
    return result*.25;
}
// Concrete port apron, truck lanes and an unsealed road between the two
// inland bases. Paint runs in world space, so terrain and road never z-fight.
float3 northernRoad(float2 p,float3 ground,float dust,float grit){
    bool north=p.y<-92;
    bool base=north||p.y<4||p.y>60;
    float2 c=north?float2(0,-134):p.y<4?float2(-5,-26):float2(-5,96);
    float2 q=p-c;
    float2 extent=north?float2(24,19):float2(30,27);
    float2 apron=abs(q)-extent;
    float pad=1-smoothstep(-1.5,1.5,max(apron.x,apron.y)+(dust-.5)*3.2);
    float2 grid=abs(frac((p+.23)*.32)-.5);
    float seam=step(.486,max(grid.x,grid.y));
    float value=(.82+.28*dust+.041*hash21(floor((p+.23)*.32))-.14*seam);
    float3 concrete=float3(.54,.53,.48)*value;
    if(base)ground=lerp(ground,concrete,pad*.79);
    float along=p.y;
    float d;
    float crossRoad=100;
    float mainLine=abs(p.x+5-2.7*sin(.092*(p.y-7)));
    if(north){
        d=min(abs(p.x+1.8),min(abs(p.x+22.7),abs(p.x-11.6)));
        d=max(d,abs(p.y+134)-22);
        crossRoad=max(abs(p.x)-24,min(abs(p.y+131),min(abs(p.y+143),abs(p.y+118))));
    }else if(base){
        float delta=p.y<4?abs(p.y+34):abs(p.y-97);
        d=max(abs(abs(p.x+5)-7),delta-(p.y<4?37:39));
        crossRoad=max(abs(p.x+5)-34,min(abs(delta-12),delta));
        if(p.y>0&&p.y<79)d=min(d,mainLine);
    }else d=mainLine;
    if(crossRoad<d){d=crossRoad;along=p.x;}
    float margin=(dust-.5)*.34;
    float width=base?1.72:2.75;
    float3 tar=base?float3(.273,.29,.285):float3(.56,.41,.268);
    tar*=.88+.19*dust+.075*grit;
    float tracks=smoothstep(.04,.23,abs(d-width*.52));
    tar*=.91+.09*tracks;
    float paint=1-smoothstep(.025,.11,abs(d-width+.21));
    float dash=(1-smoothstep(.026,.088,d))*step(.44,frac(along*.45));
    if(base)tar=lerp(tar,lerp(float3(.93,.74,.37),float3(.88,.875,.78),paint),
                        max(dash,paint)*(.43+.4*grit));
    float edge=1-smoothstep(width-.07,width+(base?.25:1.2),d+margin);
    ground=lerp(ground,tar,edge*(base?.94:.73));
    return ground;
}
float3 sand(float2 p,float h){
    float dust=noise(p*.21)*.54+noise(p*.52)*.29+noise(p*1.62)*.17;
    float patches=noise(p*.11+17.5)*.84+dust*.25;
    float grain=hash21(floor(p*8));
    float3 warm=lerp(float3(.745,.563,.351),float3(.99,.887,.664),dust);
    float3 turf=lerp(float3(.51,.56,.336),float3(.78,.772,.466),dust);
    float2 bank=shoreline(p);
    float edge=bank.x;
    float3 land=lerp(warm,turf,smoothstep(.5,.76,patches)*smoothstep(1,6,edge));
    land=lerp(float3(.98,.84,.59),land,smoothstep(.2,3.8,edge+dust*1.4));
    land=lerp(land,float3(.59,.50,.384),saturate(-h*3.5));
    float coast=1-smoothstep(.6,3.1,edge);
    float3 rock=lerp(float3(.31,.31,.30),float3(.60,.55,.48),dust);
    land=lerp(land,lerp(rock,float3(1,.865,.595)*(.94+dust*.12),bank.y),coast);
    float fleck=noise(p*3.6);
    land+=(grain-.52)*.048+smoothstep(.8,.92,fleck)*.069-smoothstep(.81,.88,1-fleck)*.105;
    if(env.z>1.5&&edge>.3)
        land=lerp(land,northernRoad(p,land,dust,grain),smoothstep(.3,3.7,edge));
    return land;
}
float3 ocean(float2 p){
    float t=env.x;
    float wind=noise(p*.37+float2(t*.15,-t*.27));
    float ripple=noise(p*float2(.59,2.12)+float2(t*.33,t*.71));
    float coast=shoreline(p).x+wind*.57-.38;
    float shallow=saturate((coast+6)/6);
    float3 water=lerp(float3(.037,.205,.304),float3(.057,.473,.559),saturate((coast+16)*.067));
    water=lerp(water,float3(.212,.788,.733),shallow*shallow);
    water+=(wind-.4)*.057+(ripple-.45)*.085;
    float ridge=abs(frac(.42*coast-.275*t+wind*.22)-.5);
    float foam=(1-smoothstep(.01,.067,ridge))*smoothstep(-4.5,-1,coast);
    float rim=smoothstep(-.48,.26,coast+.16*sin(2*t+wind*8));
    water=lerp(water,float3(.849,1,.965),saturate(foam*.58+rim*.88+ripple*.026));
    water+=smoothstep(.858,.975,ripple)*.26;
    return water;
}
float4 ps(Out i):SV_Target{
    float2 p=i.world.xz;int mat=(int)round(i.data.x);
    float3 n=normalize(i.n); float3 base=i.base;
    float3 sun=normalize(float3(-.61,.92,.43));float direct=saturate(dot(n,sun));
    float vis=sunlight(i.shadow,direct);
    float3 col;
    if(mat==8){
        // Screen-door transparency keeps the terrain readable without a
        // depth-sorted pass. No dynamic flashes, hit or animation state.
        uint2 pxy=uint2(i.pos.xy);
        if(((pxy.x+pxy.y*3u)&3u)==0u)discard;
        float edge=pow(1-saturate(dot(n,eye.xyz)),2);
        float shade=.11+.55*dot(base,float3(.32,.55,.13))+.18*direct+.11*n.y;
        float stripe=step(.84,frac(i.world.y*3.8));
        return float4(lerp(float3(.135,.215,.28),float3(.90,.63,.52),
                     saturate(shade+.29*edge+.12*stripe)),1);
    }
    if(mat==2)col=ocean(p)*(.84+.16*vis);
    else if(mat==1){
        col=sand(p,i.world.y);
        col*=lerp(float3(.56,.634,.72),float3(1.04,1.018,1.01),vis)*(.86+.14*saturate(n.y));
    }else if(mat==3){
        float2 edge=abs(frac(p*.63)-.5);
        col=lerp(float3(.398,.412,.392),float3(.63,.641,.605),noise(floor(p*.63)));
        col*=step(max(edge.x,edge.y),.486)*.18+.82;
        col*=.61+.39*vis;
    }else{
        float hemi=.5+.5*n.y;
        float3 fill=lerp(float3(.53,.46,.41),float3(.734,.799,.889),hemi);
        float3 sunTint=float3(.5,.462,.399)*direct*vis;
        float rim=pow(1-saturate(dot(n,eye.xyz)),3);
        float spec=pow(saturate(dot(normalize(sun+eye.xyz),n)),24);
        col=base*(fill+sunTint)+rim*float3(.031,.044,.062)+.16*spec*vis;
        col+=saturate(base.b*base.g*2-1.03)*.13;
        if(mat==4||mat==5){
            col=lerp(col,mat==4?float3(.08,1,.62):float3(1,.24,.125),.62);
            col*=.85+.15*step(.5,frac(i.world.y*5+env.x*.71));
        }
        if(mat==6)col=base*1.27;
        if(mat==7)col=lerp(col,ocean(p)+float3(.026,.082,.094),.48);
        col=lerp(col,float3(1,.935,.77),saturate(i.data.y));
    }
    if(mat==1 && used.y){
        float scar=0;
        [loop] for(uint j=0;j<used.y;j++){
            float2 d=p-burns[j].xy;
            float r2=dot(d,d)*burns[j].z;
            scar=max(scar,saturate(1-r2)*burns[j].w);
        }
        if(scar>0){
            float soot=saturate((scar-.13)*1.6+noise(p*3.59)*.47-.18);
            col*=lerp(1.0.xxx,float3(.29,.23,.21),soot);
        }
    }
    float3 reflected=0;
    [loop] for(uint j=0;j<used.x;j++){
        float3 d=points[j].source.xyz-i.world;
        float k=saturate(1-dot(d,d)*points[j].source.w);
        float face=.41+.59*saturate(dot(n,d)*.66);
        reflected+=points[j].energy.xyz*(k*k*face);
    }
    // Compress coincident flashes. Unit silhouettes and team paint survive a barrage.
    col+=reflected/(.83+reflected)*(.52+.42*col);
    if(env.y>.5){
        uint columns,rows;
        intel.GetDimensions(columns,rows);
        float2 uv=p/float2(columns,rows)+.5;
        float f=intel.Sample(linearClamp,uv);
        float3 shadow=lerp(float3(.064,.111,.161),float3(.11,.199,.249),smoothstep(.0,.45,f));
        float L=dot(col,float3(.26,.64,.10));
        col=lerp(shadow+col*.182+L*.119,col,smoothstep(.31,.98,f));
    }
    return float4(saturate(col),1);
}

// One instance per streak, ellipse, radial light or triangular flash.
// The order in the buffer is the blend order, including translucent smoke.
struct FxVertex {
    float4 pos:SV_Position;
    float2 offset:TEXCOORD0;
    nointerpolation float3 ellipse:TEXCOORD1;
    nointerpolation float4 tint:COLOR;
    nointerpolation uint form:TEXCOORD2;
    nointerpolation float3 basis:TEXCOORD3;
};
FxVertex fxVS(float4 ab:PARTICLE0,float4 data:PARTICLE1,uint2 style:PARTICLE2,uint id:SV_VertexID){
    FxVertex o=(FxVertex)0;
    float2 p;
    float2 corner=float2(id&1,id>>1);
    o.form=style.y;
    o.tint=float4(float3((style.x>>16)&255,(style.x>>8)&255,style.x&255)/255.0,saturate(data.w));
    if(o.form==0){
        float2 delta=ab.zw-ab.xy;
        float2 normal=float2(-delta.y,delta.x)*rsqrt(max(dot(delta,delta),1e-12));
        p=lerp(ab.xy,ab.zw,corner.x)+normal*((corner.y-.5)*data.z);
    }else if(o.form==3){
        p=id==0?ab.xy:(id==1?ab.zw:data.xy);
    }else if(o.form==4){
        o.ellipse=float3(ab.w,data.x,data.z);
        o.basis=float3(cos(data.y),sin(data.y),ab.z*eye.w);
        o.offset=corner*2-1;
        p=ab.xy+o.offset*ab.z;
    }else{
        float2 radius=max(ab.zw,.0001);
        // eye.w carries physical pixels per logical pixel.
        float pad=o.form==1?(.5*data.z+1/eye.w):0;
        o.offset=(corner*2-1)*(radius+pad);
        o.ellipse=float3(1/radius,.5*data.z);
        p=ab.xy+o.offset;
    }
    o.pos=float4((p-battleView.xy)*battleView.zw+float2(-1,1),0,1);
    return o;
}
// Intersect the orthographic viewing ray with the upper half of a sphere
// scaled in height. Inverse camera rotation keeps the hexagons fixed in
// world space while the player pans, rotates, or tilts the camera.
float4 shieldSurface(FxVertex f){
    float height=f.ellipse.x,sy=f.ellipse.y,age=f.ellipse.z;
    float cy=height*sqrt(saturate(1-sy*sy));
    float inv=rsqrt(max(1e-5,sy*sy+cy*cy));
    float2 uv=float2(f.offset.x,f.offset.y*inv);
    float depth=1-dot(uv,uv);
    float front=sqrt(saturate(depth));
    float y=(sy*front-cy*uv.y)*inv;
    if(depth<=0||y<0)return 0;
    float z=(sy*uv.y+cy*front)*inv;
    float2 world=float2(f.basis.x*uv.x+f.basis.y*z,f.basis.x*z-f.basis.y*uv.x);
    // An equal-area projection has no seam at the crown.
    float2 cell=world*sqrt(2/(1+y))*5.9;
    float2 pitch=float2(1,1.7320508);
    float2 a=(frac(cell/pitch)-.5)*pitch;
    float2 b=(frac(cell/pitch+.5)-.5)*pitch;
    float2 q=dot(a,a)<dot(b,b)?a:b;
    float side=max(abs(q.x),dot(abs(q),float2(.5,.8660254)));
    float pixel=1/max(f.basis.z,1);
    float width=clamp(5*pixel,.012,.1);
    float seam=smoothstep(.485-width,.488,side)*smoothstep(35,112,f.basis.z)*smoothstep(0,.25,front);
    float fresnel=(1-front)*(1-front);
    float crest=smoothstep(.76,1,cos(11*y-age*3.3));
    float rim=1-smoothstep(1.3*pixel,6.5*pixel,depth);
    float light=saturate(.36*crest+.74*fresnel+rim+seam*.27);
    float3 tone=lerp(f.tint.rgb*.61,f.tint.rgb,light);
    tone=lerp(tone,float3(.92,1,1),.7*rim+.25*seam*crest);
    float opacity=.078+.38*fresnel+.041*crest+seam*(.155+.24*crest)+.48*rim;
    return float4(tone,saturate(opacity)*f.tint.a*saturate(depth/pixel));
}
float4 fxPS(FxVertex f):SV_Target{
    [branch] if(f.form==4)return shieldSurface(f);
    float4 result=f.tint;
    if(f.form==1||f.form==2){
        float2 uv=f.offset*f.ellipse.xy;
        float d=length(uv);
        if(f.form==2){
            // Continuous falloff, with a small central core and a soft fringe.
            float a=lerp(1,.79,saturate(d/.17));
            a=lerp(a,.34,saturate((d-.17)/.26));
            a=lerp(a,.067,saturate((d-.43)/.33));
            result.a*=a*saturate((1-d)/.24);
        }else{
            // Convert the implicit ellipse to pixel distance at the edge.
            float grad=max(length(uv*f.ellipse.xy),1e-6);
            float distance=d>.0001?(d-1)*d/grad:-1/max(f.ellipse.x,f.ellipse.y);
            float inside=f.ellipse.z>0?f.ellipse.z-abs(distance):-distance;
            result.a*=saturate(.5+inside*eye.w);
        }
    }
    return result;
}
)HLSL";
}
