#pragma once
#include <atomic>
#include <cstdint>
#include <vector>
#include <filesystem>
#include <fstream>
#include <cstdlib>
#include <cstring>
namespace framevr::wear {
inline std::atomic<uint32_t> slots{0};
constexpr unsigned State(int n,int max){return max<=0||n<0?0:n==0?2:int64_t(n)*5<=max?1:0;}
static_assert(State(0,0)==0&&State(-1,30)==0&&State(0,30)==2&&State(6,30)==1&&State(7,30)==0);
// Original miniature slot silhouettes in normalized 64x64 coordinates. No stock art distributed.
struct Pt{int x,y;};
struct Shape{int slot;Pt p[12];int n;};
inline constexpr Shape shapes[]={
 {1,{{26,12},{26,6},{30,3},{35,3},{38,7},{38,13},{34,16},{34,10},{30,10},{30,16}},10},
 {3,{{21,20},{28,16},{32,19},{36,16},{43,20},{41,27},{38,25},{37,36},{27,36},{26,25},{23,28}},11},
 {4,{{5,9},{9,12},{13,34},{17,33},{17,36},{13,38},{15,44},{12,45},{10,39},{6,40},{5,37},{9,35}},12},
 {5,{{47,23},{54,20},{61,23},{60,34},{57,39},{54,42},{49,37},{47,32}},8},
 {8,{{25,38},{39,38},{38,42},{26,42}},4},
 {9,{{26,45},{31,45},{30,56},{27,60},{20,60},{20,57},{25,54}},7},
 {9,{{34,45},{39,45},{40,54},{45,57},{45,60},{38,60},{35,56}},7},
 {10,{{17,28},{22,29},{22,34},{24,33},{24,37},{21,40},{17,39},{16,34}},8},
 {10,{{42,28},{46,28},{47,35},{45,39},{41,38},{40,34}},6}};
inline bool Inside(const Shape&s,float x,float y){bool hit=false;for(int i=0,j=s.n-1;i<s.n;j=i++){auto a=s.p[i],b=s.p[j];if((a.y>y)!=(b.y>y)&&x<(b.x-a.x)*(y-a.y)/(b.y-a.y)+a.x)hit=!hit;}return hit;}
inline std::vector<uint8_t> PaintFallback(uint32_t bits){std::vector<uint8_t> out(96*96*4);for(auto&s:shapes){unsigned v=(bits>>(2*s.slot))&3;if(!v)continue;for(int y=0;y<96;++y)for(int x=0;x<96;++x){int hits=0;for(int j=0;j<2;++j)for(int i=0;i<2;++i)hits+=Inside(s,(x+.25f+.5f*i)/1.5f,(y+.25f+.5f*j)/1.5f);if(hits){auto p=&out[(96*y+x)*4];p[0]=255;p[1]=v==2?44:174;p[2]=v==2?33:42;p[3]=uint8_t(255*hits/4);}}}return out;}

// The locally generated cache contains no healthy-slot artwork. Each layer
// retains the native paper doll coordinates and its own warning colour.
inline std::vector<uint8_t> LoadArt(const std::filesystem::path& directory) {
    if(directory.empty()) return {};
    std::ifstream in(directory/L"duroicon-96-v1.bin", std::ios::binary);
    char magic[8];
    if (!in.read(magic,8) || std::memcmp(magic,"D2RWART1",8)) return {};
    std::vector<uint8_t> art(14*96*96*4);
    if (!in.read(reinterpret_cast<char*>(art.data()),art.size()) || in.peek()!=EOF) return {};
    return art;
}
inline std::vector<uint8_t> Paint(uint32_t bits, const std::vector<uint8_t>& art) {
    if (art.empty()) return PaintFallback(bits);
    constexpr int locations[]{1,3,4,5,8,9,10};
    constexpr size_t stride=96*96*4;
    std::vector<uint8_t> pixels(stride);
    for(int i=0;i<7;++i){
        const unsigned level=(bits>>(2*locations[i]))&3;
        if(level!=1 && level!=2) continue;
        const auto* src=art.data()+((level-1)*7+i)*stride;
        for(size_t j=0;j<stride;j+=4)
            if(src[j+3] && src[j+3]>=pixels[j+3]) std::memcpy(pixels.data()+j,src+j,4);
    }
    return pixels;
}
}
