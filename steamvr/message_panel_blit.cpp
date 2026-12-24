#include "message_panel_blit.h"
#include "message_panel.h"
#include <climits>
#include <cstdio>
#include <utility>
#include <d3dcompiler.h>

namespace framevr {
using Microsoft::WRL::ComPtr;
namespace {
constexpr char Shader[]=R"(
Texture2D<float4> lines : register(t0);
SamplerState soft : register(s0);
cbuffer Options : register(b0) {float2 panelSize;float margin;float panelAlpha;float linearOut;};
static const float Pad=12;   // the frame this far outside the lines
struct Corner {float4 position:SV_Position;nointerpolation float4 frame:FRAME;nointerpolation float4 cutAt:CUTAT;nointerpolation float4 cutBy:CUTBY;};
// Where the letters are (not the black the game may lay behind them: a line left out has only that,
// message_lines.h), found once per vertex: the game stacks them from the bottom of its list up, so
// one line makes a low, narrow panel and the rest of the picture stays clear. A line left out between
// two others leaves its row empty: the four lowest such gaps are cut out, the lines above moving down.
Corner VS(uint id:SV_VertexID) {
    uint w,h;lines.GetDimensions(w,h);
    const int sx=max(1,int(w)/160),sy=max(1,int(h)/154);
    int2 low=int2(w,h),high=int2(-1,-1);
    const float row=h*50./770;   // a line's height in the game's list
    float4 cutAt=0,cutBy=0;      // in the picture's pixels, the lowest first
    [loop]for(int y=0;y<int(h);y+=sy) {
        const int above=high.y;
        [loop]for(int x=0;x<int(w);x+=sx) {
            const float4 c=lines.Load(int3(x,y,0));
            if(max(c.r,max(c.g,c.b))>.08){low=min(low,int2(x,y));high=max(high,int2(x,y));}
        }
        // Between two lines that follow each other less than a row is empty.
        const float gap=y-above,cut=floor(gap/row)*row;
        if(high.y==y&&above>=0&&cut>0) {
            cutAt=float4(above+(gap-cut)*.5,cutAt.xyz);
            cutBy=float4(cut,cutBy.xyz);
        }
    }
    low.y+=int(dot(cutBy,1));
    Corner o;
    o.position=float4(id==1?3:-1,id==2?-3:1,0,1);
    const float2 scale=(panelSize-2*margin)/float2(w,h);
    o.frame=high.x<low.x?float4(0,0,0,0):float4(margin+low*scale-Pad,margin+(high+1)*scale+Pad);
    o.cutAt=cutAt;o.cutBy=cutBy;
    return o;
}
float3 ToLinear(float3 s) {return s<=.04045?s/12.92:pow((s+.055)/1.055,2.4);}
// The quest card's colours (notice_card_art.h), its face a little see-through.
float4 PS(Corner i):SV_Target {
    const float2 p=i.position.xy,q=min(p-i.frame.xy,i.frame.zw-p);
    const float edge=min(q.x,q.y);
    if(i.frame.z<=i.frame.x||edge<0)return 0;
    const bool rim=edge<2||(q.x<7&&q.y<7),groove=!rim&&edge>=5&&edge<6;
    const float3 face=(rim?float3(116,88,44):groove?float3(64,49,29):float3(16,13,10))/255;
    const float cover=rim?.95:.80;
    float2 uv=(p-margin)/(panelSize-2*margin);
    const bool inside=all(uv>=0)&&all(uv<=1)&&!rim;
    uint w,h;lines.GetDimensions(w,h);
    [unroll]for(int n=0;n<4;++n)if(uv.y*h<i.cutAt[n]+i.cutBy[n])uv.y-=i.cutBy[n]/h;
    const float4 text=inside?lines.SampleLevel(soft,uv,0):float4(0,0,0,1);
    // As the game lays its interface over what is behind it, in its own (sRGB) space.
    const float a=1-(1-cover)*saturate(text.a);
    const float3 colour=saturate((face*cover*saturate(text.a)+max(text.rgb,0))/a);
    return float4((linearOut>.5?ToLinear(colour):colour)*a,a)*panelAlpha;
}
)";
}
bool MessagePanelBlit::Initialize(ID3D12Device* device,DXGI_FORMAT format,bool srgb,void (*log)(const char*)) {
    if(Ready())return true;
    const auto fail=[&](const char* what) {
        *this={};
        if(log){char line[200];std::snprintf(line,sizeof line,"Frame messages: %s; the game's message lines stay in its interface",what);log(line);}
        return false;
    };
    struct Library {HMODULE module;~Library(){if(module)FreeLibrary(module);}} compiler{LoadLibraryW(L"d3dcompiler_47.dll")};
    const auto compile=compiler.module?reinterpret_cast<decltype(&D3DCompile)>(GetProcAddress(compiler.module,"D3DCompile")):nullptr;
    const auto d12=GetModuleHandleW(L"d3d12.dll");
    const auto serialize=d12?reinterpret_cast<decltype(&D3D12SerializeRootSignature)>(GetProcAddress(d12,"D3D12SerializeRootSignature")):nullptr;
    if(!device||!compile||!serialize)return fail("no shader compiler");
    ComPtr<ID3DBlob> vs,ps,errors,signature;
    if(FAILED(compile(Shader,sizeof Shader-1,"message-panel",nullptr,nullptr,"VS","vs_5_0",D3DCOMPILE_OPTIMIZATION_LEVEL3,0,&vs,&errors))||
       FAILED(compile(Shader,sizeof Shader-1,"message-panel",nullptr,nullptr,"PS","ps_5_0",D3DCOMPILE_OPTIMIZATION_LEVEL3,0,&ps,&errors))) {
        if(log&&errors)log(static_cast<const char*>(errors->GetBufferPointer()));
        return fail("shader compile failed");
    }
    D3D12_DESCRIPTOR_RANGE range{D3D12_DESCRIPTOR_RANGE_TYPE_SRV,1,0,0,0};
    D3D12_ROOT_PARAMETER parameters[2]{};
    parameters[0].ParameterType=D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;parameters[0].DescriptorTable={1,&range};
    parameters[0].ShaderVisibility=D3D12_SHADER_VISIBILITY_ALL;   // the vertex shader looks for the lines
    parameters[1].ParameterType=D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;parameters[1].Constants={0,0,5};
    parameters[1].ShaderVisibility=D3D12_SHADER_VISIBILITY_ALL;
    D3D12_STATIC_SAMPLER_DESC sampler{};sampler.Filter=D3D12_FILTER_MIN_MAG_LINEAR_MIP_POINT;
    sampler.AddressU=sampler.AddressV=sampler.AddressW=D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
    sampler.ShaderVisibility=D3D12_SHADER_VISIBILITY_PIXEL;sampler.MaxLOD=D3D12_FLOAT32_MAX;
    D3D12_ROOT_SIGNATURE_DESC desc{};desc.NumParameters=2;desc.pParameters=parameters;desc.NumStaticSamplers=1;desc.pStaticSamplers=&sampler;
    if(FAILED(serialize(&desc,D3D_ROOT_SIGNATURE_VERSION_1,&signature,&errors))||
       FAILED(device->CreateRootSignature(0,signature->GetBufferPointer(),signature->GetBufferSize(),IID_PPV_ARGS(&root))))
        return fail("root signature unavailable");
    D3D12_GRAPHICS_PIPELINE_STATE_DESC state{};
    state.pRootSignature=root.Get();state.VS={vs->GetBufferPointer(),vs->GetBufferSize()};state.PS={ps->GetBufferPointer(),ps->GetBufferSize()};
    state.BlendState.RenderTarget[0].RenderTargetWriteMask=D3D12_COLOR_WRITE_ENABLE_ALL;
    state.SampleMask=UINT_MAX;state.RasterizerState.FillMode=D3D12_FILL_MODE_SOLID;
    state.RasterizerState.CullMode=D3D12_CULL_MODE_NONE;state.RasterizerState.DepthClipEnable=TRUE;
    state.PrimitiveTopologyType=D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
    state.NumRenderTargets=1;state.RTVFormats[0]=format;state.SampleDesc.Count=1;
    if(FAILED(device->CreateGraphicsPipelineState(&state,IID_PPV_ARGS(&pipeline))))return fail("pipeline unavailable");
    D3D12_DESCRIPTOR_HEAP_DESC heap{};heap.NumDescriptors=1;
    heap.Type=D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;heap.Flags=D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
    if(FAILED(device->CreateDescriptorHeap(&heap,IID_PPV_ARGS(&sourceHeap))))return fail("descriptors unavailable");
    heap.Type=D3D12_DESCRIPTOR_HEAP_TYPE_RTV;heap.Flags=D3D12_DESCRIPTOR_HEAP_FLAG_NONE;
    if(FAILED(device->CreateDescriptorHeap(&heap,IID_PPV_ARGS(&targetHeap))))return fail("descriptors unavailable");
    D3D12_HEAP_PROPERTIES memory{};memory.Type=D3D12_HEAP_TYPE_DEFAULT;
    D3D12_RESOURCE_DESC texture{};texture.Dimension=D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    texture.Width=messagepanel::Width;texture.Height=messagepanel::Height;texture.DepthOrArraySize=texture.MipLevels=1;
    texture.Format=format;texture.SampleDesc.Count=1;texture.Flags=D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
    if(FAILED(device->CreateCommittedResource(&memory,D3D12_HEAP_FLAG_NONE,&texture,D3D12_RESOURCE_STATE_COPY_SOURCE,nullptr,IID_PPV_ARGS(&target))))
        return fail("texture unavailable");
    device->CreateRenderTargetView(target.Get(),nullptr,targetHeap->GetCPUDescriptorHandleForHeapStart());
    linearOut=srgb;
    if(log)log("Frame messages: the game's message lines go to their own panel");
    return true;
}
void MessagePanelBlit::Render(ID3D12Device* device,ID3D12GraphicsCommandList* list,ID3D12Resource* source,ID3D12Resource* master,int x,int y,float alpha) {
    if(!Ready()||!source||!master)return;
    D3D12_SHADER_RESOURCE_VIEW_DESC view{};view.Format=DXGI_FORMAT_R16G16B16A16_FLOAT;view.ViewDimension=D3D12_SRV_DIMENSION_TEXTURE2D;
    view.Shader4ComponentMapping=D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;view.Texture2D.MipLevels=1;
    device->CreateShaderResourceView(source,&view,sourceHeap->GetCPUDescriptorHandleForHeapStart());
    D3D12_RESOURCE_BARRIER barrier{};barrier.Type=D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    barrier.Transition={target.Get(),D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,D3D12_RESOURCE_STATE_COPY_SOURCE,D3D12_RESOURCE_STATE_RENDER_TARGET};
    list->ResourceBarrier(1,&barrier);
    ID3D12DescriptorHeap* heaps[]={sourceHeap.Get()};list->SetDescriptorHeaps(1,heaps);
    list->SetGraphicsRootSignature(root.Get());list->SetPipelineState(pipeline.Get());
    list->SetGraphicsRootDescriptorTable(0,sourceHeap->GetGPUDescriptorHandleForHeapStart());
    const float options[5]={float(messagepanel::Width),float(messagepanel::Height),float(messagepanel::Margin),alpha,linearOut?1.f:0.f};
    list->SetGraphicsRoot32BitConstants(1,5,options,0);
    const auto rtv=targetHeap->GetCPUDescriptorHandleForHeapStart();list->OMSetRenderTargets(1,&rtv,FALSE,nullptr);
    const D3D12_VIEWPORT viewport{0,0,float(messagepanel::Width),float(messagepanel::Height),0,1};
    const D3D12_RECT scissor{0,0,messagepanel::Width,messagepanel::Height};
    list->RSSetViewports(1,&viewport);list->RSSetScissorRects(1,&scissor);
    list->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);list->DrawInstanced(3,1,0,0);
    std::swap(barrier.Transition.StateBefore,barrier.Transition.StateAfter);
    list->ResourceBarrier(1,&barrier);
    D3D12_TEXTURE_COPY_LOCATION to{},from{};
    to.pResource=master;to.Type=D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
    from.pResource=target.Get();from.Type=D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
    list->CopyTextureRegion(&to,UINT(x),UINT(y),0,&from,nullptr);
}
}
