// Exercise production grip-marker shading on D3D11 WARP, without a game or screenshots.
#include <windows.h>
#include <d3d11.h>
#include <d3dcompiler.h>
#include <wrl/client.h>
#include <array>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <vector>
#include "fx_source.h"
using Microsoft::WRL::ComPtr;
static void Check(HRESULT hr,const char* what) {
    if(FAILED(hr)) throw std::runtime_error(what);
}
static std::string Function(const std::string& source,const char* signature) {
    const auto start=source.find(signature),body=source.find('{',start);
    if(start==std::string::npos || body==std::string::npos) throw std::runtime_error(signature);
    unsigned nesting=1;
    for(auto i=body+1;i<source.size();++i) {
        if(source[i]=='{') ++nesting;
        if(source[i]=='}' && --nesting==0) return source.substr(start,i+1-start)+"\n";
    }
    throw std::runtime_error("unterminated shader function");
}
// Surface point and upward-facing factor, ring centre/opacity, color/radius,
// and explicit ring mode (1: ordinary sigil, 2: terrain-projected grip marker).
struct Samples {
    std::array<float,4> surface{0,0,0,1};
    std::array<float,4> ring{0,0,0,1};
    std::array<float,4> colour{.62f,.55f,1,2.4f};
    std::array<float,4> direction{0,0,0,2};
};
static const char* Fixture=R"hlsl(
struct Samples {float4 surface,ring,colour,direction;};
StructuredBuffer<Samples> samples : register(t0);
RWStructuredBuffer<float4> output : register(u0);
static const float Timer=0;
)hlsl";
static const std::array<float,3> Background{.1f,.1f,.1f};
int main(int argc,char** argv) {try {
    if(argc!=2)throw std::runtime_error("expected targeting shader path");
    const std::string source=fxsource::ReadWithIncludes(argv[1]);
    std::string shader=Fixture;
    shader+="static const float RingFloorTol=0.6;\n";
    const auto circleBegin=source.find("static const float kCircleOpacity"),circleEnd=source.find("// One circle",circleBegin);
    if(circleBegin==std::string::npos||circleEnd==std::string::npos)throw std::runtime_error("circle constants missing");
    shader+=source.substr(circleBegin,circleEnd-circleBegin);
    shader+=Function(source,"float3 TeleportSigil(")+Function(source,"float3 RingTint(");
    shader+=R"hlsl(
        [numthreads(1,1,1)] void main(uint3 id:SV_DispatchThreadID) {
            const Samples s=samples[id.x];
            output[id.x]=float4(RingTint(float3(.1,.1,.1),s.surface.xyz,s.ring,0,
                s.colour,s.direction,s.surface.w),1);
        })hlsl";
    std::vector<Samples> inputs;std::vector<const char*> names;
    const auto add=[&](const char* name,Samples s){inputs.push_back(s);names.push_back(name);};
    Samples s;
    add("same floor",s);
    s.surface={-12.2474487f,-10,-12.2474487f,1};add("lower platform",s);
    s.surface={12.2474487f,10,12.2474487f,1};add("upper platform",s);
    s.direction[3]=1;add("ordinary sigil stays on original floor",s);
    s.direction[3]=2;s.surface[3]=0;add("vertical wall",s);
    s.surface={30,10,30,1};add("different grid cell",s);
    ComPtr<ID3DBlob> blob,errors;
    const auto hr=D3DCompile(shader.data(),shader.size(),argv[1],nullptr,nullptr,"main","cs_5_0",D3DCOMPILE_OPTIMIZATION_LEVEL3,0,&blob,&errors);
    if(FAILED(hr)&&errors) std::fprintf(stderr,"%s\n",static_cast<const char*>(errors->GetBufferPointer()));
    Check(hr,"compile production grip marker");
    ComPtr<ID3D11Device> device;ComPtr<ID3D11DeviceContext> context;
    Check(D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_WARP,nullptr,0,nullptr,0,D3D11_SDK_VERSION,&device,nullptr,&context),"WARP device");
    ComPtr<ID3D11ComputeShader> compute;
    Check(device->CreateComputeShader(blob->GetBufferPointer(),blob->GetBufferSize(),nullptr,&compute),"compute shader");
    D3D11_BUFFER_DESC desc{};desc.ByteWidth=UINT(inputs.size()*sizeof(Samples));desc.Usage=D3D11_USAGE_IMMUTABLE;
    desc.BindFlags=D3D11_BIND_SHADER_RESOURCE;desc.MiscFlags=D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;desc.StructureByteStride=sizeof(Samples);
    D3D11_SUBRESOURCE_DATA initial{inputs.data(),0,0};ComPtr<ID3D11Buffer> input,output,readback;
    Check(device->CreateBuffer(&desc,&initial,&input),"fixture inputs");
    ComPtr<ID3D11ShaderResourceView> srv;Check(device->CreateShaderResourceView(input.Get(),nullptr,&srv),"fixture view");
    desc.ByteWidth=UINT(inputs.size()*4*sizeof(float));desc.StructureByteStride=4*sizeof(float);
    desc.Usage=D3D11_USAGE_DEFAULT;desc.BindFlags=D3D11_BIND_UNORDERED_ACCESS;
    Check(device->CreateBuffer(&desc,nullptr,&output),"output");
    ComPtr<ID3D11UnorderedAccessView> uav;Check(device->CreateUnorderedAccessView(output.Get(),nullptr,&uav),"output view");
    desc.Usage=D3D11_USAGE_STAGING;desc.BindFlags=desc.MiscFlags=desc.StructureByteStride=0;desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
    Check(device->CreateBuffer(&desc,nullptr,&readback),"readback");
    auto* rawSrv=srv.Get();auto* rawUav=uav.Get();context->CSSetShader(compute.Get(),nullptr,0);
    context->CSSetShaderResources(0,1,&rawSrv);context->CSSetUnorderedAccessViews(0,1,&rawUav,nullptr);
    context->Dispatch(UINT(inputs.size()),1,1);context->CopyResource(readback.Get(),output.Get());
    D3D11_MAPPED_SUBRESOURCE mapped{};Check(context->Map(readback.Get(),0,D3D11_MAP_READ,0,&mapped),"map results");
    std::vector<std::array<float,3>> got(inputs.size());
    const auto* values=static_cast<const float*>(mapped.pData);
    for(size_t i=0;i<inputs.size();++i)for(int c=0;c<3;++c)got[i][size_t(c)]=values[i*4+size_t(c)];
    context->Unmap(readback.Get(),0);context->ClearState();

    bool passed=true;
    const auto expect=[&](bool ok,size_t i,const char* what){
        if(!ok){std::fprintf(stderr,"%s: %s (got %.4f %.4f %.4f)\n",names[i],what,got[i][0],got[i][1],got[i][2]);passed=false;}
    };
    const auto unchanged=[&](size_t i){
        bool same=true;for(int c=0;c<3;++c)same=same&&std::isfinite(got[i][size_t(c)])&&std::abs(got[i][size_t(c)]-Background[size_t(c)])<.0005f;
        expect(same,i,"must leave the picture alone");
    };
    const auto gain=[&](size_t i,int c){return got[i][size_t(c)]-Background[size_t(c)];};
    expect(gain(0,2)>.2f,0,"grip visible at target cell");
    expect(std::abs(gain(1,2)-gain(0,2))<.001f,1,"lower platform keeps marker brightness");
    expect(std::abs(gain(2,2)-gain(0,2))<.001f,2,"upper platform keeps marker brightness");
    unchanged(3);unchanged(4);unchanged(5);
    if(!passed)throw std::runtime_error("grip marker regression");
    std::printf("Production grip marker: %zu cases passed (WARP; headset validation separate)\n",inputs.size());
    return 0;
}catch(const std::exception& e){std::fprintf(stderr,"%s\n",e.what());return 1;}}
