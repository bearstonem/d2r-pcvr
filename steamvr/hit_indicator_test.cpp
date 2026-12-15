#include "hit_indicator.h"
#include <cstdio>
#include <cstdlib>
#include <algorithm>
using namespace framevr;
using namespace framevr::hitdir;
static void Check(bool b,const char* label){if(!b){std::fprintf(stderr,"FAIL: %s\n",label);std::exit(1);}}
static bool Near(float a,float b,float e=1e-3f){return std::fabs(a-b)<=e;}
constexpr float Pi=3.14159265f;

static void CheckBearing() {
    const math::Quat level{0,0,0,1};
    float b=0;
    // The room as the world (no turn): the head looks along -z.
    Check(Bearing(RoomWay(0,-3,level),level,b)&&Near(b,0),"an attacker straight ahead bears 0");
    Check(Bearing(RoomWay(3,0,level),level,b)&&Near(b,Pi/2),"an attacker to the right bears +90 degrees");
    Check(Bearing(RoomWay(-3,0,level),level,b)&&Near(b,-Pi/2),"an attacker to the left bears -90 degrees");
    Check(Bearing(RoomWay(0,3,level),level,b)&&Near(std::fabs(b),Pi),"an attacker behind bears 180 degrees");
    // Turning the head right by 90 degrees (yaw -90 about +y) puts a right-hand attacker ahead.
    const auto right=math::Yaw(-Pi/2);
    Check(Bearing(RoomWay(3,0,level),right,b)&&Near(b,0),"turning toward the attacker brings it ahead");
    Check(Bearing(RoomWay(0,3,level),right,b)&&Near(b,Pi/2),"after a right turn, the one behind is on the right");
    // Looking down or tilting does not change the bearing: the heading alone counts.
    const auto down=math::Multiply(math::Yaw(0),math::Quat{std::sin(-.6f),0,0,std::cos(-.6f)});
    Check(Bearing(RoomWay(3,0,level),down,b)&&Near(b,Pi/2,1e-2f),"looking down keeps the bearing");
    // The room turned into the world: a world way east seen in a room turned 90 degrees.
    const auto turned=math::Yaw(Pi/2);
    const auto way=RoomWay(3,0,turned);
    Check(Near(math::Rotate(turned,way).x,3)&&Near(math::Rotate(turned,way).z,0),"the room way turns back into the world way");
    Check(!Bearing({0,1,0},level,b)&&!Bearing({NAN,0,1},level,b),"a way with no level part, or not finite, has no bearing");
}
static void CheckShownAndPlace() {
    Check(!Shown(0)&&!Shown(.3f)&&!Shown(-.5f),"an attacker in plain view ahead shows no arrow");
    Check(Shown(Pi/2)&&Shown(-Pi/2)&&Shown(Pi)&&Shown(-2.5f),"sides and behind show an arrow");
    const auto r=Place(Pi/2);
    Check(r.position.x>0&&Near(r.position.y,0,1e-3f)&&Near(r.position.z,-Distance),"from the right: the arrow on the right of the ring");
    const auto tipRight=math::Rotate(r.orientation,{0,1,0});
    Check(Near(tipRight.x,1)&&Near(tipRight.y,0),"from the right: the tip points right");
    const auto l=Place(-Pi/2);
    Check(l.position.x<0&&Near(math::Rotate(l.orientation,{0,1,0}).x,-1),"from the left: on the left, pointing left");
    const auto back=Place(Pi);
    Check(back.position.y<0&&Near(back.position.x,0,1e-3f)&&Near(math::Rotate(back.orientation,{0,1,0}).y,-1),
          "from behind: at the bottom, pointing down");
    const auto diag=Place(3*Pi/4);
    const auto tip=math::Rotate(diag.orientation,{0,1,0});
    Check(diag.position.x>0&&diag.position.y<0&&tip.x>0&&tip.y<0,"from behind on the right: low right, pointing there");
    const float off=std::atan2(std::hypot(r.position.x,r.position.y),Distance);
    Check(off>.35f&&off<.5f,"the ring sits well inside a headset's view");
}
static void CheckFade() {
    Check(Strength(0)==1&&Strength(uint64_t(HoldSeconds*1000))==1,"full strength while it holds");
    Check(Strength(LifeMs())==0,"gone at the end of its life");
    const float mid=Strength(uint64_t((HoldSeconds+FadeSeconds*.5f)*1000));
    Check(mid>.45f&&mid<.55f,"half strength halfway through the fade");
    Check(Step(1)==0&&Step(0)==-1&&Step(.03f)==-1,"full is the first picture; faded out is none");
    int last=0;
    for(uint64_t t=0;t<LifeMs();t+=10) {
        const int s=Step(Strength(t));
        if(s<0)break;
        Check(s>=last,"the pictures only fade, never brighten again");
        last=s;
    }
    Check(last==Steps-1,"the fade passes through to the faintest picture");
}
static void CheckBoard() {
    Board board;std::array<Hit,Slots> live{};
    Check(!board.Note(7,false,.1f,.2f,1000),"an attacker on the player's own spot gives no way");
    Check(board.Live(1000,live)==0,"nothing noted, nothing live");
    Check(board.Note(7,false,3,0,1000),"a monster to the side is noted");
    Check(board.Live(1100,live)==1&&live[0].source==7,"it shows");
    Check(board.Note(7,false,0,3,1200)&&board.Live(1250,live)==1&&live[0].dy==3,"the same attacker again moves its arrow, no second one");
    Check(board.Note(9,true,-3,0,1300)&&board.Live(1350,live)==2&&live[0].source==9&&live[0].missile,"a second attacker adds an arrow, latest first");
    Check(board.Note(11,false,0,-3,1400)&&board.Live(1450,live)==2&&live[0].source==11&&live[1].source==9,"a third replaces the oldest");
    Check(board.Live(1400+LifeMs(),live)==0,"all gone after their life");
    board.Note(5,false,3,3,2000);board.Clear();
    Check(board.Live(2000,live)==0,"cleared on a new session");
}
static void CheckGlow() {
    using namespace framevr::hitdir::art;
    const auto full=PaintCell(0);
    Check(full.size()==size_t(CellWidth)*CellHeight*4,"a picture is one cell");
    auto px=[](const std::vector<uint8_t>& c,int x,int y){return &c[(size_t(y)*CellWidth+x)*4];};
    const int crest=int(BandY);
    const auto* mid=px(full,CellWidth/2,crest);
    Check(mid[3]>150&&mid[0]>150&&mid[1]<40&&mid[2]<40,"the middle of the band is a strong red");
    Check(px(full,CellWidth/2,crest)[3]>px(full,CellWidth/2-30,crest)[3],"it fades toward the ends of the segment");
    Check(px(full,CellWidth/2,crest)[3]>px(full,CellWidth/2,crest-14)[3]&&px(full,CellWidth/2,crest)[3]>px(full,CellWidth/2,crest+14)[3],
          "it fades inward and outward from the ring");
    // Soft, no hard edge: neighbouring texels never jump by much.
    int jump=0;
    for(int y=0;y<CellHeight;++y)for(int x=1;x<CellWidth;++x)jump=std::max(jump,std::abs(int(px(full,x,y)[3])-int(px(full,x-1,y)[3])));
    for(int y=1;y<CellHeight;++y)for(int x=0;x<CellWidth;++x)jump=std::max(jump,std::abs(int(px(full,x,y)[3])-int(px(full,x,y-1)[3])));
    Check(jump<=26,"the glow is blurred, with no hard edge");
    bool clearRim=true;
    for(int x=0;x<CellWidth;++x)clearRim=clearRim&&px(full,x,0)[3]==0&&px(full,x,CellHeight-1)[3]==0;
    for(int y=0;y<CellHeight;++y)clearRim=clearRim&&px(full,0,y)[3]==0&&px(full,CellWidth-1,y)[3]==0;
    Check(clearRim,"the picture's border is clear, so the quad shows no seam");
    // The band bends with the ring: at the segment's ends it sits lower (inward) than at its middle.
    auto peakRow=[&](int x){int best=0,at=0;for(int y=0;y<CellHeight;++y)if(px(full,x,y)[3]>best){best=px(full,x,y)[3];at=y;}return at;};
    Check(peakRow(CellWidth/2-36)>peakRow(CellWidth/2),"the band curves with the ring");
    bool premultiplied=true;
    for(size_t i=0;i<full.size();i+=4)premultiplied=premultiplied&&full[i]<=full[i+3]&&full[i+1]<=full[i+3]&&full[i+2]<=full[i+3];
    Check(premultiplied,"the picture is premultiplied");
    for(int s=1;s<Steps;++s)Check(px(PaintCell(s),CellWidth/2,crest)[3]<px(PaintCell(s-1),CellWidth/2,crest)[3],"each picture fainter than the one before");
}
int main() {
    CheckBearing();CheckShownAndPlace();CheckFade();CheckBoard();CheckGlow();
    std::puts("hit indicator: ok");
    return 0;
}
