#include "turn_warp.h"
#include "dxgi_views.h"
#include <d3dcompiler.h>
#include <algorithm>
#include <climits>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>
#include <vector>

namespace framevr {
using Microsoft::WRL::ComPtr;
namespace {
// The pictures turned or moved land between texels nearly always. Read
// bilinear, a half-texel step averages two, and fine detail and text lost
// contrast every other frame in each eye: softer than Both eyes (the owner,
// 2026-10-23). Catmull-Rom (TurnWarp::sharp) keeps more of it: five bilinear
// taps (the four corner ones left out), kept within the four nearest texels,
// so no ring or halo past them. On a texel's centre it is that texel.
#define TURN_SHARP R"(
float4 Sharp(Texture2D<float4> t,SamplerState s,float2 uv) {
    float w,h;t.GetDimensions(w,h);
    const float2 size=float2(w,h),at=uv*size,first=floor(at-.5)+.5,f=at-first;
    const float2 w0=f*(-.5+f*(1-.5*f)),w1=1+f*f*(-2.5+1.5*f),w2=f*(.5+f*(2-1.5*f)),w3=f*f*(-.5+.5*f);
    const float2 w12=w1+w2,mid=(first+w2/w12)/size,lo=(first-1)/size,hi=(first+2)/size;
    const float4 c=(t.SampleLevel(s,float2(mid.x,lo.y),0)*(w12.x*w0.y)+t.SampleLevel(s,float2(lo.x,mid.y),0)*(w0.x*w12.y)
                   +t.SampleLevel(s,mid,0)*(w12.x*w12.y)+t.SampleLevel(s,float2(hi.x,mid.y),0)*(w3.x*w12.y)
                   +t.SampleLevel(s,float2(mid.x,hi.y),0)*(w12.x*w3.y))
                  /(w12.x*w0.y+w0.x*w12.y+w12.x*w12.y+w3.x*w12.y+w12.x*w3.y);
    const int2 last=int2(size)-1,a=clamp(int2(first-.5),0,last),b=clamp(int2(first+.5),0,last);
    const float4 p=t.Load(int3(a,0)),q=t.Load(int3(b.x,a.y,0)),r=t.Load(int3(a.x,b.y,0)),u=t.Load(int3(b,0));
    return clamp(c,min(min(p,q),min(r,u)),max(max(p,q),max(r,u)));
}
)"
constexpr char Shader[]=R"(
Texture2D<float4> drawn : register(t0);
SamplerState edge : register(s0);
// TurnHomography's rows: this frame's image coordinates to the drawn image's;
// filter.x: 1 Catmull-Rom (Sharp), 0 bilinear; filter.y: 1 lift the layer's
// backdrop out (Interface's backdrop). PS alone: row0.w, row1.w, filter.z, filter.w
// the left, top, right and bottom of the picture's drawn area (TurnDrawnAreas), row2.w how round its corners are
cbuffer Turn : register(b0) {float4 row0;float4 row1;float4 row2;float4 filter;float4 lens;float4 cut;};
)" TURN_SHARP R"(
float4 Read(float2 uv){return filter.x>0?Sharp(drawn,edge,uv):drawn.SampleLevel(edge,uv,0);}
struct Pixel {float4 position:SV_Position;float2 uv:TEXCOORD0;};
Pixel VS(uint id:SV_VertexID) {
    Pixel p;p.uv=float2(id==1?2:0,id==2?2:0);
    // The turn alone starts at vertex 3. Three bands form a conservative
    // octagon around the stepped mask. Keep the original full-image UVs.
    if(id>=3) {
        uint band=(id-3)/6, v=(id-3)%6;
        uint row=band+((v==2||v==3||v==5)?1:0);
        float inset=(row==0||row==3)?cut.x:0;
        float x=(v==1||v==4||v==5)?lens.z-inset:lens.x+inset;
        float y=row==0?lens.y:row==1?lens.y+cut.y:row==2?lens.w-cut.y:lens.w;
        p.uv=float2(x,y);
    }
    p.position=float4(p.uv.x*2-1,1-p.uv.y*2,0,1);return p;
}
float4 PS(Pixel p):SV_Target {
    const float3 at=float3(p.uv,1);
    const float3 h=float3(dot(row0.xyz,at),dot(row1.xyz,at),dot(row2.xyz,at));
    if(h.z<=1e-6)return float4(0,0,0,1);   // behind the drawn eye: nothing it saw
    float2 uv=clamp(h.xy/h.z,float2(row0.w,row1.w),filter.zw);   // past its edge: the edge drawn out
    if(row2.w>0) {   // and past a round corner, the curve's
        const float2 middle=(float2(row0.w,row1.w)+filter.zw)*.5,side=(filter.zw-float2(row0.w,row1.w))*.5,from=(uv-middle)/side;
        const float2 past=max(abs(from)-(1-row2.w),0);
        const float beyond=length(past)/row2.w;
        if(beyond>1)uv=middle+sign(from)*side*(1-row2.w+past/beyond);
    }
    return Read(uv);
}
// The game's interface laid over (Interface): blended as dest * a + rgb. Most of the layer is empty, and most of the
// rest even: where the four texels round a point are the same, that is what Read gives (Sharp stays within the four),
// so they are looked at first, and an empty place is left without a blend. PlainLayer reads every place in full.
float4 LayerAt(Pixel p,bool first4) {
    const float3 at=float3(p.uv,1);
    const float3 h=float3(dot(row0.xyz,at),dot(row1.xyz,at),dot(row2.xyz,at));
    const float2 uv=h.xy/max(h.z,1e-6);
    if(h.z<=1e-6||any(uv<0)||any(uv>1))return float4(0,0,0,1);   // none of the layer here: the picture as it is
    float sizeX,sizeY;drawn.GetDimensions(sizeX,sizeY);
    const int2 last=int2(sizeX,sizeY)-1;
    float4 l;
    if(first4) {
        const int2 first=int2(floor(uv*float2(sizeX,sizeY)-.5));
        const int2 low=clamp(first,0,last),high=clamp(first+1,0,last);
        l=drawn.Load(int3(low,0));
        const float4 l1=drawn.Load(int3(high.x,low.y,0)),l2=drawn.Load(int3(low.x,high.y,0)),l3=drawn.Load(int3(high,0));
        [branch] if(any(l!=l1)||any(l!=l2)||any(l!=l3))l=Read(uv);
        else if(filter.y<=0&&all(l==float4(0,0,0,1)))discard;
    }
    else l=Read(uv);
    if(filter.y>0) {
        // An even backdrop under the layer (the death menu's dim): rgb c, letting
        // t of the picture through. Drawn over it, a pixel of coverage 1-a' gives
        // rgb' + a'c and a't: take both back out. The least covered corner is it.
        float4 c=drawn.Load(int3(0,0,0));
        const float4 c1=drawn.Load(int3(last.x,0,0)),c2=drawn.Load(int3(0,last.y,0)),c3=drawn.Load(int3(last,0));
        if(c1.a>c.a)c=c1;
        if(c2.a>c.a)c=c2;
        if(c3.a>c.a)c=c3;
        const float t=max(saturate(c.a),1e-3),a=saturate(l.a/t);
        l=float4(max(l.rgb-a*c.rgb,0),a);
    }
    return float4(l.rgb,saturate(l.a));
}
float4 Layer(Pixel p):SV_Target {return LayerAt(p,true);}
float4 PlainLayer(Pixel p):SV_Target {return LayerAt(p,false);}
)";
// What shows round the rim of the view (Tint, visor_tint.h): low mana's blue, the
// guard strain shadow, low life's blood running down and the hit direction glows,
// each over the ones before. All computed: no texture. Blended as dest * a + rgb.
// TintFadePS: the same over the picture it reads, that one's colour faded first.
constexpr char TintShader[]=R"(
cbuffer VisorTint : register(b0) {
    float4 amount;   // x: how much blood, 0..1; y: the blue's opacity; z: 1 with both; w: 1 for a linear target
    float4 span;     // this eye's view tangents: left, right, up, down
    float4 visor;    // xy: the visor's half extent, as tangents; z: seconds; w: 1 as a hand wipes the blood, then fading
    float4 strain;   // the shadow (guard_strain.h): edge, opacity, softness, density
    float4 strainColor;   // w: how close to death, 0..1
    float4 hits[2];  // the glows (hit_indicator.h): xy the way to the attacker, up is ahead; z its strength; w of the first the ring's radius,
                     // as a tangent, of the second how much of the picture's colour goes (TintFadePS)
};
Texture2D<float4> picture : register(t0);   // TintFadePS's alone
struct Pixel {float4 position:SV_Position;float2 uv:TEXCOORD0;};
float3 Encoded(float3 c){return amount.w>0?pow(abs(c),2.2):c;}
float Hash(float n){return frac(sin(n*127.1+11.7)*43758.5453);}
float Noise(float2 p) {
    const float2 cell=floor(p),part=p-cell,f=part*part*(3-2*part);
    const float k=cell.x+cell.y*57;
    return lerp(lerp(Hash(k),Hash(k+1),f.x),lerp(Hash(k+57),Hash(k+58),f.x),f.y);
}
// One set of runs, each in its own column: x its thickness here, y its shine.
// A run starts above the view, slows as it goes down and dries at its end.
// share: how many of the columns run. More blood: longer and wider too.
float2 Runs(float2 at,float columns,float seed,float share) {
    const float k=floor(at.x*columns)+seed;
    const float there=saturate((share-Hash(k+13.7))*12);   // none popping out
    if(there<=0)return 0;
    const float a=Hash(k),b=Hash(k+37.3),c=Hash(k+71.9);
    const float turn=frac(visor.z*(14+floor(b*20))/256+c);   // a cycle of 7 to 18 seconds, whole at the clock's wrap
    const float above=at.y-(1.25-(.7+1.5*c)*lerp(1,1.6,amount.x)*(1-(1-turn)*(1-turn)));
    const float side=frac(at.x*columns)-.5-(b-.5)*.24-.07*sin(at.y*9+k*5);
    // Thin behind, a drop at the head. More blood: the thin ones widen the most, to what a column holds, and stay wide behind.
    const float w=min((.11+.13*a)*lerp(1,2,amount.x),.32)*lerp(lerp(.45,.95,amount.x),1,exp(-max(above,0)*columns*.7));
    const float thick=smoothstep(0,.45,1-length(float2(side,min(above,0)*columns))/w)*(1-smoothstep(.8,1,turn))*there;
    const float gleam=(side/w+.35)*4;
    return float2(thick,thick*exp(-gleam*gleam-max(above,0)*columns*.5));
}
// One hit's glow: a soft arc of the ring round the middle, on the attacker's side.
// The ring is lower than wide (.8), its curve a circle's, as the pictures had it.
float HitGlow(float2 at,float4 hit) {   // w: the ring's radius
    const float2 middle=float2(0,-.2*hit.w*hit.y)-.012*hit.xy,from=at-middle;
    const float off=length(from)-hit.w,soft=off<0?.041:.022;
    const float angle=atan2(from.x*hit.y-from.y*hit.x,max(dot(from,hit.xy),1e-4));
    return .8*exp(-off*off/(2*soft*soft)-angle*angle/.08);
}
float4 Tint(float2 uv) {
    const float2 way=float2(lerp(span.x,span.y,uv.x),lerp(span.z,span.w,uv.y)),at=way/visor.xy;
    const float r=sqrt(at.x*at.x*.85+at.y*at.y);
    float3 color=0;float rest=1;   // what is laid so far, and how much of the picture is left under it
    [branch] if(amount.y>0&&r>.32) {
        const float blue=amount.y*smoothstep(.32,.95,r)*lerp(1,1-smoothstep(-.45,.15,at.y),amount.z);
        color=Encoded(float3(.07,.25,.60))*blue;rest=1-blue;
    }
    [branch] if(strain.y>0) {
        const float start=strain.x+.125-.6436*strain.z;
        const float a=smoothstep(start,start+strain.z,r);
        const float dark=strain.y*(1-pow(saturate(1-a*a),strain.w));
        color=color*(1-dark)+Encoded(strainColor.rgb)*dark;rest*=1-dark;
    }
    // Life running out: red closing in under the blood, deeper and farther in with every bit lost. It stays when the
    // blood is wiped. The blue keeps its lower half.
    [branch] if(strainColor.w>0&&r>lerp(.50,.03,strainColor.w)) {
        const float danger=strainColor.w,from=lerp(.50,.03,danger);
        const float haze=lerp(.62,.96,danger)*saturate(danger*10)*smoothstep(from,from+lerp(.50,.64,danger),r)*lerp(1,smoothstep(-.45,.15,at.y),amount.z*.75);
        color=color*(1-haze)+Encoded(float3(.35,.010,.008))*haze;rest*=1-haze;
    }
    [branch] if(amount.x>0&&r>lerp(.40,.22,amount.x)) {
        // The pool, a narrow one round the rim, its edge ragged and creeping down; thinner below while the blue is there.
        const float from=lerp(1.05,.74,amount.x);
        float pool=0;
        [branch] if(r>from-.26) {   // no farther in can it reach
            const float rag=Noise(float2(at.x*7,at.y*3+visor.z*.04))*.65+Noise(float2(at.x*17,at.y*8+visor.z*.067))*.35;
            const float reach=r+.30*(rag-.5)+.10*saturate(at.y)-.32*amount.z*saturate(-at.y*1.5);
            pool=.9*smoothstep(from,from+.34,reach);
        }
        const float open=smoothstep(lerp(.40,.22,amount.x),lerp(.60,.44,amount.x),r);   // the very middle stays clear
        // How many run, a straight line down to no life left: also of the thin ones.
        const float share=.62+.50*amount.x,more=.95*amount.x;
        float2 runs=max(max(Runs(at,11,3,share),Runs(at,6.3,41,share)),Runs(at,17,83,more));
        runs*=open;
        const float thick=1-(1-pool)*(1-runs.x);
        // Wiping: streaks side to side, as fingers leave them, closing again as the rest runs.
        float streak=0;
        [branch] if(visor.w>0)streak=smoothstep(.30,.60,Noise(float2(at.x*1.3+7,at.y*13+at.x*2)));
        const float red=thick*saturate(amount.x*10)*.94*(1-.9*visor.w*streak);
        const float3 blood=lerp(float3(.40,.014,.011),float3(.22,.004,.004),thick)+runs.y*float3(.05,.007,.007);   // dark, barely wet
        color=color*(1-red)+Encoded(blood)*red;rest*=1-red;
    }
    [unroll] for(int i=0;i<2;++i) {
        [branch] if(hits[i].z>0) {
            const float glow=HitGlow(way,float4(hits[i].xyz,hits[0].w)),show=glow*hits[i].z;
            color=color*(1-show)+Encoded(lerp(float3(.47,0,0),float3(.80,.07,.04),saturate(glow/.8)))*show;rest*=1-show;
        }
    }
    return float4(color,rest);
}
float4 TintPS(Pixel p):SV_Target {return Tint(p.uv);}
float3 Shown(float3 c){c=max(c,0);return amount.w>0?lerp(c*12.92,1.055*pow(c,1/2.4)-.055,step(.0031308,c)):c;}   // sRGB, exact in the dark too
float3 Stored(float3 c){return amount.w>0?lerp(c/12.92,pow((c+.055)/1.055,2.4),step(.04045,c)):c;}
// Every pixel of the finished picture alike: things, flames, spells, sky. Its saturation goes by the same share whatever
// the color, its brightness stays. Mixed with its gray instead, a pure blue or orange flame kept far more of its color
// than the ground: that gray is dark beside it.
float4 TintFadePS(Pixel p):SV_Target {
    const float4 seen=picture.Load(int3(p.position.xy,0));
    const float3 c=Shown(seen.rgb),weights=float3(.299,.587,.114);
    float3 faded=lerp(c,max(c.r,max(c.g,c.b)).xxx,hits[1].w);
    faded*=dot(c,weights)/max(dot(faded,weights),1e-5);
    const float4 over=Tint(p.uv);
    return float4(Stored(faded)*over.a+over.rgb,seen.a);
}
)";
// The comfort vignette (Vignette, comfort_vignette.h): a ring round the middle of the view, from where the darkness
// starts to past the picture's corners. Only its pixels run. Blended as dest * a, as TintShader.
constexpr char VignetteShader[]=R"(
cbuffer Vignette : register(b0) {
    float4 span;    // this eye's view tangents: left, right, up, down
    float4 visor;   // xy: the visor's half extent, as tangents; the ring's radii in it: z where it starts, w its outside
    float4 shade;   // x: how far from the start it is full; y: how dark then; z: 1 for a linear target
};
struct Pixel {float4 position:SV_Position;float2 at:TEXCOORD0;};
Pixel VignetteVS(uint id:SV_VertexID) {   // a strip: inside, outside, inside, ... 64 segments (comfort::Segments)
    const float angle=float((id/2)%64)*(6.28318531/64);
    Pixel p;p.at=float2(cos(angle),sin(angle))*((id&1)!=0?visor.w:visor.z);
    const float2 way=p.at*visor.xy;
    p.position=float4((way.x-span.x)/(span.y-span.x)*2-1,(way.y-span.w)/(span.z-span.w)*2-1,0,1);
    return p;
}
float4 VignettePS(Pixel p):SV_Target {
    const float rest=1-shade.y*smoothstep(visor.z,visor.z+shade.x,length(p.at));
    return float4(0,0,0,shade.z>0?rest*rest:rest);   // linear light: about as dark to the eye as encoded
}
)";
// Rasterize the held mesh and reject obscured fragments. Both eyes use the same
// weapon-local pattern, including when the player turns their wrist.
constexpr char BloodShader[]=R"(
Texture2D<float> scene : register(t0);
cbuffer WeaponFilm : register(b0) {float4 lens,depthInfo,viewX,viewY,viewZ,conditionInfo,residueMix;};
float hashCell(float3 c) {
    c=frac(c*float3(.1031,.1030,.0973));
    c+=dot(c,c.yzx+33.33);
    return frac((c.x+c.y)*c.z);
}
float noiseAt(float3 p) {
    float3 i=floor(p),f=frac(p);
    f=f*f*(3-2*f);
    float4 a=float4(hashCell(i),hashCell(i+float3(1,0,0)),hashCell(i+float3(0,1,0)),hashCell(i+float3(1,1,0)));
    i.z+=1;
    float4 b=float4(hashCell(i),hashCell(i+float3(1,0,0)),hashCell(i+float3(0,1,0)),hashCell(i+float3(1,1,0)));
    float4 v=lerp(a,b,f.z);
    float2 w=lerp(v.xy,v.zw,f.y);
    return lerp(w.x,w.y,f.x);
}
struct Painted {float4 pos:SV_Position;float3 bindPos:TEXCOORD0;};
Painted WeaponVS(float3 pointIn:POSITION) {
    float4 v=float4(pointIn,1);
    float3 eye=float3(dot(viewX,v),dot(viewY,v),dot(viewZ,v));
    float z=-eye.z;
    Painted o;
    o.pos=float4(eye.xy*lens.xy+z*lens.zw,depthInfo.z,z);
    o.bindPos=pointIn;
    return o;
}
float4 Blood(Painted input):SV_Target {
    float d=scene.Load(int3(input.pos.xy*depthInfo.xy,0));
    // Opaque stains must coincide with the visible surface. Ethereal
    // models can leave only the background in the depth buffer.
    float delta=depthInfo.z/max(d,1e-7)-depthInfo.z/input.pos.z;
    bool ethereal=conditionInfo.y>.5;
    if(delta<-.005 || (!ethereal && (d<=0 || delta>.012)))discard;
    float amount=depthInfo.w;
    float3 p=input.bindPos*float3(9,7,9);
    // Material-local grooves with a narrow polished lip. No camera-space
    // randomness, so the marks stay put between eyes and during a wipe.
    float wear=conditionInfo.x;
    float cut=0,lip=0;
    [branch] if(wear>0){
        float3 grain=float3(p.x+.32*p.y,p.y-.32*p.x,p.z+.21*p.y);
        float fine=noiseAt(grain*float3(3.8,.46,3.8));
        float nick=noiseAt(p*1.35);
        float groove=fine-.5;
        float aa=clamp(fwidth(groove)*.6,.009,.12);
        float width=.018+.023*wear;
        float scratches=smoothstep(.70-.25*wear,.83-.25*wear,nick);
        cut=scratches*(1-smoothstep(width,width+aa,abs(groove)));
        lip=scratches*(1-smoothstep(.009,.009+aa,abs(groove-width-aa)));
        [branch] if(wear>.55){
            float pits=smoothstep(.78-.12*(wear-.55),.85-.12*(wear-.55),.76*nick+.24*fine);
            cut=max(cut,pits);
            lip=max(lip,4*pits*(1-pits)*.65);
        }
        [branch] if(wear>.8){
            float fracture=noiseAt(p*.62)-.52+.17*(nick-.5)+.055*groove;
            float edge=clamp(fwidth(fracture)*.55,.004,.055);
            float gap=.009+.065*(wear-.8);
            float split=1-smoothstep(gap,gap+edge,abs(fracture));
            cut=max(cut,split);
            lip=max(lip,1-smoothstep(.005,.005+edge,abs(fracture-gap-edge)));
        }
    }
    float strength=(.25+.58*wear)*(ethereal?.58:1);
    float dark=cut*strength,shine=lip*(1-cut)*strength*.6;
    float3 worn=dark*float3(.025,.018,.014)+shine*float3(.76,.67,.53);
    float transmission=1-dark-shine;
    [branch] if(amount<=0)return float4(worn,transmission);
    float patchiness=noiseAt(p*.56);
    float drops=noiseAt(p*2.35);
    float mist=noiseAt(p*5.7);
    float wet=sqrt(amount);
    float pools=smoothstep(.83-.20*wet,.91-.20*wet,.72*noiseAt(p)+.28*patchiness);
    float specks=smoothstep(.79-.14*wet,.86-.14*wet,drops+.24*(patchiness-.5));
    float spray=smoothstep(.84-.10*wet,.91-.10*wet,mist);
    float cover=max(pools,max(.82*specks,.52*spray));
    // Give each local patch a stable pigment, so a second monster's
    // residue can coexist with the first without tinting the whole mesh.
    float pigment=hashCell(floor(p*1.6+float3(mist,drops,patchiness)*.45)+17.5);
    float3 red=lerp(float3(.105,.032,.026),float3(.305,.068,.046),drops);
    if(pigment<residueMix.x)red=lerp(float3(.052,.006,.010),float3(.235,.012,.027),drops);
    else if(pigment<residueMix.x+residueMix.y)red=lerp(float3(.073,.064,.046),float3(.36,.315,.216),mist);
    else if(pigment<residueMix.x+residueMix.y+residueMix.z)red=lerp(float3(.044,.075,.009),float3(.315,.39,.048),drops);
    float opacity=cover*(.40+.25*wet)*(ethereal?.58:1);
    // Blood covers the damage. Cleaning reveals it without changing durability.
    float reveal=(1-opacity)*(1-.68*wet);
    return float4(red*opacity+worn*reveal,1-opacity-(1-transmission)*reveal);
}
)";
constexpr UINT TurnConstants=std::tuple_size<decltype(weaponblood::Draw::constants)>::value;
// The grid with the scene's depth (TurnDepth).
constexpr char DepthShader[]=R"(
Texture2D<float4> drawn : register(t0);
Texture2D<float> drawnDepth : register(t1);
Texture2D<float4> own : register(t2);       // the drawn eye's grid: this eye's own picture as its grid left it (TurnDepth::keep)
Texture2D<float> ownDepth : register(t3);   // and that grid's depth there, 0 where it drew nothing
Texture2D<float> nearSource : register(t4);   // the nearest depth within reach (NearShader): the drawn eye's, a block a texel
Texture2D<float> nearTarget : register(t5);   // this eye's, from that grid's depth
Texture2D<float> effectsSource : register(t6);   // the strongest of the game's effects layer round each block (Effects): the drawn eye's
Texture2D<float> effectsTarget : register(t7);   // this eye's, as it was last drawn
SamplerState edge : register(s0);
cbuffer Move : register(b0) {
    float4 move0;float4 move1;float4 move2;   // TurnMove's rows
    float4 drawnTan;   // tangents of the drawn eye's FOV: left, right, down, up
    float4 nowTan;     // this frame's
    float4 depthInfo;  // near plane, the depth's drawn part x, y
    uint4 grid;        // cells across, down; z: 1 Catmull-Rom (Sharp), 0 bilinear
    float4 carry0;float4 carry1;float4 carry2;   // the carried's rows (TurnDepth::carry)
    float4 reach;      // nearer than x: carried; farther than y: the world's; z: the drawn eye's edge scale
    float4 keep;       // x: parallax pixels a step in the depth buffer, 0 off; y: within how many the surface is the same;
                       // z: only within reach of something nearer by this many, 0 everywhere
    float4 nearInfo;   // x, y: the picture's coordinates to the near blocks; z, w: this frame's pixels to them
    float4 effects;    // x, y: the effects' blocks across, down; z: from what level they count, 0 off
    // depthInfo.w, reach.w, keep.w, effects.w: the left, top, right and bottom of the picture's drawn area
    // (TurnDrawnAreas); grid.w: how round its corners are, a float's bits
    uint2 density;uint firstCell;uint band;   // band: its rows (GridVertex), or its cells across (PlainVertex)
};
// Whether a point of the picture lies outside its drawn area.
bool Undrawn(float2 uv) {
    const float2 low=float2(depthInfo.w,reach.w),high=float2(keep.w,effects.w);
    const float corner=asfloat(grid.w);
    if(any(uv<low)||any(uv>high))return true;
    if(corner<=0)return false;
    const float2 past=max(abs(uv-(low+high)*.5)/((high-low)*.5)-(1-corner),0)/corner;
    return dot(past,past)>1;
}
)" TURN_SHARP R"(
// split: 0 the whole cell; a cell across an edge as two layers, each keeping
// its own pixels: > 0 the nearer, those nearer than it; < 0 the rest.
struct Pixel {float4 position:SV_Position;float2 uv:TEXCOORD0;nointerpolation float split:TEXCOORD1;};
static const float Ahead=1e-3;   // nearer than this to this frame's eye: cut off
static const float EdgePixels=2;   // TurnEdgePixels
// A round corner edge culling marked in the game's depth, the nearest there is (1): nothing is there, the void.
float4 Marked(float4 d) {return d<1?d:0;}
// The nearest of the texels round a point (reverse-Z: the largest), so an
// edge stays with what is in front; the sky (0) far, not infinite.
float Nearest(float2 uv) {
    const float4 d4=Marked(drawnDepth.GatherRed(edge,uv*depthInfo.yz));
    return max(max(max(d4.x,d4.y),max(d4.z,d4.w)),1e-6);
}
// The texel a point of the picture lies in. A cell across an edge sorts each
// pixel into its two layers by this one texel: by the four round it (Nearest)
// each layer, a fraction of a texel apart, could sort a texel out of both, and
// it was left a hole - the eye's own older picture through it, a stripe off
// a roof's ridge (turn captures, 2026-10-25).
float Texel(float2 uv) {
    float w,h;drawnDepth.GetDimensions(w,h);
    return Marked(drawnDepth.Load(int3(min(int2(uv*depthInfo.yz*float2(w,h)),int2(w,h)-1),0))).x;
}
// The farthest and the nearest of them.
float2 Range(float2 uv) {
    const float4 d4=Marked(drawnDepth.GatherRed(edge,uv*depthInfo.yz));
    return max(float2(min(min(d4.x,d4.y),min(d4.z,d4.w)),max(max(d4.x,d4.y),max(d4.z,d4.w))),1e-6);
}
// layer (the instance): 0 every cell; 1 only the farther part of a cell across an edge.
// A continuous lattice in source UVs. Both neighbours compute the same
// endpoint even at the 4/6/8 pixel transitions and at band boundaries.
float2 GridUV(float2 index) {
    float2 innerCells=float2(density&65535u),middleCells=float2(density>>16);
    float2 halfGrid=float2(grid.xy)*.5;
    float2 delta=index-halfGrid;
    float2 n=abs(delta);
    float2 dist=.28*saturate(n/innerCells)
               +.12*saturate((n-innerCells)/middleCells)
               +.10*saturate((n-innerCells-middleCells)/(halfGrid-innerCells-middleCells));
    return .5+sign(delta)*dist;
}
// A corner of the cell `at`, of the layer 0 or 1.
Pixel CellVertex(float2 at,float2 corner,uint layer,bool adaptive) {
    const float2 size=float2(grid.xy);
    if(adaptive)at+=float2(firstCell&65535u,firstCell>>16);
    const float2 low=adaptive?GridUV(at):at/size,high=adaptive?GridUV(at+1):(at+1)/size;
    const float2 uv=adaptive?float2(corner.x?high.x:low.x,corner.y?high.y:low.y):(at+corner)/size;
    if(Undrawn(low)||Undrawn(high)||Undrawn(float2(high.x,low.y))||Undrawn(float2(low.x,high.y))) {
        Pixel none;none.position=float4(0,0,0,-1);none.uv=uv;none.split=0;return none;
    }
    float d,split=0;
    if(reach.z>0) {
        // The drawn eye's picture: its texels at the cell's corners and middle.
        // Across an edge in depth the cell goes as two flat layers, the nearest
        // depth's and the farthest's, and each pixel in the one its own depth is
        // nearer: none is lost and none drawn out over the edge.
        const float2 a=Range(low),b=Range(float2(high.x,low.y)),c=Range(float2(low.x,high.y)),f=Range(high),m=Range(adaptive?(low+high)*.5:(at+.5)/size);
        const float back=min(min(min(a.x,b.x),min(c.x,f.x)),m.x),front=max(max(max(a.y,b.y),max(c.y,f.y)),m.y);
        d=corner.y>0?(corner.x>0?f.y:c.y):(corner.x>0?b.y:a.y);   // Nearest(uv)
        if((front-back)*reach.z>EdgePixels){split=(front+back)*.5;d=layer?back:front;if(layer)split=-split;}
    }
    else d=Nearest(uv);
    Pixel o;o.uv=uv;o.split=split;
    if(layer&&split==0){o.position=float4(0,0,0,-1);return o;}   // no farther part: outside the clip volume
    const float away=depthInfo.x/d;
    const float3 p=float3(lerp(drawnTan.x,drawnTan.y,uv.x),lerp(drawnTan.w,drawnTan.z,uv.y),-1)*away;
    const float3 world=float3(dot(move0.xyz,p)+move0.w,dot(move1.xyz,p)+move1.w,dot(move2.xyz,p)+move2.w);
    const float3 carried=float3(dot(carry0.xyz,p)+carry0.w,dot(carry1.xyz,p)+carry1.w,dot(carry2.xyz,p)+carry2.w);
    const float3 q=lerp(carried,world,saturate((away-reach.x)/max(reach.y-reach.x,1e-6)));
    // this frame's projection, its depth reversed: nearer is larger
    const float w=-q.z;
    o.position=float4(2*(q.x-nowTan.x*w)/(nowTan.y-nowTan.x)-w,w-2*(nowTan.w*w-q.y)/(nowTan.w-nowTan.z),Ahead,w);
    return o;
}
// An instance is one row of cells, the rows of layer 0 before those of layer 1; a cell is four vertices, its corners
// (x the low bit of the vertex, y the next), and two triangles over them by the index buffer (gridIndices).
Pixel GridVertex(uint id,uint instance,bool adaptive) {
    const uint rows=adaptive?band:grid.y;
    return CellVertex(float2(id/4,instance%rows),float2(id&1,(id>>1)&1),instance/rows,adaptive);
}
// [render] turn_all_passes=1: six vertices a cell, an instance a layer, no index buffer. The same triangles in the same order.
static const float2 Corner[6]={float2(0,0),float2(1,0),float2(0,1),float2(0,1),float2(1,0),float2(1,1)};
Pixel PlainVertex(uint id,uint layer,bool adaptive) {
    const uint cell=id/6,across=adaptive?band:grid.x;
    return CellVertex(float2(cell%across,cell/across),Corner[id%6],layer,adaptive);
}
Pixel PlainVS(uint id:SV_VertexID,uint layer:SV_InstanceID){return PlainVertex(id,layer,false);}
Pixel PlainAdaptiveVS(uint id:SV_VertexID,uint layer:SV_InstanceID){return PlainVertex(id,layer,true);}
Pixel VS(uint id:SV_VertexID,uint instance:SV_InstanceID){return GridVertex(id,instance,false);}
Pixel AdaptiveVS(uint id:SV_VertexID,uint instance:SV_InstanceID){return GridVertex(id,instance,true);}
// Something nearer than this surface by more than keep.z pixels of parallax
// within reach: as the drawn eye saw it round here (where its glow was
// left), or as this eye did (where its glow belongs).
bool NearThing(Pixel p,float there) {
    const float source=nearSource.Load(int3(p.uv*nearInfo.xy,0)),target=nearTarget.Load(int3(p.position.xy*nearInfo.zw,0));
    return (source-Nearest(p.uv))*reach.z>keep.z||(target-there)*keep.x>keep.z;
}
// Something of the game's effects layer round here: as the drawn eye drew
// it, round where this pixel comes from (where it was left), or as this eye
// did, round here (where it belongs).
bool Effect(Pixel p) {
    const float2 here=p.position.xy*nearInfo.zw/nearInfo.xy;   // this frame's picture coordinates
    const float source=effectsSource.Load(int3(p.uv*depthInfo.yz*effects.xy,0)),target=effectsTarget.Load(int3(here*depthInfo.yz*effects.xy,0));
    return max(source,target)>=effects.z;
}
float4 PS(Pixel p):SV_Target {
    if(p.split!=0&&(Texel(p.uv)>abs(p.split))!=(p.split>0))discard;   // the other layer's pixel
    if(keep.x>0) {   // where this eye's own picture shows the same surface, it stays (round near things: keep.z; effects: effects.z)
        const int3 at=int3(p.position.xy,0);
        const float there=ownDepth.Load(at);
        const bool where=keep.z<=0&&effects.z<=0||keep.z>0&&NearThing(p,there)||effects.z>0&&Effect(p);
        if(there>0&&abs(p.position.z-there)*keep.x<=keep.y&&where)return own.Load(at);
    }
    return grid.z?Sharp(drawn,edge,p.uv):drawn.SampleLevel(edge,p.uv,0);
}
)";
constexpr UINT DepthConstants=60;
// The most cells a row of the grid can have: the widest texture there is, and four vertices each in 16 bits.
constexpr UINT GridCells=D3D12_REQ_TEXTURE2D_U_OR_V_DIMENSION/TurnGridStep;
static_assert(GridCells*4<=65536);
constexpr UINT GridIndexBytes=GridCells*6*sizeof(uint16_t);
// TurnDepth::keepNear: the nearest depth in each block (Reduce), then the
// nearest within reach of each block (Spread, across then down).
constexpr char NearShader[]=R"(
Texture2D<float> input : register(t0);
SamplerState edge : register(s0);
cbuffer Near : register(b0) {
    float4 area;     // the target's width and height in pixels; the depth's drawn part x, y
    float4 spread;   // its direction x, y
    uint4 limits;    // blocks across, down; the reach in blocks
};
static const int Block=16;   // TurnNearBlock
float4 VS(uint id:SV_VertexID):SV_Position {
    const float2 uv=float2(id==1?2:0,id==2?2:0);
    return float4(uv.x*2-1,1-uv.y*2,0,1);
}
// The block's nearest depth (reverse-Z: the largest).
float Reduce(float4 position:SV_Position):SV_Target {
    const float2 first=floor(position.xy)*Block;
    float nearest=0;
    [unroll] for(int y=1;y<Block;y+=2)[unroll] for(int x=1;x<Block;x+=2) {
        float4 d4=input.GatherRed(edge,(first+float2(x,y))/area.xy*area.zw);
        d4=d4<1?d4:0;   // the nearest there is: a corner edge culling marked, nothing there
        nearest=max(nearest,max(max(d4.x,d4.y),max(d4.z,d4.w)));
    }
    return nearest;
}
float Spread(float4 position:SV_Position):SV_Target {
    const int2 at=int2(position.xy),step=int2(spread.xy),size=int2(limits.xy);
    float nearest=input.Load(int3(at,0));
    for(int i=1;i<=int(limits.z);++i) {
        const int2 a=at+step*i,b=at-step*i;
        if(all(a<size))nearest=max(nearest,input.Load(int3(a,0)));
        if(all(b>=0))nearest=max(nearest,input.Load(int3(b,0)));
    }
    return nearest;
}
)";
constexpr UINT NearConstants=12;
// TurnWarp::Fill: beside anything near, the eye not drawn sees a strip the
// drawn eye could not (its grid reached nothing there), and keeps its own
// picture from a frame back there. A monster that stood there a frame ago
// and has moved since was left in it: a ghost beside it in one eye (the
// owner, 2026-10-23). Such a strip is always of what is behind - the drawn
// eye's view of it was blocked by something nearer - so where this eye's own
// picture there is nearer than the farther end of the strip along the row
// (the drawn eye's), it is something since gone: the picture beside that
// end instead (filled from what is behind, as depth-image-based rendering
// does). Where it shows what is behind, its own real texture stays. The
// depth shader's root signature: the picture at t0, the drawn eye's grid's
// depth at t1, this eye's own grid's at t2.
constexpr char HoleShader[]=R"(
Texture2D<float4> picture : register(t0);   // the eye not drawn as the grids left it (a copy)
Texture2D<float> covered : register(t1);    // the drawn eye's grid's depth: 0 where it reached nothing
Texture2D<float> ownDepth : register(t2);   // this eye's own grid's: 0 where it drew nothing
// x: how far along the row to look either side, pixels; y: parallax pixels a
// step in depth; z: within how many it shows what is behind; w: 1 where the drawn
// eye's picture is clipped to its drawn area (TurnDrawnAreas): a strip open to one side is then its edge, no hole
cbuffer Holes : register(b0) {float4 holes;};
float4 VS(uint id:SV_VertexID):SV_Position {
    const float2 uv=float2(id==1?2:0,id==2?2:0);
    return float4(uv.x*2-1,1-uv.y*2,0,1);
}
float4 PS(float4 position:SV_Position):SV_Target {
    const int2 at=int2(position.xy);
    if(covered.Load(int3(at,0))>0)discard;   // the drawn eye's picture: as it is
    const float own=ownDepth.Load(int3(at,0));
    if(own<=0)discard;   // nothing of its own with a depth here: as the turn left it
    uint width,height;covered.GetDimensions(width,height);
    float left=0,right=0;int2 l=at,r=at;   // the strip's ends: the drawn eye's nearest pixels either side
    for(int k=1;k<=int(holes.x)&&(left<=0||right<=0);++k) {
        // (1: a round corner of the drawn area, no picture there)
        if(left<=0&&at.x-k>=0){const float d=covered.Load(int3(at.x-k,at.y,0));if(d>0&&d<1){left=d;l=int2(at.x-k,at.y);}}
        if(right<=0&&at.x+k<int(width)){const float d=covered.Load(int3(at.x+k,at.y,0));if(d>0&&d<1){right=d;r=int2(at.x+k,at.y);}}
    }
    if(left<=0&&right<=0||holes.w>0&&(left<=0||right<=0))discard;
    const bool fromLeft=right<=0||left>0&&left<=right;   // the farther end (reverse-Z: the smaller)
    if((own-(fromLeft?left:right))*holes.y<=holes.z)discard;   // its own shows what is behind: it stays
    return picture.Load(int3(fromLeft?l:r,0));
}
)";
constexpr float HoleReach=128;   // how far along the row a strip's ends are looked for: a 4096-wide eye's pixels
// TurnWarp::Rims: a depth, the void within TurnRimPixels of something taken
// as the nearest depth there (TurnRimPixels). Through the turn's root
// signature: the depth at t0.
constexpr char RimShader[]=R"(
Texture2D<float> input : register(t0);   // reverse-Z: nearer is larger, 0 the void
static const int Rim=2;   // TurnRimPixels
float4 VS(uint id:SV_VertexID):SV_Position {
    const float2 uv=float2(id==1?2:0,id==2?2:0);
    return float4(uv.x*2-1,1-uv.y*2,0,1);
}
float PS(float4 position:SV_Position):SV_Target {
    const int2 at=int2(position.xy);
    const float d=input.Load(int3(at,0));
    if(d>0)return d;   // anything with depth keeps its own
    uint width,height;input.GetDimensions(width,height);
    const int2 last=int2(width,height)-1;
    float nearest=0;
    [unroll] for(int y=-Rim;y<=Rim;++y)[unroll] for(int x=-Rim;x<=Rim;++x)
        if(x*x+y*y<=Rim*Rim+1)nearest=max(nearest,input.Load(int3(clamp(at+int2(x,y),0,last),0)));
    return nearest;
}
)";
// TurnDepth::keepEffects: the strongest channel of one of the game's effects
// targets over each block, blended as the larger into the block (Effects),
// then spread as the near blocks are (NearShader's Spread).
// The vertex shader of Look and Shock: one triangle over the whole target.
// It reads no constants: their root signatures show theirs to the pixel
// shader alone, and a vertex shader that reads some (the turn's own) makes
// no pipeline with them (the owner's lost kill effect, 2026-12-29).
constexpr char WholeShader[]=R"(
struct Pixel {float4 position:SV_Position;float2 uv:TEXCOORD0;};
Pixel VS(uint id:SV_VertexID) {
    Pixel p;p.uv=float2(id==1?2:0,id==2?2:0);
    p.position=float4(p.uv.x*2-1,1-p.uv.y*2,0,1);return p;
}
)";
// The death screen's look (Look, death_look.h): the picture drained toward a
// cool gray and darkened round a pool of light on the killer, which keeps its
// colors. Alpha is left as it was.
constexpr char LookShader[]=R"(
Texture2D<float4> picture : register(t0);
cbuffer Look : register(b0) {
    float4 amount;   // x: drain 0..1, y: spotlight 0..1, z: 1 with a pool on the killer, w: how much darker round it at full spotlight
    float4 pool;     // xy: its centre (uv), z: its radius (view tangent), w: how much brighter in it at full spotlight
    float4 span;     // xy: the eye's view tangents across and down (right - left, up - down)
};
struct Pixel {float4 position:SV_Position;float2 uv:TEXCOORD0;};
float4 Look(Pixel p):SV_Target {
    const float4 c=picture.Load(int3(p.position.xy,0));
    const float luma=dot(c.rgb,float3(.299,.587,.114));
    const float2 fromPool=(p.uv-pool.xy)*span.xy;
    const float lit=amount.z*(1-smoothstep(.55,1,length(fromPool)/max(pool.z,1e-4)));
    float3 o=lerp(c.rgb,luma*float3(.94,.98,1.06),saturate(amount.x*(1-lit)));
    o*=1-amount.y*amount.z*amount.w*(1-lit);   // the world round the pool darkens
    o*=1+amount.y*pool.w*lit;                   // and the pool is a little brighter
    return float4(saturate(o),c.a);
}
)";
// The kill moment (Shock, boss_kill.h), in one pass: the world grayer and a
// little dimmer, the oval round the body in its own colors and brighter, and a
// wave spreading from it that bends the picture. Alpha is left as it was.
// Cheap on purpose: one read a pixel, a second only on the wave itself.
constexpr char ShockShader[]=R"(
Texture2D<float4> picture : register(t0);
SamplerState edge : register(s0);
cbuffer Shock : register(b0) {
    float4 ring;     // xy: the body's middle (uv), z: the wave's radius, w: its half width (view tangents)
    float4 span;     // xy: the eye's view tangents across and down; z: the bend (view tangent), w: its shading (0: no wave)
    float4 look;     // x: color taken from the world, y: added to the body, z: light taken from the world, w: added to the body
    float4 body;     // xy: 1 / the oval's half width and height (view tangents)
};
struct Pixel {float4 position:SV_Position;float2 uv:TEXCOORD0;};
float4 Shock(Pixel p):SV_Target {
    const float2 d=(p.uv-ring.xy)*span.xy;
    const float4 own=picture.Load(int3(p.position.xy,0));
    float3 c=own.rgb;
    float shade=1;
    [branch] if(span.w>0) {
        const float r=length(d);
        const float x=(r-ring.z)/ring.w;
        [branch] if(abs(x)<1) {
            float crest=1-x*x;
            crest*=crest;
            const float2 from=p.uv-d*(span.z*x*crest/max(r,1e-6))/span.xy;
            c=picture.SampleLevel(edge,from,0).rgb;
            shade=1+span.w*crest*(.55-1.5*x);   // lit on the inner slope, darker on the outer
        }
    }
    const float2 e=d*body.xy;
    const float lit=1-smoothstep(.35,1,dot(e,e));
    const float luma=dot(c,float3(.299,.587,.114));
    const float3 o=max(luma+(c-luma)*(1-look.x+(look.x+look.y)*lit),0)*(shade*(1-look.z+(look.z+look.w)*lit));
    return float4(saturate(o),own.a);
}
)";
constexpr char EffectsShader[]=R"(
Texture2D<float4> input : register(t0);
SamplerState edge : register(s0);
cbuffer Near : register(b0) {float4 area;float4 spread;uint4 limits;};   // NearShader's
static const int Block=16;   // TurnNearBlock
// Four texels a sample, between them.
float Reduce(float4 position:SV_Position):SV_Target {
    const float2 first=floor(position.xy)*Block;
    float strongest=0;
    [unroll] for(int y=1;y<Block;y+=2)[unroll] for(int x=1;x<Block;x+=2) {
        const float4 c=input.SampleLevel(edge,(first+float2(x,y))/area.xy*area.zw,0);
        strongest=max(strongest,max(max(c.r,c.g),max(c.b,c.a)));
    }
    return strongest;
}
)";
constexpr float Ahead=1e-3f;   // the depth shader's: a grid point's depth-buffer value is Ahead / its distance
// The source heap: each eye's slot (Render's `slot`) holds its own grid's
// table (its image, its depth, four none) and the drawn eye's (its picture,
// its depth, this eye's own picture and depth as the first grid left them,
// the drawn eye's and this eye's near blocks, then effects blocks), then the
// near passes' block texture between; after both slots, two an eye for the
// interface (Interface's `at`), then four an eye for Effects (its layer's
// two targets, the two between), then a grid's table an eye for the strips
// (Fill), then two an eye for the rims (this eye's depth, the drawn eye's).
constexpr UINT GridDescriptors=8,SlotDescriptors=2*GridDescriptors+1,InterfaceDescriptors=2*SlotDescriptors,EffectsDescriptors=InterfaceDescriptors+4,
               HoleDescriptors=EffectsDescriptors+8,RimDescriptors=HoleDescriptors+2*GridDescriptors,LookDescriptors=RimDescriptors+4,BloodDescriptors=LookDescriptors+4,ShockDescriptors=BloodDescriptors+2,HeapDescriptors=ShockDescriptors+4;
