#include "support_report.h"
#include <windows.h>
#include <shlobj.h>
#include <dxgi1_4.h>
#include <wrl/client.h>
#include <filesystem>
#include <fstream>

namespace framevr::support {
namespace {
using Microsoft::WRL::ComPtr;
namespace fs=std::filesystem;

std::string Hardware(const Snapshot& s) {
    std::string out;
    char text[256]{};
    DWORD size=sizeof text;
    if(RegGetValueA(HKEY_LOCAL_MACHINE,"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion",
                    "CurrentBuildNumber",RRF_RT_REG_SZ,nullptr,text,&size)==ERROR_SUCCESS)
        out+="Windows build: "+std::string(text)+"\n";
    size=sizeof text;
    if(RegGetValueA(HKEY_LOCAL_MACHINE,"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0",
                    "ProcessorNameString",RRF_RT_REG_SZ,nullptr,text,&size)==ERROR_SUCCESS)
        out+="CPU: "+std::string(text)+"\n";
    MEMORYSTATUSEX ram{};ram.dwLength=sizeof ram;
    if(GlobalMemoryStatusEx(&ram))out+="RAM (MiB): "+std::to_string(ram.ullTotalPhys>>20)+"\n";

    ComPtr<IDXGIFactory4> factory;
    ComPtr<IDXGIAdapter1> adapter;
    const LUID id{s.adapterLow,s.adapterHigh};
    if(FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&factory)))||
       FAILED(factory->EnumAdapterByLuid(id,IID_PPV_ARGS(&adapter))))return out+"GPU unavailable\n";
    DXGI_ADAPTER_DESC1 desc{};
    char gpu[512]{};
    if(SUCCEEDED(adapter->GetDesc1(&desc))&&WideCharToMultiByte(CP_UTF8,0,desc.Description,-1,gpu,sizeof gpu,nullptr,nullptr))
        out+="GPU: "+std::string(gpu)+"\nVRAM (MiB): "+std::to_string(desc.DedicatedVideoMemory>>20)+"\n";
    LARGE_INTEGER v{};
    if(SUCCEEDED(adapter->CheckInterfaceSupport(__uuidof(IDXGIDevice),&v))) {
        std::snprintf(text,sizeof text,"DXGI driver: %u.%u.%u.%u\n",unsigned(HIWORD(v.HighPart)),
                      unsigned(LOWORD(v.HighPart)),unsigned(HIWORD(v.LowPart)),unsigned(LOWORD(v.LowPart)));
        out+=text;
    }else out+="DXGI driver unavailable\n";
    return out;
}

std::string Session(const fs::path& path) {
    std::error_code error;
    const auto length=fs::file_size(path,error);
    if(error)return "Log unavailable.\n";
    std::ifstream file(path,std::ios::binary);
    if(!file)return "Cannot open log.\n";
    // Keep startup (versions, runtime) and recent timing samples, even at the 64 MiB cap.
    constexpr size_t head=128*1024,tail=512*1024;
    auto read=[&](size_t count){
        std::string bytes(count,'\0');
        file.read(bytes.data(),std::streamsize(count));
        bytes.resize(size_t(file.gcount()));
        return bytes;
    };
    std::string result;
    if(length<=head+tail)result=Excerpt(read(size_t(length)));
    else {
        result=Excerpt(read(head));
        result+="[middle of session omitted]\n";
        file.clear();file.seekg(std::streamoff(length-tail));
        result+=Excerpt(read(tail),true);
    }
    return result.empty()?"No matching diagnostics yet.\n":result;
}
}

bool Save(const Snapshot& snapshot) {
    HMODULE plugin=nullptr;
    wchar_t path[MAX_PATH]{};
    if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           reinterpret_cast<LPCWSTR>(&Save),&plugin))return false;
    const DWORD n=GetModuleFileNameW(plugin,path,MAX_PATH);
    if(!n||n>=MAX_PATH)return false;
    const auto logs=fs::path(path).parent_path().parent_path()/L"logs";
    auto zip=Archive(Hardware(snapshot)+Summary(snapshot),Session(logs/L"d2r-vr-frame.log"),
                     Session(logs/L"d2r-vr-frame.previous.log"));
    wchar_t desktop[MAX_PATH]{};
    if(FAILED(SHGetFolderPathW(nullptr,CSIDL_DESKTOPDIRECTORY,nullptr,SHGFP_TYPE_CURRENT,desktop)))return false;
    SYSTEMTIME t{};GetLocalTime(&t);
    wchar_t name[96];
    swprintf_s(name,L"D2R-PCVR-Support-%04u%02u%02u-%02u%02u%02u-%03u.zip",
               t.wYear,t.wMonth,t.wDay,t.wHour,t.wMinute,t.wSecond,t.wMilliseconds);
    const auto dest=fs::path(desktop)/name;
    HANDLE file=CreateFileW(dest.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(file==INVALID_HANDLE_VALUE)return false;
    DWORD written=0;
    const bool ok=WriteFile(file,zip.data(),DWORD(zip.size()),&written,nullptr)&&written==zip.size();
    if(!CloseHandle(file)||!ok){DeleteFileW(dest.c_str());return false;}
    return true;
}
}
