// Signed normals reject ceilings; absent/discontinuous depth rejects edges.
float3 GripNormal(float2 uv,int eye,float3 p)
{
    float ok1,ok2;
    const float2 px=float2(BUFFER_RCP_WIDTH,BUFFER_RCP_HEIGHT);
    const float3 a=OutlineWorld(uv+float2(px.x,0),eye,ok1)-p;
    const float3 b=OutlineWorld(uv+float2(0,px.y),eye,ok2)-p;
    float3 n=cross(a,b);
    const float len=length(n);
    if(ok1*ok2<=0 || len<1e-6 || max(length(a),length(b))>1.5) return 0;
    n/=len;
    const float3 e=eye==0?OutlineEye0:OutlineEye1;
    return dot(n,e-p)<0?-n:n;
}
uniform float4 GripRayOrigin < hidden=true; > = float4(0,0,0,0);
uniform float3 GripRayDirection < hidden=true; > = float3(0,-1,0);
texture2D GripHitTex { Width=1; Height=1; Format=RGBA32F; };
sampler2D GripHitSmp { Texture=GripHitTex; };
float4 GripTrace(int eye)
{
    if(GripRayOrigin.w<=0 || DepthWidth()<16) return 0;
    const float3 e=eye==0?OutlineEye0:OutlineEye1;
    const float3 right=eye==0?CamRight0:CamRight1;
    const float3 up=eye==0?CamUp0:CamUp1;
    const float3 back=eye==0?CamBack0:CamBack1;
    const float4 sp=eye==0?SkyProj0:SkyProj1;
    [loop] for(int i=1;i<=320;++i) {
        const float3 q=GripRayOrigin.xyz+GripRayDirection*(float(i)*.5);
        const float3 v=q-e;
        const float z=-dot(v,back);
        if(z<=.01)continue;
        const float2 ndc=float2(dot(v,right),dot(v,up))*sp.xy/z-sp.zw;
        const float2 uv=float2(ndc.x*.5+.5,.5-ndc.y*.5);
        if(any(uv<=0.002)||any(uv>=0.998))continue;
        float ok;const float3 p=OutlineWorld(uv,eye,ok);
        if(ok<=0 || length(q-p)>1.0)continue;
        const float3 n=GripNormal(uv,eye,p);
        if(n.y<.75)continue;
        const float denom=dot(GripRayDirection,n);
        if(denom>=-.001)continue;
        const float t=dot(p-GripRayOrigin.xyz,n)/denom;
        if(t<=0 || abs(t-float(i)*.5)>1.0)continue;
        return float4(GripRayOrigin.xyz+GripRayDirection*t,1);
    }
    return 0;
}
float4 PS_GripTrace(float4 pos:SV_Position,float2 uv:TEXCOORD):SV_Target {return GripTrace(0);}
float4 PS_GripTraceR(float4 pos:SV_Position,float2 uv:TEXCOORD):SV_Target {return GripTrace(1);}