// The shaders' bytecode, compiled once a process: the compiles were about 106
// of the 112 ms Initialize took on the render thread at every new session
// (RTX 5090 / Ryzen 9 5950X, 2026-10-20). Copied out of the compiler's blobs,
// which must not outlive d3dcompiler_47. A shader that fails to compile stays
// failed for the process; its pass is then unavailable as before.
// A depth-only draw over exactly the same integer rectangles as ClearInParts.
constexpr char MaskShader[]=R"(
cbuffer Mask : register(b0) { uint4 bounds; float4 scale; uint4 pairs[12]; };
uint2 edges(uint row) {
    uint4 p=pairs[row/2];return (row&1)?p.zw:p.xy;
}
float4 VS(uint id:SV_VertexID):SV_Position {
    uint row=id/24, quadrant=(id/6)%4, v=id%6;
    uint2 stepAt=edges(row);
    uint prior=row?edges(max(row,1u)-1).y:(bounds.y|(bounds.w<<16));
    uint2 x=(quadrant&1)?uint2(stepAt.x>>16,bounds.z):uint2(bounds.x,stepAt.x&65535);
    uint2 y=(quadrant&2)?uint2(stepAt.y>>16,prior>>16):uint2(prior&65535,stepAt.y&65535);
    if(x.x>=x.y||y.x>=y.y)return float4(0,0,0,1);
    float2 at=float2((v==1||v>=4)?x.y:x.x,(v==2||v==3||v==5)?y.y:y.x);
    return float4(at*scale.xy+float2(-1,1),1,1);
}
)";
struct Compiled {
    std::vector<uint8_t> mask,adaptive,plainLayer,plainVs,plainAdaptive;
    bool compiler=false;
    std::vector<uint8_t> vs,ps,layer,wholeVs,look,tint,tintFade,shock,bloodVs,blood,depthVs,depthPs,nearVs,nearReduce,nearSpread,effectsReduce,holeVs,holePs,rimVs,rimPs;
    std::string errors,lookErrors,depthErrors,nearErrors,effectsErrors,holeErrors,rimErrors;   // the first failure's messages of each group
};
const Compiled& Shaders() {
    static std::once_flag once;static Compiled c;
    std::call_once(once,[]{
        const HMODULE module=LoadLibraryW(L"d3dcompiler_47.dll");
        const auto compile=module?reinterpret_cast<decltype(&D3DCompile)>(GetProcAddress(module,"D3DCompile")):nullptr;
        if(compile)try {
            c.compiler=true;
            const auto build=[&](const char* source,size_t size,const char* name,const char* entry,const char* target,std::vector<uint8_t>& out,std::string* errors) {
                ComPtr<ID3DBlob> code,messages;
                if(SUCCEEDED(compile(source,size,name,nullptr,nullptr,entry,target,D3DCOMPILE_OPTIMIZATION_LEVEL3,0,&code,&messages))) {
                    const auto* p=static_cast<const uint8_t*>(code->GetBufferPointer());out.assign(p,p+code->GetBufferSize());return;
                }
                if(errors&&errors->empty()&&messages)*errors=static_cast<const char*>(messages->GetBufferPointer());
            };
            build(Shader,sizeof(Shader)-1,"turn-warp","VS","vs_5_0",c.vs,&c.errors);
            build(MaskShader,sizeof(MaskShader)-1,"turn-mask","VS","vs_5_0",c.mask,nullptr);
            build(Shader,sizeof(Shader)-1,"turn-warp","PS","ps_5_0",c.ps,&c.errors);
            build(Shader,sizeof(Shader)-1,"turn-warp","Layer","ps_5_0",c.layer,nullptr);
            build(Shader,sizeof(Shader)-1,"turn-warp","PlainLayer","ps_5_0",c.plainLayer,nullptr);
            build(WholeShader,sizeof(WholeShader)-1,"whole-picture","VS","vs_5_0",c.wholeVs,&c.lookErrors);
            build(LookShader,sizeof(LookShader)-1,"death-look","Look","ps_5_0",c.look,&c.lookErrors);
            build(TintShader,sizeof(TintShader)-1,"visor-tint","TintPS","ps_5_0",c.tint,nullptr);
            build(TintShader,sizeof(TintShader)-1,"visor-tint","TintFadePS","ps_5_0",c.tintFade,nullptr);
            build(ShockShader,sizeof(ShockShader)-1,"boss-shock","Shock","ps_5_0",c.shock,&c.lookErrors);
            build(BloodShader,sizeof(BloodShader)-1,"weapon-blood","WeaponVS","vs_5_0",c.bloodVs,nullptr);
            build(BloodShader,sizeof(BloodShader)-1,"weapon-blood","Blood","ps_5_0",c.blood,nullptr);
            build(DepthShader,sizeof(DepthShader)-1,"turn-depth","VS","vs_5_0",c.depthVs,&c.depthErrors);
            build(DepthShader,sizeof(DepthShader)-1,"turn-grid","AdaptiveVS","vs_5_0",c.adaptive,nullptr);
            build(DepthShader,sizeof(DepthShader)-1,"turn-depth","PlainVS","vs_5_0",c.plainVs,&c.depthErrors);
            build(DepthShader,sizeof(DepthShader)-1,"turn-grid","PlainAdaptiveVS","vs_5_0",c.plainAdaptive,nullptr);
            build(DepthShader,sizeof(DepthShader)-1,"turn-depth","PS","ps_5_0",c.depthPs,&c.depthErrors);
            build(NearShader,sizeof(NearShader)-1,"turn-near","VS","vs_5_0",c.nearVs,&c.nearErrors);
            build(NearShader,sizeof(NearShader)-1,"turn-near","Reduce","ps_5_0",c.nearReduce,&c.nearErrors);
            build(NearShader,sizeof(NearShader)-1,"turn-near","Spread","ps_5_0",c.nearSpread,&c.nearErrors);
            build(EffectsShader,sizeof(EffectsShader)-1,"turn-effects","Reduce","ps_5_0",c.effectsReduce,&c.effectsErrors);
            build(HoleShader,sizeof(HoleShader)-1,"turn-holes","VS","vs_5_0",c.holeVs,&c.holeErrors);
            build(HoleShader,sizeof(HoleShader)-1,"turn-holes","PS","ps_5_0",c.holePs,&c.holeErrors);
            build(RimShader,sizeof(RimShader)-1,"turn-rims","VS","vs_5_0",c.rimVs,&c.rimErrors);
            build(RimShader,sizeof(RimShader)-1,"turn-rims","PS","ps_5_0",c.rimPs,&c.rimErrors);
        }catch(...) {}   // out of memory: what did not finish stays unavailable
        if(module)FreeLibrary(module);
    });
    return c;
}
D3D12_SHADER_BYTECODE Code(const std::vector<uint8_t>& code){return {code.data(),code.size()};}
// Vignette's two shaders, compiled once for the process when it is first on.
struct VignetteCompiled {std::vector<uint8_t> vs,ps;std::string errors;};
const VignetteCompiled& VignetteShaders() {
    static std::once_flag once;static VignetteCompiled c;
    std::call_once(once,[]{
        const HMODULE module=LoadLibraryW(L"d3dcompiler_47.dll");
        const auto compile=module?reinterpret_cast<decltype(&D3DCompile)>(GetProcAddress(module,"D3DCompile")):nullptr;
        if(!compile)return;
        const auto build=[&](const char* entry,const char* target,std::vector<uint8_t>& out) {
            ComPtr<ID3DBlob> code,messages;
            if(SUCCEEDED(compile(VignetteShader,sizeof(VignetteShader)-1,"comfort-vignette",nullptr,nullptr,entry,target,D3DCOMPILE_OPTIMIZATION_LEVEL3,0,&code,&messages))) {
                const auto* p=static_cast<const uint8_t*>(code->GetBufferPointer());out.assign(p,p+code->GetBufferSize());return;
            }
            if(c.errors.empty()&&messages)c.errors=static_cast<const char*>(messages->GetBufferPointer());
        };
        build("VignetteVS","vs_5_0",c.vs);
        build("VignettePS","ps_5_0",c.ps);
    });
    return c;
}
// One half of the source image, mirrored about the middle. Round counts up
// so the central 56 percent never exceeds the ordinary four pixel step.
struct GridAxis {
    UINT inner,middle,outer,half;
    explicit GridAxis(UINT pixels)
        :inner((pixels*7+99)/100),middle((pixels+49)/50),outer((pixels+79)/80),half(inner+middle+outer){}
    float UV(UINT i)const{
        const float delta=float(i)-half,n=std::abs(delta);
        const float d=.28f*std::min(n/inner,1.f)+.12f*std::clamp((n-inner)/middle,0.f,1.f)
                     +.10f*std::clamp((n-inner-middle)/outer,0.f,1.f);
        return .5f+std::copysign(d,delta);
    }
    float Index(float uv)const{
        const float n=std::abs(uv-.5f);
        const float d=inner*std::min(n/.28f,1.f)+middle*std::clamp((n-.28f)/.12f,0.f,1.f)
                     +outer*std::clamp((n-.40f)/.10f,0.f,1.f);
        return float(half)+std::copysign(d,uv-.5f);
    }
    UINT Floor(float uv)const{return UINT(std::max(0.f,std::floor(Index(uv)-.001f)));}
    UINT Ceil(float uv)const{return UINT(std::min(float(2*half),std::ceil(Index(uv)+.001f)));}
};
// The scissor for a drawn area of a target.
D3D12_RECT AreaRect(const DrawnArea* areas,const D3D12_RESOURCE_DESC& target) {
    const auto p=PixelsOf(areas?*areas:DrawnArea{},0,0,float(target.Width),float(target.Height));
    return {p.left,p.top,p.right,p.bottom};
}
// Where a picture may be read, image coordinates: its drawn area less what a read reaches past a pixel and one cell
// of the grid. A side at the picture's own edge stays open, `open` past the picture; with round corners none does, for
// the curve is measured between the sides.
std::array<float,4> AreaReadEdges(const DrawnArea& v,const D3D12_RESOURCE_DESC& picture,float open) {
    const float x=float(TurnGridStep)/float(picture.Width),y=float(TurnGridStep)/float(picture.Height);
    if(v.corner>0)return {float(v.left)/AreaSteps+x,float(v.top)/AreaSteps+y,float(v.right)/AreaSteps-x,float(v.bottom)/AreaSteps-y};
    return {v.left>0?float(v.left)/AreaSteps+x:-open,v.top>0?float(v.top)/AreaSteps+y:-open,
            v.right<AreaSteps?float(v.right)/AreaSteps-x:1+open,v.bottom<AreaSteps?float(v.bottom)/AreaSteps-y:1+open};
}
}
bool TurnWarp::Initialize(ID3D12Device* device,DXGI_FORMAT targetFormat,void (*log)(const char*)) {
    if(pipeline)return true;
    auto fail=[&](const char* why){*this={};if(log){char b[160];std::snprintf(b,sizeof b,"Frame OpenXR: turning the eye not drawn unavailable (%s); by turns it goes at its own pose",why);log(b);}return false;};
    const auto& shaders=Shaders();
    const auto d12=GetModuleHandleW(L"d3d12.dll");
    const auto serialize=d12?reinterpret_cast<decltype(&D3D12SerializeRootSignature)>(GetProcAddress(d12,"D3D12SerializeRootSignature")):nullptr;
    if(!shaders.compiler||!serialize)return fail("no shader compiler or root serializer");
    ComPtr<ID3DBlob> errors,signature;
    if(shaders.vs.empty()||shaders.ps.empty()){if(log&&!shaders.errors.empty())log(shaders.errors.c_str());return fail("shader compile failed");}
    D3D12_DESCRIPTOR_RANGE range{D3D12_DESCRIPTOR_RANGE_TYPE_SRV,1,0,0,0};
    D3D12_ROOT_PARAMETER parameters[2]{};
    parameters[0].ParameterType=D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
    parameters[0].DescriptorTable={1,&range};parameters[0].ShaderVisibility=D3D12_SHADER_VISIBILITY_PIXEL;
    parameters[1].ParameterType=D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
    parameters[1].Constants={0,0,TurnConstants};parameters[1].ShaderVisibility=D3D12_SHADER_VISIBILITY_ALL;
    D3D12_ROOT_SIGNATURE_DESC desc{};desc.NumParameters=2;desc.pParameters=parameters;
    desc.Flags=D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT;
    D3D12_STATIC_SAMPLER_DESC sampler{};sampler.Filter=D3D12_FILTER_MIN_MAG_LINEAR_MIP_POINT;
    sampler.AddressU=sampler.AddressV=sampler.AddressW=D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
    sampler.ShaderVisibility=D3D12_SHADER_VISIBILITY_PIXEL;sampler.MaxLOD=D3D12_FLOAT32_MAX;
    desc.NumStaticSamplers=1;desc.pStaticSamplers=&sampler;
    if(FAILED(serialize(&desc,D3D_ROOT_SIGNATURE_VERSION_1,&signature,&errors))||
       FAILED(device->CreateRootSignature(0,signature->GetBufferPointer(),signature->GetBufferSize(),IID_PPV_ARGS(&root))))
        return fail("no root signature");
    D3D12_GRAPHICS_PIPELINE_STATE_DESC state{};
    state.pRootSignature=root.Get();state.VS=Code(shaders.vs);state.PS=Code(shaders.ps);
    state.BlendState.RenderTarget[0].RenderTargetWriteMask=D3D12_COLOR_WRITE_ENABLE_ALL;
    state.SampleMask=UINT_MAX;state.RasterizerState.FillMode=D3D12_FILL_MODE_SOLID;
    state.RasterizerState.CullMode=D3D12_CULL_MODE_NONE;state.RasterizerState.DepthClipEnable=TRUE;
    state.PrimitiveTopologyType=D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
    state.NumRenderTargets=1;state.RTVFormats[0]=targetFormat;state.SampleDesc.Count=1;
    if(FAILED(device->CreateGraphicsPipelineState(&state,IID_PPV_ARGS(&pipeline))))return fail("no pipeline for the eye format");
    // The interface pass is optional: without it By turns leaves the interface in the picture.
    if(!shaders.layer.empty()||!shaders.blood.empty()) {
        D3D12_GRAPHICS_PIPELINE_STATE_DESC layer=state;layer.PS=Code(shaders.layer);
        auto& blend=layer.BlendState.RenderTarget[0];
        blend.BlendEnable=TRUE;blend.SrcBlend=D3D12_BLEND_ONE;blend.DestBlend=D3D12_BLEND_SRC_ALPHA;blend.BlendOp=D3D12_BLEND_OP_ADD;
        blend.SrcBlendAlpha=D3D12_BLEND_ZERO;blend.DestBlendAlpha=D3D12_BLEND_ONE;blend.BlendOpAlpha=D3D12_BLEND_OP_ADD;
        blend.RenderTargetWriteMask=D3D12_COLOR_WRITE_ENABLE_RED|D3D12_COLOR_WRITE_ENABLE_GREEN|D3D12_COLOR_WRITE_ENABLE_BLUE;
        layer.RTVFormats[0]=UnormView(targetFormat);
        if(!shaders.layer.empty()&&FAILED(device->CreateGraphicsPipelineState(&layer,IID_PPV_ARGS(&layerPipeline))))layerPipeline.Reset();
        layer.PS=Code(shaders.plainLayer);
        if(shaders.plainLayer.empty()||FAILED(device->CreateGraphicsPipelineState(&layer,IID_PPV_ARGS(&plainLayerPipeline))))layerPipeline.Reset();   // both or neither
        if(!shaders.blood.empty()&&!shaders.bloodVs.empty()){
            const D3D12_INPUT_ELEMENT_DESC vertex{"POSITION",0,DXGI_FORMAT_R32G32B32_FLOAT,0,0,D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA,0};
            layer.InputLayout={&vertex,1};
            layer.VS=Code(shaders.bloodVs);layer.PS=Code(shaders.blood);
            if(FAILED(device->CreateGraphicsPipelineState(&layer,IID_PPV_ARGS(&bloodPipeline))))bloodPipeline.Reset();
        }
        if(!bloodPipeline&&log)log("Frame OpenXR: weapon stains unavailable");
    }
    if(!layerPipeline&&log)log("Frame OpenXR: by turns - laying the game's interface over each eye unavailable; it stays in the picture");
    // So is the rim (visor_tint.h): without it low life, low mana, guard strain and hits show nothing.
    if(!shaders.tint.empty()) {
        D3D12_GRAPHICS_PIPELINE_STATE_DESC tint=state;tint.PS=Code(shaders.tint);   // the eye's own format, as the turned eye's pass
        auto& blend=tint.BlendState.RenderTarget[0];
        blend.BlendEnable=TRUE;blend.SrcBlend=D3D12_BLEND_ONE;blend.DestBlend=D3D12_BLEND_SRC_ALPHA;blend.BlendOp=D3D12_BLEND_OP_ADD;
        blend.SrcBlendAlpha=D3D12_BLEND_ZERO;blend.DestBlendAlpha=D3D12_BLEND_ONE;blend.BlendOpAlpha=D3D12_BLEND_OP_ADD;
        blend.RenderTargetWriteMask=D3D12_COLOR_WRITE_ENABLE_RED|D3D12_COLOR_WRITE_ENABLE_GREEN|D3D12_COLOR_WRITE_ENABLE_BLUE;
        if(FAILED(device->CreateGraphicsPipelineState(&tint,IID_PPV_ARGS(&tintPipeline))))tintPipeline.Reset();
    }
    if(tintPipeline&&!shaders.tintFade.empty()) {
        D3D12_GRAPHICS_PIPELINE_STATE_DESC fade=state;fade.PS=Code(shaders.tintFade);
        if(FAILED(device->CreateGraphicsPipelineState(&fade,IID_PPV_ARGS(&fadePipeline))))fadePipeline.Reset();
    }
    // The death screen's look is optional too: without it the death screen is as the game draws it.
    if(log&&!shaders.lookErrors.empty())log(shaders.lookErrors.c_str());
    const auto lookFail=[&](const char* what,const char* step,HRESULT hr){
        if(log){char b[192];std::snprintf(b,sizeof b,"Frame OpenXR: %s unavailable (%s, 0x%08lX)",what,step,static_cast<unsigned long>(hr));log(b);}
    };
    if(!shaders.look.empty()&&!shaders.wholeVs.empty()) {
        D3D12_DESCRIPTOR_RANGE lookRange{D3D12_DESCRIPTOR_RANGE_TYPE_SRV,1,0,0,0};
        D3D12_ROOT_PARAMETER lookParameters[2]{};
        lookParameters[0].ParameterType=D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
        lookParameters[0].DescriptorTable={1,&lookRange};lookParameters[0].ShaderVisibility=D3D12_SHADER_VISIBILITY_PIXEL;
        lookParameters[1].ParameterType=D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
        lookParameters[1].Constants={0,0,LookConstants};lookParameters[1].ShaderVisibility=D3D12_SHADER_VISIBILITY_PIXEL;
        D3D12_ROOT_SIGNATURE_DESC lookDesc{};lookDesc.NumParameters=2;lookDesc.pParameters=lookParameters;
        ComPtr<ID3DBlob> lookSignature,lookErrors;
        if(SUCCEEDED(serialize(&lookDesc,D3D_ROOT_SIGNATURE_VERSION_1,&lookSignature,&lookErrors))&&
           SUCCEEDED(device->CreateRootSignature(0,lookSignature->GetBufferPointer(),lookSignature->GetBufferSize(),IID_PPV_ARGS(&lookRoot)))) {
            D3D12_GRAPHICS_PIPELINE_STATE_DESC look=state;look.pRootSignature=lookRoot.Get();look.VS=Code(shaders.wholeVs);look.PS=Code(shaders.look);
            look.BlendState.RenderTarget[0].RenderTargetWriteMask=D3D12_COLOR_WRITE_ENABLE_RED|D3D12_COLOR_WRITE_ENABLE_GREEN|D3D12_COLOR_WRITE_ENABLE_BLUE;
            look.RTVFormats[0]=UnormView(targetFormat);
            if(const HRESULT hr=device->CreateGraphicsPipelineState(&look,IID_PPV_ARGS(&lookPipeline));FAILED(hr)){
                lookPipeline.Reset();lookRoot.Reset();lookFail("the death screen's look","no pipeline",hr);
            }
        } else {lookRoot.Reset();lookFail("the death screen's look","no root signature",E_FAIL);}
    }
    // The kill moment's look is optional too: without it a boss's kill has its sound alone.
    if(!shaders.shock.empty()&&!shaders.wholeVs.empty()) {
        D3D12_DESCRIPTOR_RANGE shockRange{D3D12_DESCRIPTOR_RANGE_TYPE_SRV,1,0,0,0};
        D3D12_ROOT_PARAMETER shockParameters[2]{};
        shockParameters[0].ParameterType=D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
        shockParameters[0].DescriptorTable={1,&shockRange};shockParameters[0].ShaderVisibility=D3D12_SHADER_VISIBILITY_PIXEL;
        shockParameters[1].ParameterType=D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
        shockParameters[1].Constants={0,0,ShockConstants};shockParameters[1].ShaderVisibility=D3D12_SHADER_VISIBILITY_PIXEL;
        D3D12_ROOT_SIGNATURE_DESC shockDesc{};shockDesc.NumParameters=2;shockDesc.pParameters=shockParameters;
        shockDesc.NumStaticSamplers=1;shockDesc.pStaticSamplers=&sampler;
        ComPtr<ID3DBlob> shockSignature,shockErrors;
        if(SUCCEEDED(serialize(&shockDesc,D3D_ROOT_SIGNATURE_VERSION_1,&shockSignature,&shockErrors))&&
           SUCCEEDED(device->CreateRootSignature(0,shockSignature->GetBufferPointer(),shockSignature->GetBufferSize(),IID_PPV_ARGS(&shockRoot)))) {
            D3D12_GRAPHICS_PIPELINE_STATE_DESC shock=state;shock.pRootSignature=shockRoot.Get();shock.VS=Code(shaders.wholeVs);shock.PS=Code(shaders.shock);
            shock.BlendState.RenderTarget[0].RenderTargetWriteMask=D3D12_COLOR_WRITE_ENABLE_RED|D3D12_COLOR_WRITE_ENABLE_GREEN|D3D12_COLOR_WRITE_ENABLE_BLUE;
            shock.RTVFormats[0]=UnormView(targetFormat);
            if(const HRESULT hr=device->CreateGraphicsPipelineState(&shock,IID_PPV_ARGS(&shockPipeline));FAILED(hr)){
                shockPipeline.Reset();shockRoot.Reset();lookFail("the kill effect's gray world and wave","no pipeline",hr);
            }
        } else {shockRoot.Reset();lookFail("the kill effect's gray world and wave","no root signature",E_FAIL);}
    }
    D3D12_DESCRIPTOR_HEAP_DESC heap{};heap.Type=D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;heap.NumDescriptors=HeapDescriptors;heap.Flags=D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
    if(FAILED(device->CreateDescriptorHeap(&heap,IID_PPV_ARGS(&sourceHeap))))return fail("no descriptor heap");
    heap.Type=D3D12_DESCRIPTOR_HEAP_TYPE_RTV;heap.NumDescriptors=1;heap.Flags=D3D12_DESCRIPTOR_HEAP_FLAG_NONE;
    if(FAILED(device->CreateDescriptorHeap(&heap,IID_PPV_ARGS(&targetHeap))))return fail("no target heap");
    format=targetFormat;
    if(log)log("Frame OpenXR: eyes by turns - the eye not drawn is turned to each frame's head on the GPU");
    // The depth pass is optional: without it By turns draws pairs while the hero moves.
    const auto depthFail=[&](const char* why){
        depthRoot.Reset();depthPipeline.Reset();plainDepthPipeline.Reset();depthHeap.Reset();gridIndices.Reset();gridUpload.Reset();
        if(log){char b[160];std::snprintf(b,sizeof b,"Frame OpenXR: by turns - moving the eye with the scene depth unavailable (%s)",why);log(b);}
        return true;
    };
    errors.Reset();signature.Reset();
    if(shaders.depthVs.empty()||shaders.plainVs.empty()||shaders.depthPs.empty()){if(log&&!shaders.depthErrors.empty())log(shaders.depthErrors.c_str());return depthFail("shader compile failed");}
    D3D12_DESCRIPTOR_RANGE both{D3D12_DESCRIPTOR_RANGE_TYPE_SRV,GridDescriptors,0,0,0};   // a picture, its depth; this eye's own and its depth; the near blocks; the effects blocks
    D3D12_ROOT_PARAMETER depthParameters[2]{};
    depthParameters[0].ParameterType=D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
    depthParameters[0].DescriptorTable={1,&both};depthParameters[0].ShaderVisibility=D3D12_SHADER_VISIBILITY_ALL;
    depthParameters[1].ParameterType=D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
    depthParameters[1].Constants={0,0,DepthConstants};depthParameters[1].ShaderVisibility=D3D12_SHADER_VISIBILITY_ALL;
    D3D12_ROOT_SIGNATURE_DESC depthDesc=desc;depthDesc.pParameters=depthParameters;
    D3D12_STATIC_SAMPLER_DESC depthSampler=sampler;depthSampler.ShaderVisibility=D3D12_SHADER_VISIBILITY_ALL;depthDesc.pStaticSamplers=&depthSampler;
    if(FAILED(serialize(&depthDesc,D3D_ROOT_SIGNATURE_VERSION_1,&signature,&errors))||
       FAILED(device->CreateRootSignature(0,signature->GetBufferPointer(),signature->GetBufferSize(),IID_PPV_ARGS(&depthRoot))))
        return depthFail("no root signature");
    state.pRootSignature=depthRoot.Get();state.VS=Code(shaders.depthVs);state.PS=Code(shaders.depthPs);
    state.DepthStencilState.DepthEnable=TRUE;state.DepthStencilState.DepthWriteMask=D3D12_DEPTH_WRITE_MASK_ALL;
    state.DepthStencilState.DepthFunc=D3D12_COMPARISON_FUNC_GREATER;state.DSVFormat=DXGI_FORMAT_D32_FLOAT;
    if(FAILED(device->CreateGraphicsPipelineState(&state,IID_PPV_ARGS(&depthPipeline))))return depthFail("no pipeline");
    {
        auto plain=state;plain.VS=Code(shaders.plainVs);
        if(FAILED(device->CreateGraphicsPipelineState(&plain,IID_PPV_ARGS(&plainDepthPipeline))))return depthFail("no pipeline");
    }
    {   // a row of the grid's cells (GridVertex), copied to the GPU's own memory by the first Render that draws one
        D3D12_HEAP_PROPERTIES memory{};memory.Type=D3D12_HEAP_TYPE_UPLOAD;
        D3D12_RESOURCE_DESC buffer{};buffer.Dimension=D3D12_RESOURCE_DIMENSION_BUFFER;buffer.Width=GridIndexBytes;buffer.Height=1;
        buffer.DepthOrArraySize=buffer.MipLevels=1;buffer.SampleDesc.Count=1;buffer.Layout=D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
        void* mapped=nullptr;const D3D12_RANGE none{0,0};
        if(FAILED(device->CreateCommittedResource(&memory,D3D12_HEAP_FLAG_NONE,&buffer,D3D12_RESOURCE_STATE_GENERIC_READ,nullptr,IID_PPV_ARGS(&gridUpload)))||
           FAILED(gridUpload->Map(0,&none,&mapped)))return depthFail("no grid indices");
        auto* index=static_cast<uint16_t*>(mapped);
        for(UINT cell=0;cell<GridCells;++cell)for(const UINT corner:{0u,1u,2u,2u,1u,3u})*index++=uint16_t(cell*4+corner);
        gridUpload->Unmap(0,nullptr);
        memory.Type=D3D12_HEAP_TYPE_DEFAULT;
        if(FAILED(device->CreateCommittedResource(&memory,D3D12_HEAP_FLAG_NONE,&buffer,D3D12_RESOURCE_STATE_COMMON,nullptr,IID_PPV_ARGS(&gridIndices))))return depthFail("no grid indices");
        gridCopied=false;
    }
    {   // the turn where this eye's own grid drew nothing (Render): optional, without it the turn goes first and whole
        auto rest=state;rest.pRootSignature=root.Get();rest.VS=Code(shaders.vs);rest.PS=Code(shaders.ps);
        rest.DepthStencilState.DepthWriteMask=D3D12_DEPTH_WRITE_MASK_ZERO;
        rest.DepthStencilState.DepthFunc=D3D12_COMPARISON_FUNC_GREATER_EQUAL;   // its depth is 0: only where the grid's is still 0
        if(FAILED(device->CreateGraphicsPipelineState(&rest,IID_PPV_ARGS(&restPipeline))))restPipeline.Reset();
    }
    if(!shaders.adaptive.empty()){
        auto adaptive=state;adaptive.VS=Code(shaders.adaptive);
        if(FAILED(device->CreateGraphicsPipelineState(&adaptive,IID_PPV_ARGS(&adaptivePipeline))))adaptivePipeline.Reset();
    }
    if(!shaders.plainAdaptive.empty()){
        auto adaptive=state;adaptive.VS=Code(shaders.plainAdaptive);
        if(FAILED(device->CreateGraphicsPipelineState(&adaptive,IID_PPV_ARGS(&plainAdaptivePipeline))))plainAdaptivePipeline.Reset();
    }
    if(!shaders.mask.empty()){
        auto mask=state;mask.VS=Code(shaders.mask);mask.PS={};
        mask.BlendState.RenderTarget[0].RenderTargetWriteMask=0;
        if(FAILED(device->CreateGraphicsPipelineState(&mask,IID_PPV_ARGS(&maskPipeline))))maskPipeline.Reset();
    }
    heap.Type=D3D12_DESCRIPTOR_HEAP_TYPE_DSV;heap.NumDescriptors=2;   // this eye's grid's, the drawn eye's
    if(FAILED(device->CreateDescriptorHeap(&heap,IID_PPV_ARGS(&depthHeap))))return depthFail("no depth heap");
    if(log)log("Frame OpenXR: by turns - the eye not drawn can be moved with the scene depth");
    // The strips' pass is optional: without it they keep this eye's own picture as before.
    if(!shaders.holeVs.empty()&&!shaders.holePs.empty()) {
        D3D12_GRAPHICS_PIPELINE_STATE_DESC holes=state;holes.VS=Code(shaders.holeVs);holes.PS=Code(shaders.holePs);
        holes.DepthStencilState={};holes.DSVFormat=DXGI_FORMAT_UNKNOWN;
        if(FAILED(device->CreateGraphicsPipelineState(&holes,IID_PPV_ARGS(&holePipeline))))holePipeline.Reset();
    }
    else if(log&&!shaders.holeErrors.empty())log(shaders.holeErrors.c_str());
    if(!holePipeline&&log)log("Frame OpenXR: by turns - filling the strips beside near things unavailable; they keep the eye's own picture");
    // The rims' pass is optional: without it they stay with the void.
    if(!shaders.rimVs.empty()&&!shaders.rimPs.empty()) {
        D3D12_GRAPHICS_PIPELINE_STATE_DESC rim{};
        rim.pRootSignature=root.Get();rim.VS=Code(shaders.rimVs);rim.PS=Code(shaders.rimPs);
        rim.BlendState.RenderTarget[0].RenderTargetWriteMask=D3D12_COLOR_WRITE_ENABLE_ALL;
        rim.SampleMask=UINT_MAX;rim.RasterizerState=state.RasterizerState;
        rim.PrimitiveTopologyType=D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
        rim.NumRenderTargets=1;rim.RTVFormats[0]=DXGI_FORMAT_R32_FLOAT;rim.SampleDesc.Count=1;
        D3D12_DESCRIPTOR_HEAP_DESC targets{};targets.Type=D3D12_DESCRIPTOR_HEAP_TYPE_RTV;targets.NumDescriptors=UINT(rims.size());
        if(FAILED(device->CreateGraphicsPipelineState(&rim,IID_PPV_ARGS(&rimPipeline)))||
           FAILED(device->CreateDescriptorHeap(&targets,IID_PPV_ARGS(&rimTargets)))){rimPipeline.Reset();rimTargets.Reset();}
    }
    else if(log&&!shaders.rimErrors.empty())log(shaders.rimErrors.c_str());
    if(!rimPipeline&&log)log("Frame OpenXR: by turns - moving the rims round things against the void with them unavailable; they stay with the void");
    // The near passes are optional: without them "near things only" keeps none.
    const auto nearFail=[&](const char* why){
        nearRoot.Reset();reducePipeline.Reset();spreadPipeline.Reset();nearTargets.Reset();
        if(log){char b[192];std::snprintf(b,sizeof b,"Frame OpenXR: by turns - finding near things unavailable (%s); \"near things only\" keeps the drawn eye's picture",why);log(b);}
        return true;
    };
    errors.Reset();signature.Reset();
    if(shaders.nearVs.empty()||shaders.nearReduce.empty()||shaders.nearSpread.empty()) {
        if(log&&!shaders.nearErrors.empty())log(shaders.nearErrors.c_str());
        return nearFail("shader compile failed");
    }
    D3D12_ROOT_PARAMETER nearParameters[2]{};
    nearParameters[0]=parameters[0];nearParameters[1]=parameters[1];nearParameters[1].Constants={0,0,NearConstants};
    D3D12_ROOT_SIGNATURE_DESC nearDesc=desc;nearDesc.pParameters=nearParameters;
    if(FAILED(serialize(&nearDesc,D3D_ROOT_SIGNATURE_VERSION_1,&signature,&errors))||
       FAILED(device->CreateRootSignature(0,signature->GetBufferPointer(),signature->GetBufferSize(),IID_PPV_ARGS(&nearRoot))))
        return nearFail("no root signature");
    D3D12_GRAPHICS_PIPELINE_STATE_DESC nearState{};
    nearState.pRootSignature=nearRoot.Get();nearState.VS=Code(shaders.nearVs);nearState.PS=Code(shaders.nearReduce);
    nearState.BlendState.RenderTarget[0].RenderTargetWriteMask=D3D12_COLOR_WRITE_ENABLE_ALL;
    nearState.SampleMask=UINT_MAX;nearState.RasterizerState=state.RasterizerState;
    nearState.PrimitiveTopologyType=D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
    nearState.NumRenderTargets=1;nearState.RTVFormats[0]=DXGI_FORMAT_R32_FLOAT;nearState.SampleDesc.Count=1;
    if(FAILED(device->CreateGraphicsPipelineState(&nearState,IID_PPV_ARGS(&reducePipeline))))return nearFail("no pipeline");
    nearState.PS=Code(shaders.nearSpread);
    if(FAILED(device->CreateGraphicsPipelineState(&nearState,IID_PPV_ARGS(&spreadPipeline))))return nearFail("no pipeline");
    heap.Type=D3D12_DESCRIPTOR_HEAP_TYPE_RTV;heap.NumDescriptors=UINT(nears.size());
    if(FAILED(device->CreateDescriptorHeap(&heap,IID_PPV_ARGS(&nearTargets))))return nearFail("no target heap");
    // The effects pass is optional too: without it "effects" keeps none.
    if(shaders.effectsReduce.empty()) {
        if(log&&!shaders.effectsErrors.empty())log(shaders.effectsErrors.c_str());
        if(log)log("Frame OpenXR: by turns - finding the game's effects unavailable (shader compile failed)");
        return true;
    }
    nearState.PS=Code(shaders.effectsReduce);
    auto& larger=nearState.BlendState.RenderTarget[0];
    larger.BlendEnable=TRUE;larger.SrcBlend=larger.DestBlend=D3D12_BLEND_ONE;larger.BlendOp=D3D12_BLEND_OP_MAX;
    larger.SrcBlendAlpha=larger.DestBlendAlpha=D3D12_BLEND_ONE;larger.BlendOpAlpha=D3D12_BLEND_OP_MAX;
    heap.NumDescriptors=UINT(effects.size());
    if(FAILED(device->CreateGraphicsPipelineState(&nearState,IID_PPV_ARGS(&effectsPipeline)))||
       FAILED(device->CreateDescriptorHeap(&heap,IID_PPV_ARGS(&effectsTargets)))) {
        effectsPipeline.Reset();effectsTargets.Reset();
        if(log)log("Frame OpenXR: by turns - finding the game's effects unavailable (no pipeline)");
    }
    return true;
}
bool TurnWarp::Effects(ID3D12Device* device,ID3D12GraphicsCommandList* list,ID3D12Resource* const layer[2],const D3D12_RESOURCE_STATES states[2],int slot,float reach) {
    if(slot<0||slot>1||!EffectsReady()||!layer[0]||!layer[1])return false;
    effectsKept[slot]=false;
    const auto l=layer[0]->GetDesc();
    const UINT across=UINT((l.Width+TurnNearBlock-1)/TurnNearBlock),down=(l.Height+TurnNearBlock-1)/TurnNearBlock;
    const UINT rtvStep=device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
    if(effects[0]){const auto d=effects[0]->GetDesc();if(d.Width!=across||d.Height!=down)return false;}   // one size a session
    else {
        D3D12_HEAP_PROPERTIES heapProps{};heapProps.Type=D3D12_HEAP_TYPE_DEFAULT;
        D3D12_RESOURCE_DESC blocks{};blocks.Dimension=D3D12_RESOURCE_DIMENSION_TEXTURE2D;blocks.Width=across;blocks.Height=down;
        blocks.DepthOrArraySize=blocks.MipLevels=1;blocks.Format=DXGI_FORMAT_R32_FLOAT;blocks.SampleDesc.Count=1;blocks.Flags=D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
        auto rtv=effectsTargets->GetCPUDescriptorHandleForHeapStart();
        for(auto& e:effects) {
            if(FAILED(device->CreateCommittedResource(&heapProps,D3D12_HEAP_FLAG_NONE,&blocks,D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,nullptr,IID_PPV_ARGS(&e)))){effects={};return false;}
            device->CreateRenderTargetView(e.Get(),nullptr,rtv);rtv.ptr+=rtvStep;
        }
    }
    // this eye's four: the layer's two targets, the two between
    const UINT step=device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
    auto cpu=sourceHeap->GetCPUDescriptorHandleForHeapStart();auto gpu=sourceHeap->GetGPUDescriptorHandleForHeapStart();
    cpu.ptr+=SIZE_T(step)*(EffectsDescriptors+4*slot);gpu.ptr+=UINT64(step)*(EffectsDescriptors+4*slot);
    D3D12_SHADER_RESOURCE_VIEW_DESC srv{};srv.Format=DXGI_FORMAT_R16G16B16A16_FLOAT;srv.ViewDimension=D3D12_SRV_DIMENSION_TEXTURE2D;
    srv.Shader4ComponentMapping=D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;srv.Texture2D.MipLevels=1;
    D3D12_SHADER_RESOURCE_VIEW_DESC single=srv;single.Format=DXGI_FORMAT_R32_FLOAT;
    for(int k=0;k<4;++k){auto at=cpu;at.ptr+=SIZE_T(step)*k;device->CreateShaderResourceView(k<2?layer[k]:effects[k].Get(),k<2?&srv:&single,at);}
    constexpr auto readable=D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
    D3D12_RESOURCE_BARRIER in[2]{};UINT ins=0;
    for(int k=0;k<2;++k)if(!(states[k]&readable)) {
        auto& b=in[ins++];b.Type=D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
        b.Transition={layer[k],D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,states[k],readable};
    }
    if(ins)list->ResourceBarrier(ins,in);
    const auto target=[&](int k,bool writing) {
        D3D12_RESOURCE_BARRIER b{};b.Type=D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
        b.Transition={effects[k].Get(),D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,writing?readable:D3D12_RESOURCE_STATE_RENDER_TARGET,writing?D3D12_RESOURCE_STATE_RENDER_TARGET:readable};
        list->ResourceBarrier(1,&b);
        auto rtv=effectsTargets->GetCPUDescriptorHandleForHeapStart();rtv.ptr+=SIZE_T(rtvStep)*k;
        if(writing)list->OMSetRenderTargets(1,&rtv,FALSE,nullptr);
        return rtv;
    };
    const auto pass=[&](ID3D12PipelineState* pipelineState,int from,float x,float y) {
        list->SetPipelineState(pipelineState);
        auto table=gpu;table.ptr+=UINT64(step)*from;list->SetGraphicsRootDescriptorTable(0,table);
        uint32_t constants[NearConstants]{};
        const float values[8]={float(l.Width),float(l.Height),1,1,x,y,0,0};
        std::memcpy(constants,values,sizeof values);
        constants[8]=across;constants[9]=down;constants[10]=uint32_t(std::ceil(reach/TurnNearBlock));
        list->SetGraphicsRoot32BitConstants(1,NearConstants,constants,0);
        list->DrawInstanced(3,1,0,0);
    };
    list->SetGraphicsRootSignature(nearRoot.Get());
    ID3D12DescriptorHeap* heaps[]={sourceHeap.Get()};list->SetDescriptorHeaps(1,heaps);
    list->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    const D3D12_VIEWPORT viewport{0,0,float(across),float(down),0,1};const D3D12_RECT rect{0,0,LONG(across),LONG(down)};
    list->RSSetViewports(1,&viewport);list->RSSetScissorRects(1,&rect);
    // both targets' strongest into the first between, the larger kept
    const float none[4]{};
    list->ClearRenderTargetView(target(2,true),none,0,nullptr);
    pass(effectsPipeline.Get(),0,0,0);pass(effectsPipeline.Get(),1,0,0);
    target(2,false);
    // spread across into the second, then down into this eye's
    target(3,true);pass(spreadPipeline.Get(),2,1,0);target(3,false);
    target(slot,true);pass(spreadPipeline.Get(),3,0,1);target(slot,false);
    for(UINT k=0;k<ins;++k)std::swap(in[k].Transition.StateBefore,in[k].Transition.StateAfter);
    if(ins)list->ResourceBarrier(ins,in);
    effectsKept[slot]=true;
    return true;
}
bool TurnWarp::Fits(ID3D12Resource* source,ID3D12Resource* target) const {
    if(!pipeline||!source||!target)return false;
    const auto s=source->GetDesc(),t=target->GetDesc();
    return RenderTargetCompatible(s.Format,format)&&RenderTargetCompatible(t.Format,format)&&s.SampleDesc.Count==1&&t.SampleDesc.Count==1;
}
bool TurnWarp::Render(ID3D12Device* device,ID3D12GraphicsCommandList* list,ID3D12Resource* source,ID3D12Resource* target,
                      const std::array<float,9>& homography,int slot,const TurnDepth* depth,const TurnDepth* drawn,const TurnDrawnAreas* areas) {
    const bool indexed=quick;   // one answer for the whole pass: the index buffer is set for the draws that use it
    if(slot<0||slot>1||!Fits(source,target))return false;
    const auto t=target->GetDesc();
    D3D12_SHADER_RESOURCE_VIEW_DESC srv{};srv.Format=format;srv.ViewDimension=D3D12_SRV_DIMENSION_TEXTURE2D;
    srv.Shader4ComponentMapping=D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;srv.Texture2D.MipLevels=1;
    auto source0=sourceHeap->GetCPUDescriptorHandleForHeapStart();
    auto sourceGpu=sourceHeap->GetGPUDescriptorHandleForHeapStart();
    const UINT step=device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
    source0.ptr+=SIZE_T(step)*SlotDescriptors*slot;sourceGpu.ptr+=UINT64(step)*SlotDescriptors*slot;
    device->CreateShaderResourceView(source,&srv,source0);
    D3D12_RENDER_TARGET_VIEW_DESC rtv{};rtv.Format=format;rtv.ViewDimension=D3D12_RTV_DIMENSION_TEXTURE2D;
    const auto rtvHandle=targetHeap->GetCPUDescriptorHandleForHeapStart();
    device->CreateRenderTargetView(target,&rtv,rtvHandle);
    ID3D12DescriptorHeap* heaps[]={sourceHeap.Get()};list->SetDescriptorHeaps(1,heaps);
    float rows[TurnConstants]{};
    for(int r=0;r<3;++r)for(int c=0;c<3;++c)rows[r*4+c]=homography[r*3+c];
    rows[12]=sharp?1.f:0.f;
    const auto within=AreaReadEdges(areas?areas->own:DrawnArea{},t,1e6f);
    rows[3]=within[0];rows[7]=within[1];rows[14]=within[2];rows[15]=within[3];rows[11]=areas?areas->own.Corner():0;
    static_assert(TurnConstants>=24);
    const bool rounded=areas&&areas->view.corner>0&&t.Width>=64&&t.Height>=64;
    if(rounded){
        const auto bounds=AreaRect(&areas->view,t);
        rows[16]=float(bounds.left)/t.Width;rows[17]=float(bounds.top)/t.Height;
        rows[18]=float(bounds.right)/t.Width;rows[19]=float(bounds.bottom)/t.Height;
        // Stay outside the 24-step staircase, allowing two pixels of rounding.
        const float fraction=.23f*areas->view.Corner();
        rows[20]=std::max(0.f,(rows[18]-rows[16])*fraction-2.f/t.Width);
        rows[21]=std::max(0.f,(rows[19]-rows[17])*fraction-2.f/t.Height);
    }
    const D3D12_VIEWPORT viewport{0,0,float(t.Width),float(t.Height),0,1};const D3D12_RECT rect=AreaRect(areas?&areas->view:nullptr,t);
    if(areas&&!areas->view.Whole()) {   // a target used again: no older picture outside the drawn area written now
        const float black[4]={0,0,0,1};list->ClearRenderTargetView(rtvHandle,black,0,nullptr);
    }
    list->RSSetViewports(1,&viewport);list->RSSetScissorRects(1,&rect);
    list->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    // The round corners of this eye's area now: black, and in each grid's depth below the nearest there is, so neither
    // grid writes there and Fill takes them as covered.
    static thread_local CornerCache<D3D12_RECT> cache;
    const auto& corners=cache.Get(areas?areas->view:DrawnArea{},0,0,float(t.Width),float(t.Height));
    const auto& cornerRects=corners.rects;
    // The turn. rest: that eye's own grid's depth, for only what the grid left (its corners are already as the
    // clear left them: black, and past that depth); null: the whole area, before any grid.
    const auto turn=[&](const D3D12_CPU_DESCRIPTOR_HANDLE* rest) {
        list->SetGraphicsRootSignature(root.Get());
        list->SetGraphicsRootDescriptorTable(0,sourceGpu);
        list->SetGraphicsRoot32BitConstants(1,TurnConstants,rows,0);
        list->OMSetRenderTargets(1,&rtvHandle,FALSE,rest);
        list->SetPipelineState(rest?restPipeline.Get():pipeline.Get());
        list->DrawInstanced(rounded?18:3,1,rounded?3:0,0);
        if(!rest)ClearInParts(corners.count,[&](int first,int count) {
            const float black[4]={0,0,0,1};list->ClearRenderTargetView(rtvHandle,black,UINT(count),cornerRects.data()+first);
        });
        return true;
    };
    const auto usable=[](const TurnDepth* d){return d&&d->depth&&d->nearPlane>0;};
    const bool other=usable(drawn)&&drawn->image&&Fits(drawn->image,target);
    if(!depthPipeline||(!usable(depth)&&!other))return turn(nullptr);
    // The grids over what the turn draws: each its own depth test (this eye's
    // stays readable for the drawn eye's), and this eye's own picture as its
    // grid left it, for the drawn eye's to keep (TurnDepth::keep).
    if(depthTarget){const auto d=depthTarget->GetDesc();if(d.Width!=t.Width||d.Height!=t.Height)return turn(nullptr);}   // one size a session
    else {
        D3D12_HEAP_PROPERTIES heapProps{};heapProps.Type=D3D12_HEAP_TYPE_DEFAULT;
        D3D12_RESOURCE_DESC d{};d.Dimension=D3D12_RESOURCE_DIMENSION_TEXTURE2D;d.Width=t.Width;d.Height=t.Height;
        d.DepthOrArraySize=d.MipLevels=1;d.Format=DXGI_FORMAT_R32_TYPELESS;d.SampleDesc.Count=1;d.Flags=D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL;
        D3D12_CLEAR_VALUE clear{};clear.Format=DXGI_FORMAT_D32_FLOAT;clear.DepthStencil.Depth=0;
        D3D12_RESOURCE_DESC picture=d;picture.Format=format;picture.Flags=D3D12_RESOURCE_FLAG_NONE;
        if(FAILED(device->CreateCommittedResource(&heapProps,D3D12_HEAP_FLAG_NONE,&d,D3D12_RESOURCE_STATE_DEPTH_WRITE,&clear,IID_PPV_ARGS(&depthTarget)))||
           FAILED(device->CreateCommittedResource(&heapProps,D3D12_HEAP_FLAG_NONE,&d,D3D12_RESOURCE_STATE_DEPTH_WRITE,&clear,IID_PPV_ARGS(&drawnDepthTarget)))||
           FAILED(device->CreateCommittedResource(&heapProps,D3D12_HEAP_FLAG_NONE,&picture,D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,nullptr,IID_PPV_ARGS(&ownTurned)))) {
            depthTarget.Reset();drawnDepthTarget.Reset();ownTurned.Reset();return turn(nullptr);
        }
        D3D12_DEPTH_STENCIL_VIEW_DESC dsv{};dsv.Format=DXGI_FORMAT_D32_FLOAT;dsv.ViewDimension=D3D12_DSV_DIMENSION_TEXTURE2D;
        auto handle=depthHeap->GetCPUDescriptorHandleForHeapStart();
        device->CreateDepthStencilView(depthTarget.Get(),&dsv,handle);
        handle.ptr+=device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_DSV);
        device->CreateDepthStencilView(drawnDepthTarget.Get(),&dsv,handle);
        // TurnDepth::keepNear's blocks: the drawn eye's, this eye's, one between
        if(NearReady()) {
            D3D12_RESOURCE_DESC blocks=d;blocks.Width=(t.Width+TurnNearBlock-1)/TurnNearBlock;blocks.Height=(t.Height+TurnNearBlock-1)/TurnNearBlock;
            blocks.Format=DXGI_FORMAT_R32_FLOAT;blocks.Flags=D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
            auto rtv=nearTargets->GetCPUDescriptorHandleForHeapStart();
            for(auto& n:nears) {
                if(FAILED(device->CreateCommittedResource(&heapProps,D3D12_HEAP_FLAG_NONE,&blocks,D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,nullptr,IID_PPV_ARGS(&n)))){nears={};break;}
                device->CreateRenderTargetView(n.Get(),nullptr,rtv);rtv.ptr+=device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
            }
        }
    }
    // This eye's own grid covers nearly all the turn would draw, so with one the turn comes after it, for the void
    // and the rest it left: each pixel is read (Sharp, nine reads) once, not twice. Not quick: first and whole.
    const bool after=indexed&&usable(depth)&&restPipeline;
    if(!after)turn(nullptr);
    if(indexed&&!gridCopied) {
        list->CopyBufferRegion(gridIndices.Get(),0,gridUpload.Get(),0,GridIndexBytes);   // promoted to COPY_DEST by it
        D3D12_RESOURCE_BARRIER b{};b.Type=D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
        b.Transition={gridIndices.Get(),D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,D3D12_RESOURCE_STATE_COPY_DEST,D3D12_RESOURCE_STATE_INDEX_BUFFER};
        list->ResourceBarrier(1,&b);gridCopied=true;   // decays after this list; promoted to INDEX_BUFFER by the next
    }
    if(indexed) {
        const D3D12_INDEX_BUFFER_VIEW indices{gridIndices->GetGPUVirtualAddress(),GridIndexBytes,DXGI_FORMAT_R16_UINT};
        list->IASetIndexBuffer(&indices);
    }
    ID3D12PipelineState* const evenGrid=indexed?depthPipeline.Get():plainDepthPipeline.Get();
    ID3D12PipelineState* const adaptiveGrid=indexed?adaptivePipeline.Get():plainAdaptivePipeline.Get();
    // `rows` rows of `cells` cells, in each of `layers` layers.
    const auto drawCells=[&](UINT cells,UINT rows,UINT layers) {
        if(indexed)list->DrawIndexedInstanced(6*cells,rows*layers,0,0,0);
        else list->DrawInstanced(6*cells*rows,layers,0,0);
    };
    const auto dsvHandle=[&](int k){auto h=depthHeap->GetCPUDescriptorHandleForHeapStart();h.ptr+=SIZE_T(device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_DSV))*k;return h;};
    const auto tangents=[](const math::Fov& f,float* out){out[0]=std::tan(f.left);out[1]=std::tan(f.right);out[2]=std::tan(f.down);out[3]=std::tan(f.up);};
    const uint32_t across=(uint32_t(t.Width)+TurnGridStep-1)/TurnGridStep,down=(t.Height+TurnGridStep-1)/TurnGridStep;
    const uint32_t blocksAcross=(uint32_t(t.Width)+TurnNearBlock-1)/TurnNearBlock,blocksDown=(t.Height+TurnNearBlock-1)/TurnNearBlock;
    const auto descriptor=[&](int at){auto view=source0;view.ptr+=SIZE_T(step)*at;return view;};
    D3D12_SHADER_RESOURCE_VIEW_DESC single=srv;single.Format=DXGI_FORMAT_R32_FLOAT;
    // the drawn eye's: how many target pixels a step in its depth parts by, seen from `apart` away
    const auto edgeScale=[&](const TurnDepth& d){return d.apart>0?float(t.Width)/(std::tan(d.nowFov.right)-std::tan(d.nowFov.left))*d.apart/d.nearPlane:0.f;};
    // One grid: its picture and depth into the table at `at` (0 this eye's,
    // GridDescriptors the drawn eye's), over its own depth test `k`; `keep`:
    // this eye's own picture and depth as its grid left them, at at + 2 and
    // 3; `nearOnly`: only within reach of near things, their blocks at 4 and 5;
    // `effectsOn`: also where the game's effects are, their blocks at 6 and 7.
    const auto grid=[&](const TurnDepth& d,ID3D12Resource* image,int at,int k,bool keep,bool nearOnly,bool effectsOn) {
        if(at)device->CreateShaderResourceView(image,&srv,descriptor(at));
        D3D12_SHADER_RESOURCE_VIEW_DESC depthView=srv;depthView.Format=d.format;
        device->CreateShaderResourceView(d.depth,&depthView,descriptor(at+1));
        device->CreateShaderResourceView(keep?ownTurned.Get():nullptr,&srv,descriptor(at+2));   // none: never read
        device->CreateShaderResourceView(keep?depthTarget.Get():nullptr,&single,descriptor(at+3));
        for(int n=0;n<2;++n)device->CreateShaderResourceView(nearOnly?nears[n].Get():nullptr,&single,descriptor(at+4+n));
        for(int n=0;n<2;++n) {   // the drawn eye's, this eye's
            const int eye=n?slot:slot^1;
            device->CreateShaderResourceView(effectsOn&&effectsKept[eye]?effects[eye].Get():nullptr,&single,descriptor(at+6+n));
        }
        list->SetGraphicsRootSignature(depthRoot.Get());
        list->SetPipelineState(evenGrid);
        auto table=sourceGpu;table.ptr+=UINT64(step)*at;
        list->SetGraphicsRootDescriptorTable(0,table);
        const auto dsv=dsvHandle(k);
        list->OMSetRenderTargets(1,&rtvHandle,FALSE,&dsv);
        list->ClearDepthStencilView(dsv,D3D12_CLEAR_FLAG_DEPTH,0,0,0,nullptr);   // each grid over the last whole
        if(areas&&areas->drawMask&&maskPipeline&&corners.count){
            static_assert(CornerRows==24&&DepthConstants>=56);
            const uint32_t bounds[]={UINT(rect.left),UINT(rect.top),UINT(rect.right),UINT(rect.bottom)};
            const float scale[]={2.f/t.Width,-2.f/t.Height,0,0};
            list->SetPipelineState(maskPipeline.Get());
            list->SetGraphicsRoot32BitConstants(1,4,bounds,0);
            list->SetGraphicsRoot32BitConstants(1,4,scale,4);
            list->SetGraphicsRoot32BitConstants(1,48,corners.steps.data(),8);
            list->DrawInstanced(24*CornerRows,1,0,0);
            list->SetPipelineState(evenGrid);
        }else ClearInParts(corners.count,[&](int first,int count){list->ClearDepthStencilView(dsv,D3D12_CLEAR_FLAG_DEPTH,1,0,UINT(count),cornerRects.data()+first);});
        uint32_t constants[DepthConstants]{};float values[24]{};
        std::memcpy(values,d.move.data(),sizeof(float)*12);
        tangents(d.drawnFov,values+12);tangents(d.nowFov,values+16);
        values[20]=d.nearPlane;values[21]=d.scale[0];values[22]=d.scale[1];
        const auto areaEdges=AreaReadEdges(areas?(at?areas->drawn:areas->own):DrawnArea{},t,1);
        values[23]=areaEdges[0];
        std::memcpy(constants,values,sizeof values);constants[24]=across;constants[25]=down;constants[26]=sharp?1:0;
        const float corner=areas?(at?areas->drawn:areas->own).Corner():0;std::memcpy(constants+27,&corner,sizeof corner);
        const bool carries=d.reach[1]>d.reach[0]&&d.reach[0]>0;
        float carried[16]{};
        std::memcpy(carried,carries?d.carry.data():d.move.data(),sizeof(float)*12);
        if(carries){carried[12]=d.reach[0];carried[13]=d.reach[1];}
        if(at)carried[14]=edgeScale(d);
        carried[15]=areaEdges[1];
        std::memcpy(constants+28,carried,sizeof carried);
        // its parallax a step in the depth buffer (near plane / distance = depth * near plane / Ahead)
        const auto blocks=effectsOn?effects[0]->GetDesc():D3D12_RESOURCE_DESC{};
        const float same[12]={keep?carried[14]*d.nearPlane/Ahead:0,d.keep,nearOnly?d.keepNear:0,areaEdges[2],
                              float(t.Width)/TurnNearBlock,float(t.Height)/TurnNearBlock,1.f/TurnNearBlock,1.f/TurnNearBlock,
                              float(blocks.Width),float(blocks.Height),effectsOn?d.keepEffects:0,areaEdges[3]};
        std::memcpy(constants+44,same,sizeof same);
        const UINT layers=carried[14]>0?2:1;
        if(!areas||!areas->adaptiveGrid||!adaptiveGrid||t.Width<256||t.Height<256){
            list->SetGraphicsRoot32BitConstants(1,56,constants,0);
            drawCells(across,down,layers);
            return;
        }
        // Invert GridUV to trim the source rectangle before submission.
        // Round outward and leave exact curve rejection to Undrawn.
        const GridAxis x(UINT(t.Width)),y(t.Height);
        constants[24]=2*x.half;constants[25]=2*y.half;
        constants[56]=x.inner|(x.middle<<16);constants[57]=y.inner|(y.middle<<16);
        list->SetPipelineState(adaptiveGrid);
        list->SetGraphicsRoot32BitConstants(1,58,constants,0);
        const float left=std::max(0.f,areaEdges[0]),top=std::max(0.f,areaEdges[1]);
        const float right=std::min(1.f,areaEdges[2]),bottom=std::min(1.f,areaEdges[3]);
        const UINT first=y.Floor(top),last=y.Ceil(bottom);
        if(last<=first)return;   // no source left: the difference would wrap round to a huge draw
        const float cy=(top+bottom)*.5f,ry=(bottom-top)*.5f*corner;
        const UINT bands=corner>0?5:1;
        for(UINT b=0;b<bands;++b){
            const UINT begin=first+(last-first)*b/bands,end=first+(last-first)*(b+1)/bands;
            if(end<=begin)continue;
            float trim=0;
            if(ry>0){
                const float nearest=std::max({0.f,cy-y.UV(end),y.UV(begin)-cy});
                const float q=std::clamp((nearest-(bottom-top)*.5f+ry)/ry,0.f,1.f);
                trim=(right-left)*.5f*corner*(1-std::sqrt(1-q*q));
            }
            const UINT start=x.Floor(left+trim),stop=x.Ceil(right-trim);
            if(stop<=start)continue;
            const UINT band[]={start|(begin<<16),indexed?end-begin:stop-start};
            list->SetGraphicsRoot32BitConstants(1,2,band,58);
            drawCells(stop-start,end-begin,layers);
        }
    };
    // The nearest depth within `reach` target pixels of each block, from
    // `input` (at in the slot) into nears[out]: a block each, spread across
    // then down through the one between.
    const auto nearBlocks=[&](int input,int out,float drawnX,float drawnY,float reach) {
        const UINT rtvStep=device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
        const auto pass=[&](ID3D12PipelineState* pipelineState,int from,int to,float x,float y) {
            D3D12_RESOURCE_BARRIER b{};b.Type=D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
            b.Transition={nears[to].Get(),D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,D3D12_RESOURCE_STATE_RENDER_TARGET};
            list->ResourceBarrier(1,&b);
            auto rtv=nearTargets->GetCPUDescriptorHandleForHeapStart();rtv.ptr+=SIZE_T(rtvStep)*to;
            list->OMSetRenderTargets(1,&rtv,FALSE,nullptr);
            list->SetPipelineState(pipelineState);
            auto table=sourceGpu;table.ptr+=UINT64(step)*from;list->SetGraphicsRootDescriptorTable(0,table);
            uint32_t constants[NearConstants]{};
            const float values[8]={float(t.Width),float(t.Height),drawnX,drawnY,x,y,0,0};
            std::memcpy(constants,values,sizeof values);
            constants[8]=blocksAcross;constants[9]=blocksDown;constants[10]=uint32_t(std::ceil(reach/TurnNearBlock));
            list->SetGraphicsRoot32BitConstants(1,NearConstants,constants,0);
            list->DrawInstanced(3,1,0,0);
            std::swap(b.Transition.StateBefore,b.Transition.StateAfter);list->ResourceBarrier(1,&b);
        };
        const int between=2*GridDescriptors,outAt=GridDescriptors+4+out;   // the drawn eye's table holds nears[0], [1]
        pass(reducePipeline.Get(),input,out,0,0);
        pass(spreadPipeline.Get(),outAt,2,1,0);
        pass(spreadPipeline.Get(),between,out,0,1);
    };
    // Each depth with the void round things taken as theirs (TurnRimPixels),
    // this eye's own into rims[0], the drawn eye's into rims[1]; everything
    // after reads those. A depth of another size than the first keeps its own.
    TurnDepth ownRimmed,drawnRimmed;
    if(rimsOn&&rimPipeline) {
        const auto readable=D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE|D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE;
        const UINT rtvStep=device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
        const int rims0=int(RimDescriptors+2*slot)-int(SlotDescriptors*slot);   // this eye's two, from the slot's start
        const auto rimmed=[&](const TurnDepth* d,int n,TurnDepth& out)->const TurnDepth* {
            const auto size=d->depth->GetDesc();
            auto rtv=rimTargets->GetCPUDescriptorHandleForHeapStart();rtv.ptr+=SIZE_T(rtvStep)*n;
            if(rims[n]){const auto r=rims[n]->GetDesc();if(r.Width!=size.Width||r.Height!=size.Height)return d;}   // one size a session
            else {
                D3D12_HEAP_PROPERTIES heapProps{};heapProps.Type=D3D12_HEAP_TYPE_DEFAULT;
                D3D12_RESOURCE_DESC r{};r.Dimension=D3D12_RESOURCE_DIMENSION_TEXTURE2D;r.Width=size.Width;r.Height=size.Height;
                r.DepthOrArraySize=r.MipLevels=1;r.Format=DXGI_FORMAT_R32_FLOAT;r.SampleDesc.Count=1;r.Flags=D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
                if(FAILED(device->CreateCommittedResource(&heapProps,D3D12_HEAP_FLAG_NONE,&r,readable,nullptr,IID_PPV_ARGS(&rims[n])))){rims[n].Reset();return d;}
                device->CreateRenderTargetView(rims[n].Get(),nullptr,rtv);
            }
            D3D12_SHADER_RESOURCE_VIEW_DESC depthView=srv;depthView.Format=d->format;
            device->CreateShaderResourceView(d->depth,&depthView,descriptor(rims0+n));
            D3D12_RESOURCE_BARRIER b{};b.Type=D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
            b.Transition={rims[n].Get(),D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,readable,D3D12_RESOURCE_STATE_RENDER_TARGET};
            list->ResourceBarrier(1,&b);
            list->OMSetRenderTargets(1,&rtv,FALSE,nullptr);
            const D3D12_VIEWPORT whole{0,0,float(size.Width),float(size.Height),0,1};const D3D12_RECT wholeRect{0,0,LONG(size.Width),LONG(size.Height)};
            list->RSSetViewports(1,&whole);list->RSSetScissorRects(1,&wholeRect);
            list->SetGraphicsRootSignature(root.Get());list->SetPipelineState(rimPipeline.Get());
            auto table=sourceGpu;table.ptr+=UINT64(step)*(rims0+n);list->SetGraphicsRootDescriptorTable(0,table);
            list->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);list->DrawInstanced(3,1,0,0);
            std::swap(b.Transition.StateBefore,b.Transition.StateAfter);list->ResourceBarrier(1,&b);
            out=*d;out.depth=rims[n].Get();out.format=DXGI_FORMAT_R32_FLOAT;
            return &out;
        };
        if(usable(depth))depth=rimmed(depth,0,ownRimmed);
        if(other)drawn=rimmed(drawn,1,drawnRimmed);
        list->RSSetViewports(1,&viewport);list->RSSetScissorRects(1,&rect);
    }
    const bool own=usable(depth);
    if(own)grid(*depth,source,0,0,false,false,false);
    if(after){const auto left=dsvHandle(0);turn(&left);}
    if(other) {
        // Where this eye's own picture shows the same surface as the drawn
        // eye's, it stays: seen from this eye, a frame old. With keepNear only
        // round near things; without the passes for that, nowhere. With
        // keepEffects (also) where the game's effects are, as far as either
        // eye's were found.
        const bool nearOnly=drawn->keepNear>0&&NearReady()&&nears[0];
        const bool effectsOn=drawn->keepEffects>0&&EffectsReady()&&effects[0]&&(effectsKept[0]||effectsKept[1]);
        const bool somewhere=drawn->keepNear<=0&&drawn->keepEffects<=0||nearOnly||effectsOn;   // everywhere, or where these say
        const bool keep=own&&drawn->keep>0&&drawn->apart>0&&somewhere;
        D3D12_RESOURCE_BARRIER b[3]{};
        for(auto& x:b){x.Type=D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;x.Transition.Subresource=D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;}
        b[0].Transition={target,D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,D3D12_RESOURCE_STATE_RENDER_TARGET,D3D12_RESOURCE_STATE_COPY_SOURCE};
        b[1].Transition={ownTurned.Get(),D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,D3D12_RESOURCE_STATE_COPY_DEST};
        b[2].Transition={depthTarget.Get(),D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,D3D12_RESOURCE_STATE_DEPTH_WRITE,D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE};
        if(keep) {
            list->ResourceBarrier(2,b);list->CopyResource(ownTurned.Get(),target);
            for(int k=0;k<2;++k)std::swap(b[k].Transition.StateBefore,b[k].Transition.StateAfter);
            list->ResourceBarrier(3,b);   // the target back, the copy readable, this eye's depth readable
        }
        if(keep&&nearOnly) {
            // the drawn eye's depth (its grid's table) and this eye's grid's depth as SRVs, the blocks' too
            const int at=GridDescriptors;
            D3D12_SHADER_RESOURCE_VIEW_DESC depthView=srv;depthView.Format=drawn->format;
            device->CreateShaderResourceView(drawn->depth,&depthView,descriptor(at+1));
            device->CreateShaderResourceView(depthTarget.Get(),&single,descriptor(at+3));
            for(int n=0;n<2;++n)device->CreateShaderResourceView(nears[n].Get(),&single,descriptor(at+4+n));
            device->CreateShaderResourceView(nears[2].Get(),&single,descriptor(2*GridDescriptors));
            list->SetGraphicsRootSignature(nearRoot.Get());
            const D3D12_VIEWPORT blocks{0,0,float(blocksAcross),float(blocksDown),0,1};const D3D12_RECT blockRect{0,0,LONG(blocksAcross),LONG(blocksDown)};
            list->RSSetViewports(1,&blocks);list->RSSetScissorRects(1,&blockRect);
            nearBlocks(at+1,0,drawn->scale[0],drawn->scale[1],drawn->keepReach);   // as the drawn eye saw them
            nearBlocks(at+3,1,1,1,drawn->keepReach);                               // as this eye did
            list->RSSetViewports(1,&viewport);list->RSSetScissorRects(1,&rect);
        }
        grid(*drawn,drawn->image,GridDescriptors,1,keep,keep&&nearOnly,keep&&effectsOn);
        if(keep){std::swap(b[2].Transition.StateBefore,b[2].Transition.StateAfter);list->ResourceBarrier(1,b+2);}
        // The strips the drawn eye's picture did not reach: what this eye's
        // own picture left there, unless it is something nearer since gone.
        if(fill&&own&&holePipeline&&drawn->apart>0) {
            D3D12_RESOURCE_BARRIER r[4]{};
            for(auto& x:r){x.Type=D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;x.Transition.Subresource=D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;}
            r[0].Transition={target,D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,D3D12_RESOURCE_STATE_RENDER_TARGET,D3D12_RESOURCE_STATE_COPY_SOURCE};
            r[1].Transition={ownTurned.Get(),D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,D3D12_RESOURCE_STATE_COPY_DEST};
            r[2].Transition={depthTarget.Get(),D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,D3D12_RESOURCE_STATE_DEPTH_WRITE,D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE};
            r[3].Transition={drawnDepthTarget.Get(),D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,D3D12_RESOURCE_STATE_DEPTH_WRITE,D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE};
            list->ResourceBarrier(2,r);list->CopyResource(ownTurned.Get(),target);   // the picture so far, to read beside the strips
            for(int k=0;k<2;++k)std::swap(r[k].Transition.StateBefore,r[k].Transition.StateAfter);
            list->ResourceBarrier(4,r);   // the target back, the copy readable, both grids' depth readable
            const int holes=int(HoleDescriptors+GridDescriptors*slot)-int(SlotDescriptors*slot);   // this eye's table, from the slot's start
            device->CreateShaderResourceView(ownTurned.Get(),&srv,descriptor(holes));
            device->CreateShaderResourceView(drawnDepthTarget.Get(),&single,descriptor(holes+1));
            device->CreateShaderResourceView(depthTarget.Get(),&single,descriptor(holes+2));
            for(int n=3;n<int(GridDescriptors);++n)device->CreateShaderResourceView(nullptr,&single,descriptor(holes+n));
            list->SetGraphicsRootSignature(depthRoot.Get());list->SetPipelineState(holePipeline.Get());
            auto table=sourceGpu;table.ptr+=UINT64(step)*holes;list->SetGraphicsRootDescriptorTable(0,table);
            const float reach[4]={std::max(16.f,HoleReach*float(t.Width)/4096),edgeScale(*drawn)*drawn->nearPlane/Ahead,TurnEdgePixels,areas&&!areas->drawn.Whole()?1.f:0.f};
            list->SetGraphicsRoot32BitConstants(1,4,reach,0);
            list->OMSetRenderTargets(1,&rtvHandle,FALSE,nullptr);
            list->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);list->DrawInstanced(3,1,0,0);
            for(auto& x:r)std::swap(x.Transition.StateBefore,x.Transition.StateAfter);
            list->ResourceBarrier(2,r+2);   // both grids' depth back to be written
        }
    }
    return true;
}
bool TurnWarp::Look(ID3D12Device* device,ID3D12GraphicsCommandList* list,ID3D12Resource* picture,ID3D12Resource* target,
                    const std::array<float,LookConstants>& look,int at) {
    if(!lookPipeline||!lookRoot||!picture||!target||at<0||at>3)return false;
    const auto p=picture->GetDesc(),t=target->GetDesc();const auto view=UnormView(format);
    if(!RenderTargetCompatible(p.Format,view)||!RenderTargetCompatible(t.Format,view)||p.Width!=t.Width||p.Height!=t.Height||
       p.SampleDesc.Count!=1||t.SampleDesc.Count!=1)return false;
    D3D12_SHADER_RESOURCE_VIEW_DESC srv{};srv.Format=view;srv.ViewDimension=D3D12_SRV_DIMENSION_TEXTURE2D;
    srv.Shader4ComponentMapping=D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;srv.Texture2D.MipLevels=1;
    const UINT step=device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
    auto cpu=sourceHeap->GetCPUDescriptorHandleForHeapStart();auto gpu=sourceHeap->GetGPUDescriptorHandleForHeapStart();
    cpu.ptr+=SIZE_T(step)*(LookDescriptors+at);gpu.ptr+=UINT64(step)*(LookDescriptors+at);
    device->CreateShaderResourceView(picture,&srv,cpu);
    D3D12_RENDER_TARGET_VIEW_DESC rtv{};rtv.Format=view;rtv.ViewDimension=D3D12_RTV_DIMENSION_TEXTURE2D;
    const auto rtvHandle=targetHeap->GetCPUDescriptorHandleForHeapStart();
    device->CreateRenderTargetView(target,&rtv,rtvHandle);
    list->SetGraphicsRootSignature(lookRoot.Get());
    ID3D12DescriptorHeap* heaps[]={sourceHeap.Get()};list->SetDescriptorHeaps(1,heaps);
    list->SetGraphicsRootDescriptorTable(0,gpu);
    list->SetGraphicsRoot32BitConstants(1,LookConstants,look.data(),0);
    list->OMSetRenderTargets(1,&rtvHandle,FALSE,nullptr);
    const D3D12_VIEWPORT viewport{0,0,float(t.Width),float(t.Height),0,1};const D3D12_RECT rect{0,0,LONG(t.Width),LONG(t.Height)};
    list->RSSetViewports(1,&viewport);list->RSSetScissorRects(1,&rect);
    list->SetPipelineState(lookPipeline.Get());
    list->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);list->DrawInstanced(3,1,0,0);
    return true;
}
bool TurnWarp::Shock(ID3D12Device* device,ID3D12GraphicsCommandList* list,ID3D12Resource* picture,ID3D12Resource* target,
                    const std::array<float,ShockConstants>& shock,int at) {
    if(!shockPipeline||!shockRoot||!picture||!target||at<0||at>3)return false;
    const auto p=picture->GetDesc(),t=target->GetDesc();const auto view=UnormView(format);
    if(!RenderTargetCompatible(p.Format,view)||!RenderTargetCompatible(t.Format,view)||p.Width!=t.Width||p.Height!=t.Height||
       p.SampleDesc.Count!=1||t.SampleDesc.Count!=1)return false;
    D3D12_SHADER_RESOURCE_VIEW_DESC srv{};srv.Format=view;srv.ViewDimension=D3D12_SRV_DIMENSION_TEXTURE2D;
    srv.Shader4ComponentMapping=D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;srv.Texture2D.MipLevels=1;
    const UINT step=device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
    auto cpu=sourceHeap->GetCPUDescriptorHandleForHeapStart();auto gpu=sourceHeap->GetGPUDescriptorHandleForHeapStart();
    cpu.ptr+=SIZE_T(step)*(ShockDescriptors+at);gpu.ptr+=UINT64(step)*(ShockDescriptors+at);
    device->CreateShaderResourceView(picture,&srv,cpu);
    D3D12_RENDER_TARGET_VIEW_DESC rtv{};rtv.Format=view;rtv.ViewDimension=D3D12_RTV_DIMENSION_TEXTURE2D;
    const auto rtvHandle=targetHeap->GetCPUDescriptorHandleForHeapStart();
    device->CreateRenderTargetView(target,&rtv,rtvHandle);
    list->SetGraphicsRootSignature(shockRoot.Get());
    ID3D12DescriptorHeap* heaps[]={sourceHeap.Get()};list->SetDescriptorHeaps(1,heaps);
    list->SetGraphicsRootDescriptorTable(0,gpu);
    list->SetGraphicsRoot32BitConstants(1,ShockConstants,shock.data(),0);
    list->OMSetRenderTargets(1,&rtvHandle,FALSE,nullptr);
    const D3D12_VIEWPORT viewport{0,0,float(t.Width),float(t.Height),0,1};const D3D12_RECT rect{0,0,LONG(t.Width),LONG(t.Height)};
    list->RSSetViewports(1,&viewport);list->RSSetScissorRects(1,&rect);
    list->SetPipelineState(shockPipeline.Get());
    list->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);list->DrawInstanced(3,1,0,0);
    return true;
}
bool TurnWarp::PrepareVignette(ID3D12Device* device,void (*log)(const char*)) {
    if(vignetteTried)return vignettePipeline!=nullptr;
    if(!root||!device)return false;   // before Initialize
    vignetteTried=true;
    const auto& shaders=VignetteShaders();
    if(!shaders.vs.empty()&&!shaders.ps.empty()) {
        D3D12_GRAPHICS_PIPELINE_STATE_DESC state{};
        state.pRootSignature=root.Get();state.VS=Code(shaders.vs);state.PS=Code(shaders.ps);
        auto& blend=state.BlendState.RenderTarget[0];   // as Tint's
        blend.BlendEnable=TRUE;blend.SrcBlend=D3D12_BLEND_ONE;blend.DestBlend=D3D12_BLEND_SRC_ALPHA;blend.BlendOp=D3D12_BLEND_OP_ADD;
        blend.SrcBlendAlpha=D3D12_BLEND_ZERO;blend.DestBlendAlpha=D3D12_BLEND_ONE;blend.BlendOpAlpha=D3D12_BLEND_OP_ADD;
        blend.RenderTargetWriteMask=D3D12_COLOR_WRITE_ENABLE_RED|D3D12_COLOR_WRITE_ENABLE_GREEN|D3D12_COLOR_WRITE_ENABLE_BLUE;
        state.SampleMask=UINT_MAX;state.RasterizerState.FillMode=D3D12_FILL_MODE_SOLID;
        state.RasterizerState.CullMode=D3D12_CULL_MODE_NONE;state.RasterizerState.DepthClipEnable=TRUE;
        state.PrimitiveTopologyType=D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
        state.NumRenderTargets=1;state.RTVFormats[0]=format;state.SampleDesc.Count=1;
        if(FAILED(device->CreateGraphicsPipelineState(&state,IID_PPV_ARGS(&vignettePipeline))))vignettePipeline.Reset();
    }
    if(log) {
        if(!shaders.errors.empty())log(shaders.errors.c_str());
        log(vignettePipeline?"Frame comfort vignette: ready":"Frame comfort vignette: unavailable (no shader or pipeline); the view stays clear");
    }
    return vignettePipeline!=nullptr;
}
bool TurnWarp::Vignette(ID3D12Device* device,ID3D12GraphicsCommandList* list,ID3D12Resource* target,const comfort::Constants& vignette,const DrawnArea* area) {
    static_assert(comfort::ConstantCount<=TurnConstants&&comfort::Segments==64);   // the shader's 64
    if(!vignettePipeline||!target)return false;
    const auto t=target->GetDesc();
    if(!RenderTargetCompatible(t.Format,format)||t.SampleDesc.Count!=1)return false;
    D3D12_RENDER_TARGET_VIEW_DESC rtv{};rtv.Format=format;rtv.ViewDimension=D3D12_RTV_DIMENSION_TEXTURE2D;
    const auto handle=targetHeap->GetCPUDescriptorHandleForHeapStart();
    device->CreateRenderTargetView(target,&rtv,handle);
    auto constants=vignette;constants[10]=UnormView(format)!=format||format==DXGI_FORMAT_R16G16B16A16_FLOAT?1.f:0.f;
    list->SetGraphicsRootSignature(root.Get());   // its texture table stays unset: the shader reads none
    list->SetGraphicsRoot32BitConstants(1,UINT(constants.size()),constants.data(),0);
    list->OMSetRenderTargets(1,&handle,FALSE,nullptr);
    const D3D12_VIEWPORT viewport{0,0,float(t.Width),float(t.Height),0,1};const D3D12_RECT rect=AreaRect(area,t);
    list->RSSetViewports(1,&viewport);list->RSSetScissorRects(1,&rect);
    list->SetPipelineState(vignettePipeline.Get());
    list->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);list->DrawInstanced(2*(comfort::Segments+1),1,0,0);
    return true;
}
// Called after waiting for this eye's copy fence. Buffers for the other
// eye may still be in flight, so each eye owns its own immutable uploads.
bool TurnWarp::Tint(ID3D12Device* device,ID3D12GraphicsCommandList* list,ID3D12Resource* target,const visortint::Constants& tint,
                    ID3D12Resource* picture,int at) {
    static_assert(visortint::ConstantCount<=TurnConstants);
    if(!tintPipeline||!target||(picture&&(!fadePipeline||at<0||at>3)))return false;
    const auto t=target->GetDesc();
    if(!RenderTargetCompatible(t.Format,format)||t.SampleDesc.Count!=1)return false;
    D3D12_GPU_DESCRIPTOR_HANDLE read{};
    if(picture) {
        const auto p=picture->GetDesc();
        if(!RenderTargetCompatible(p.Format,format)||p.Width!=t.Width||p.Height!=t.Height||p.SampleDesc.Count!=1)return false;
        D3D12_SHADER_RESOURCE_VIEW_DESC srv{};srv.Format=format;srv.ViewDimension=D3D12_SRV_DIMENSION_TEXTURE2D;
        srv.Shader4ComponentMapping=D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;srv.Texture2D.MipLevels=1;
        const UINT step=device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
        auto cpu=sourceHeap->GetCPUDescriptorHandleForHeapStart();read=sourceHeap->GetGPUDescriptorHandleForHeapStart();
        cpu.ptr+=SIZE_T(step)*(LookDescriptors+at);read.ptr+=UINT64(step)*(LookDescriptors+at);
        device->CreateShaderResourceView(picture,&srv,cpu);
    }
    D3D12_RENDER_TARGET_VIEW_DESC rtv{};rtv.Format=format;rtv.ViewDimension=D3D12_RTV_DIMENSION_TEXTURE2D;
    const auto handle=targetHeap->GetCPUDescriptorHandleForHeapStart();
    device->CreateRenderTargetView(target,&rtv,handle);
    auto constants=tint;constants[3]=UnormView(format)!=format||format==DXGI_FORMAT_R16G16B16A16_FLOAT?1.f:0.f;
    list->SetGraphicsRootSignature(root.Get());   // without a picture its texture table stays unset: the shader reads none
    if(picture){ID3D12DescriptorHeap* heaps[]={sourceHeap.Get()};list->SetDescriptorHeaps(1,heaps);list->SetGraphicsRootDescriptorTable(0,read);}
    list->SetGraphicsRoot32BitConstants(1,UINT(constants.size()),constants.data(),0);
    list->OMSetRenderTargets(1,&handle,FALSE,nullptr);
    const D3D12_VIEWPORT viewport{0,0,float(t.Width),float(t.Height),0,1};const D3D12_RECT rect{0,0,LONG(t.Width),LONG(t.Height)};
    list->RSSetViewports(1,&viewport);list->RSSetScissorRects(1,&rect);
    list->SetPipelineState(picture?fadePipeline.Get():tintPipeline.Get());
    list->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);list->DrawInstanced(3,1,0,0);
    return true;
}
unsigned TurnWarp::Blood(ID3D12Device* device,ID3D12GraphicsCommandList* list,ID3D12Resource* depth,
                     DXGI_FORMAT depthFormat,ID3D12Resource* target,unsigned eye,
                     const std::vector<weaponblood::Draw>& draws) {
    if(!bloodPipeline||!depth||!target||eye>1||draws.empty())return 0;
    const auto t=target->GetDesc();
    if(!RenderTargetCompatible(t.Format,UnormView(format))||t.SampleDesc.Count!=1)return 0;
    const UINT step=device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
    auto cpu=sourceHeap->GetCPUDescriptorHandleForHeapStart();auto gpu=sourceHeap->GetGPUDescriptorHandleForHeapStart();
    cpu.ptr+=SIZE_T(step)*(BloodDescriptors+eye);gpu.ptr+=UINT64(step)*(BloodDescriptors+eye);
    D3D12_SHADER_RESOURCE_VIEW_DESC srv{};srv.Format=depthFormat;srv.ViewDimension=D3D12_SRV_DIMENSION_TEXTURE2D;
    srv.Shader4ComponentMapping=D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;srv.Texture2D.MipLevels=1;
    device->CreateShaderResourceView(depth,&srv,cpu);
    D3D12_RENDER_TARGET_VIEW_DESC rtv{};rtv.Format=UnormView(format);rtv.ViewDimension=D3D12_RTV_DIMENSION_TEXTURE2D;
    const auto handle=targetHeap->GetCPUDescriptorHandleForHeapStart();
    device->CreateRenderTargetView(target,&rtv,handle);
    list->SetGraphicsRootSignature(root.Get());
    ID3D12DescriptorHeap* heaps[]={sourceHeap.Get()};list->SetDescriptorHeaps(1,heaps);
    list->SetGraphicsRootDescriptorTable(0,gpu);
    list->OMSetRenderTargets(1,&handle,FALSE,nullptr);
    const D3D12_VIEWPORT viewport{0,0,float(t.Width),float(t.Height),0,1};
    const D3D12_RECT rect{0,0,LONG(t.Width),LONG(t.Height)};
    list->RSSetViewports(1,&viewport);list->RSSetScissorRects(1,&rect);
    list->SetPipelineState(bloodPipeline.Get());
    list->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    unsigned triangles=0;
    auto& uploads=bloodBuffers[eye];
    uploads.resize(draws.size());
    for(size_t i=0;i<draws.size();++i){
        auto& upload=uploads[i];
        const auto& draw=draws[i];const auto& mesh=*draw.mesh;
        const UINT vb=UINT(mesh.vertices.size()*sizeof(math::Vec)),ib=UINT(mesh.indices.size()*sizeof(uint16_t));
        if(upload.mesh!=draw.mesh){
            D3D12_HEAP_PROPERTIES heap{};heap.Type=D3D12_HEAP_TYPE_UPLOAD;
            D3D12_RESOURCE_DESC desc{};desc.Dimension=D3D12_RESOURCE_DIMENSION_BUFFER;
            desc.Width=vb+ib;desc.Height=desc.DepthOrArraySize=desc.MipLevels=desc.SampleDesc.Count=1;
            desc.Layout=D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
            ComPtr<ID3D12Resource> buffer;
            if(FAILED(device->CreateCommittedResource(&heap,D3D12_HEAP_FLAG_NONE,&desc,D3D12_RESOURCE_STATE_GENERIC_READ,
                                                     nullptr,IID_PPV_ARGS(&buffer))))continue;
            void* data=nullptr;const D3D12_RANGE empty{};
            if(FAILED(buffer->Map(0,&empty,&data)))continue;
            std::memcpy(data,mesh.vertices.data(),vb);
            std::memcpy(static_cast<uint8_t*>(data)+vb,mesh.indices.data(),ib);
            buffer->Unmap(0,nullptr);
            upload.mesh=draw.mesh;upload.buffer=std::move(buffer);
        }
        const auto address=upload.buffer->GetGPUVirtualAddress();
        const D3D12_VERTEX_BUFFER_VIEW vertices{address,vb,sizeof(math::Vec)};
        const D3D12_INDEX_BUFFER_VIEW indices{address+vb,ib,DXGI_FORMAT_R16_UINT};
        list->IASetVertexBuffers(0,1,&vertices);list->IASetIndexBuffer(&indices);
        list->SetGraphicsRoot32BitConstants(1,TurnConstants,draw.constants.data(),0);
        list->DrawIndexedInstanced(UINT(mesh.indices.size()),1,0,0,0);
        triangles+=unsigned(mesh.indices.size()/3);
    }
    return triangles;
}

