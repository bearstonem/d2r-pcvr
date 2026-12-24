#pragma once
#include <cstdint>
#include <d3d12.h>
#include <wrl/client.h>

namespace framevr {
// The message lines' picture (hud::Messages: R16G16B16A16_FLOAT, the game's premultiplied colour and the
// share of the world that shows through) framed and laid into a region of the shared panels' master.
class MessagePanelBlit {
    Microsoft::WRL::ComPtr<ID3D12RootSignature> root;
    Microsoft::WRL::ComPtr<ID3D12PipelineState> pipeline;
    Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> sourceHeap,targetHeap;
    bool linearOut=true;
    Microsoft::WRL::ComPtr<ID3D12Resource> target;   // messagepanel::Width x Height, resting as a copy source
public:
    // format: the panels' own, typed. srgb: it is an sRGB one (its texels are written from linear).
    bool Initialize(ID3D12Device* device,DXGI_FORMAT format,bool srgb,void (*log)(const char*));
    bool Ready() const {return target!=nullptr;}
    // source in the shader-resource state, master in COPY_DEST, both left as they were. The list must have
    // no work of an earlier call still running (one descriptor each). alpha: the whole panel's, 0..1.
    void Render(ID3D12Device* device,ID3D12GraphicsCommandList* list,ID3D12Resource* source,ID3D12Resource* master,int x,int y,float alpha);
};
}
