#include "npc_menu_clearance.h"
#include "native_panels.h"
#include <cstdio>
#include <cstdlib>
using namespace framevr;
static void Check(bool ok,const char* message){if(!ok){std::fprintf(stderr,"FAIL: %s\n",message);std::exit(1);}}
static bool Near(float a,float b,float e=1e-4f){return std::fabs(a-b)<=e;}
int main(){
    const math::Vec eyes{0,1.6f,0};
    // Facing -z (heading 0), and facing a turned heading: the same answers in the panel's own frame.
    for(float heading:{0.f,.9f,-2.4f}) {
        const auto look=math::Yaw(heading);
        const auto ahead=math::Rotate(look,{0,0,-1}),right=math::Rotate(look,{1,0,0});
        const auto at=[&](float a,float s){return eyes+ahead*a+right*s+math::Vec{0,-1.6f,0};};
        const float medium=panels::MenuDistance(1),width=panels::Width;
        Check(Near(npcmenu::Pull(eyes,look,medium,width,at(3,0)),1),"an NPC well beyond the menu leaves it as placed");
        Check(Near(npcmenu::Pull(eyes,look,medium,width,at(medium+npcmenu::BodyRadius+npcmenu::Gap,0)),1),
            "an NPC whose front is just clear of the menu leaves it as placed");
        // Akara, met from an angle: 0.8 m ahead, a little to the side - the medium menu stood inside her.
        const float pull=npcmenu::Pull(eyes,look,medium,width,at(.8f,.25f));
        Check(pull<1&&Near(medium*pull,npcmenu::Nearest),"a near NPC brings the menu in front of her body, to the nearest kept");
        const float some=npcmenu::Pull(eyes,look,1.15f,width,at(1.f,0));
        Check(Near(1.15f*some,1.f-npcmenu::BodyRadius-npcmenu::Gap),"the menu comes only as near as the body's front less the gap");
        Check(Near(npcmenu::Pull(eyes,look,.55f,width,at(1.1f,0)),1),"the close preset in front of the NPC stays");
        Check(Near(npcmenu::Pull(eyes,look,medium,width,at(-.6f,0)),1),"an NPC behind the eyes leaves it");
        Check(Near(npcmenu::Pull(eyes,look,medium,width,at(.3f,2.5f)),1),"an NPC far off to the side, outside the panel's view, leaves it");
        Check(Near(npcmenu::Pull(eyes,look,medium,width,at(7,0)),1),"an NPC further than the conversation's reach is not the one talked to");
        // Brought nearer about the eyes: the same direction, the same share of size.
        const auto p=eyes+ahead*medium+math::Vec{0,.2f,0};
        const auto q=npcmenu::Nearer(eyes,p,.5f);
        Check(Near(math::Dot(q-eyes,ahead),medium*.5f)&&Near(q.y-eyes.y,.1f),"a point keeps its direction from the eyes, at the pull's share");
    }
    Check(Near(npcmenu::Pull(eyes,math::Yaw(0),0,panels::Width,{0,0,-.5f}),1)&&
          Near(npcmenu::Pull(eyes,math::Yaw(0),.85f,panels::Width,{NAN,0,-.5f}),1),"bad input leaves the menu as placed");
    // Freshness: this session, recent, a real cell.
    const npcmenu::Npc akara{7,1000,42,5123.5f,4987.25f};
    Check(npcmenu::Fresh(akara,7,1000+npcmenu::MaxAgeMs),"the NPC offered just before the menu opened counts");
    Check(!npcmenu::Fresh(akara,8,1500),"another game's NPC does not");
    Check(!npcmenu::Fresh(akara,7,1001+npcmenu::MaxAgeMs),"an old NPC target does not");
    Check(!npcmenu::Fresh({},7,1500),"no NPC does not");
    // Room: the NPC's path point maps like the sewer prompt's, onto the eyes' height.
    {
        const float upm=4;const math::Vec hero{100,8,60},origin{.3f,1.6f,-.2f};
        const float eyeHeight=6.4f;
        npcmenu::Npc at{1,1,1,0,0};
        // The hero's own grid cell: his feet's render point back through the grid shear.
        const auto grid=coordinates::GridPlane({hero.x/upm,hero.y/upm,hero.z/upm});
        at.x=grid.x*upm*.5f;at.y=grid.z*upm*.5f;
        math::Vec out{};
        Check(npcmenu::Room(at,origin,hero,math::Yaw(.7f),upm,eyeHeight,out),"the hero's cell maps into the room");
        Check(Near(out.x,origin.x,1e-3f)&&Near(out.z,origin.z,1e-3f)&&Near(out.y,origin.y),"the hero's own cell is under the eyes he was placed from");
        at.x+=1;   // one cell (two render units: half a metre at four units a metre) along the grid's x
        Check(npcmenu::Room(at,origin,hero,math::Yaw(0),upm,eyeHeight,out)&&Near(std::hypot(out.x-origin.x,out.z-origin.z),.5f,1e-3f),
            "a cell away is half a metre away at four units a metre");
        Check(!npcmenu::Room(at,origin,hero,{0,0,0,0},upm,eyeHeight,out)&&!npcmenu::Room(at,origin,hero,math::Yaw(0),0,eyeHeight,out),
            "no stage, no NPC position");
    }
    // The talk anchor: Akara far to the right (the log's 3483+494 on 3840) is kept inside, the box whole.
    {
        const float w=1536,h=1536;
        float x=w*.95f,y=h*.2f;
        Check(npcmenu::KeepAnchorInside(x,y,w,h)&&Near(x,w*(1-npcmenu::AnchorInsetX))&&Near(y,h*.2f),"an anchor near the right edge comes inside, its height kept");
        Check(x+w*494.f/3840.f<=w,"the whole box (494 of 3840) then fits to the right of it");
        x=-50;y=-30;
        Check(npcmenu::KeepAnchorInside(x,y,w,h)&&Near(x,w*npcmenu::AnchorInsetX)&&Near(y,h*npcmenu::AnchorInsetY),"an anchor past the top left comes inside");
        Check(x-w*494.f/3840.f>=0,"the whole box fits to the left of it too");
        x=w*.5f;y=h*.4f;
        Check(!npcmenu::KeepAnchorInside(x,y,w,h)&&Near(x,w*.5f)&&Near(y,h*.4f),"an anchor well inside is left alone");
        x=-1000000.f;y=-1000000.f;
        Check(!npcmenu::KeepAnchorInside(x,y,w,h)&&x==-1000000.f,"a culled anchor (behind the camera) stays culled");
        x=2000;y=100;
        Check(!npcmenu::KeepAnchorInside(x,y,0,0)&&x==2000,"no viewport, no change");
    }
    std::puts("npc-menu-clearance-test: ok");
}