bool TurnWarp::Interface(ID3D12Device* device,ID3D12GraphicsCommandList* list,ID3D12Resource* layer,ID3D12Resource* target,
                         const std::array<float,9>& homography,int at,bool backdrop,const DrawnArea* areas) {
    if(!layerPipeline||!layer||!target||at<0||at>3)return false;
    const auto l=layer->GetDesc(),t=target->GetDesc();const auto view=UnormView(format);
    if(!RenderTargetCompatible(l.Format,DXGI_FORMAT_R16G16B16A16_FLOAT)||!RenderTargetCompatible(t.Format,view)||
       l.SampleDesc.Count!=1||t.SampleDesc.Count!=1)return false;
    D3D12_SHADER_RESOURCE_VIEW_DESC srv{};srv.Format=DXGI_FORMAT_R16G16B16A16_FLOAT;srv.ViewDimension=D3D12_SRV_DIMENSION_TEXTURE2D;
    srv.Shader4ComponentMapping=D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;srv.Texture2D.MipLevels=1;
    const UINT step=device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
    auto cpu=sourceHeap->GetCPUDescriptorHandleForHeapStart();auto gpu=sourceHeap->GetGPUDescriptorHandleForHeapStart();
    cpu.ptr+=SIZE_T(step)*(InterfaceDescriptors+at);gpu.ptr+=UINT64(step)*(InterfaceDescriptors+at);
    device->CreateShaderResourceView(layer,&srv,cpu);
    D3D12_RENDER_TARGET_VIEW_DESC rtv{};rtv.Format=view;rtv.ViewDimension=D3D12_RTV_DIMENSION_TEXTURE2D;
    const auto rtvHandle=targetHeap->GetCPUDescriptorHandleForHeapStart();
    device->CreateRenderTargetView(target,&rtv,rtvHandle);
    list->SetGraphicsRootSignature(root.Get());
    ID3D12DescriptorHeap* heaps[]={sourceHeap.Get()};list->SetDescriptorHeaps(1,heaps);
    list->SetGraphicsRootDescriptorTable(0,gpu);
    float rows[TurnConstants]{};
    for(int r=0;r<3;++r)for(int c=0;c<3;++c)rows[r*4+c]=homography[r*3+c];
    rows[12]=sharp?1.f:0.f;rows[13]=backdrop?1.f:0.f;
    list->SetGraphicsRoot32BitConstants(1,TurnConstants,rows,0);
    list->OMSetRenderTargets(1,&rtvHandle,FALSE,nullptr);
    const D3D12_VIEWPORT viewport{0,0,float(t.Width),float(t.Height),0,1};const D3D12_RECT rect=AreaRect(areas,t);
    list->RSSetViewports(1,&viewport);list->RSSetScissorRects(1,&rect);
    list->SetPipelineState(quick?layerPipeline.Get():plainLayerPipeline.Get());
    list->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);list->DrawInstanced(3,1,0,0);
    return true;
}
}
