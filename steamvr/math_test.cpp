#include "frame_math.h"
#include "input.h"
#include "hero_selection.h"
#include "foveation_math.h"
#include "edge_culling.h"
#include "visibility_mask.h"
#include "sky_edge.h"
#include "../cleanroom/camera/mat4.h"
#include <cstdio>
#include <cstdlib>
#include <vector>
using namespace framevr::math;
void Near(float actual,float expected) {
    if(!std::isfinite(actual)||std::fabs(actual-expected)>1e-5f) {
        std::fprintf(stderr,"expected %.6f, got %.6f\n",expected,actual);std::exit(1);
    }
}
// A runtime's xrGetVisibilityMaskKHR: the counts first, then the mesh.
static std::vector<XrVector2f> maskPoints;
static std::vector<uint32_t> maskIndices;
static XrResult XRAPI_CALL FakeMask(XrSession,XrViewConfigurationType,uint32_t,XrVisibilityMaskTypeKHR,XrVisibilityMaskKHR* mask) {
    mask->vertexCountOutput=uint32_t(maskPoints.size());mask->indexCountOutput=uint32_t(maskIndices.size());
    if(!mask->vertexCapacityInput)return XR_SUCCESS;
    for(size_t i=0;i<maskPoints.size();++i)mask->vertices[i]=maskPoints[i];
    for(size_t i=0;i<maskIndices.size();++i)mask->indices[i]=maskIndices[i];
    return XR_SUCCESS;
}
int main() {
    const float pi=3.14159265358979323846f;
    float p[16];Projection(-.8f,.9f,-.7f,.75f,.05f,p);
    auto ndc=[&](float x,float y,float z,int axis){return (x*p[axis]+y*p[4+axis]+z*p[8+axis]+p[12+axis])/(-z);};
    Near(ndc(std::tan(-.8f),0,-1,0),-1);
    Near(ndc(std::tan(.9f),0,-1,0),1);
    Near(ndc(0,std::tan(-.7f),-1,1),-1);
    Near(ndc(0,std::tan(.75f),-1,1),1);
    Near(ndc(0,0,-.05f,2),1);Near(ndc(0,0,-500,2),.0001f);
    const Vec e{3,2,4};float v[16];View(e,Yaw(pi/2),v);
    for(int axis=0;axis<3;++axis)Near(e.x*v[axis]+e.y*v[4+axis]+e.z*v[8+axis]+v[12+axis],0);
    auto f=Rotate(Yaw(pi/2),{0,0,-1});Near(f.x,-1);Near(f.z,0);
    Near(Heading(Yaw(pi/2)),pi/2);
    // Eye separation remains in metres under a body turn, rather than being
    // multiplied by the hero's dimensions twice.
    auto left=Rotate(Yaw(pi/2),{-.032f,0,0});auto right=Rotate(Yaw(pi/2),{.032f,0,0});
    Near(std::hypot(left.x-right.x,left.z-right.z),.064f);
    // Seated calibration must preserve room movement and both eyes' separation.
    const Vec head{4,1.1f,6};
    const auto origin=ResetHeight({3,1.7f,4},head);
    Near((head-origin).x,1);Near((head-origin).y,0);Near((head-origin).z,2);
    Near((Vec{4,.9f,6}-origin).y,-.2f); // crouching still works after reset
    const auto l=Vec{head.x-.032f,head.y,head.z}-origin;
    const auto r=Vec{head.x+.032f,head.y,head.z}-origin;
    Near(r.x-l.x,.064f);
    framevr::GripStickButton button;
    auto expect=[](bool condition){if(!condition)std::exit(1);};
    // Actual Frame frusta: native light-bin reconstruction uses the projection
    // diagonal alone. Centered render frusta must enclose both recommended FOVs
    // and reconstruct the same physical rays without an off-axis correction.
    const Fov recommended[2]={{-1.03112f,.88023f,-1.04476f,.86625f},
                              {-.87830f,1.03239f,-1.03608f,.87384f}};
    const auto centered=EnclosingSymmetricFov(recommended[0],recommended[1]);
    Near(centered.left,-1.03239f);Near(centered.right,1.03239f);
    Near(centered.down,-1.04476f);Near(centered.up,1.04476f);
    float centeredProj[16];Projection(centered.left,centered.right,centered.down,centered.up,.05f,centeredProj);
    Near(centeredProj[8],0);Near(centeredProj[9],0);
    for(const auto fov:recommended) {
        float nativeProj[16];Projection(fov.left,fov.right,fov.down,fov.up,.05f,nativeProj);
        for(int y=0;y<=8;++y)for(int x=0;x<=8;++x) {
            const float nx=x/4.f-1,ny=y/4.f-1;
            const float rayX=(nx+nativeProj[8])/nativeProj[0],rayY=(ny+nativeProj[9])/nativeProj[5];
            const float cx=rayX*centeredProj[0],cy=rayY*centeredProj[5];
            expect(std::fabs(cx)<=1.00001f&&std::fabs(cy)<=1.00001f);
            Near(cx/centeredProj[0],rayX);Near(cy/centeredProj[5],rayY);
            // The compositor resamples the centered image using its submitted
            // FOV; recovered physical rays land at their original panel NDC.
            Near((cx/centeredProj[0])*nativeProj[0]-nativeProj[8],nx);
            Near((cy/centeredProj[5])*nativeProj[5]-nativeProj[9],ny);
        }
    }
    framevr::MenuTriggerGate trigger;
    expect(trigger.Update(true,false)); // normal world attack
    expect(!trigger.Update(true,true)); // menu consumes the same held press
    expect(!trigger.Update(true,false)); // closing menu does not attack
    expect(!trigger.Update(false,false));
    expect(trigger.Update(true,false)); // next deliberate press can attack
    framevr::PressEdge inventory;
    expect(inventory.Update(true));
    expect(!inventory.Update(true)); // holding inventory cannot toggle repeatedly
    expect(!inventory.Update(false));
    expect(inventory.Update(true));
    expect(button.Update(true,.8f)&&!button.PlainPressed());
    expect(!button.Update(true,.8f)&&!button.PlainPressed());
    expect(!button.Update(true,0)&&!button.PlainPressed()); // grip released first
    expect(!button.Update(false,0)&&!button.PlainPressed());
    expect(!button.Update(true,0)&&button.PlainPressed()); // ordinary click
    expect(!button.Update(true,.8f)&&button.PlainPressed()); // grip after click
    button.Update(false,.8f);
    expect(button.Update(true,.8f)&&!button.PlainPressed()); // a fresh press
    PanelHit hit;
    expect(IntersectPanel({0,0,0},{0,0,-1},{0,0,-2},Yaw(0),2,1,hit));
    Near(hit.u,.5f);Near(hit.v,.5f);Near(hit.distance,2);
    expect(IntersectPanel({0,0,0},Normalized({.4f,.2f,-2}),{0,0,-2},Yaw(0),2,1,hit));
    Near(hit.u,.7f);Near(hit.v,.3f);
    expect(!IntersectPanel({0,0,0},{0,0,-1},{0,0,2},Yaw(0),2,1,hit));
    expect(!IntersectPanel({0,0,0},Normalized({3,0,-2}),{0,0,-2},Yaw(0),2,1,hit));
    const auto rotated=Yaw(pi/2);
    expect(IntersectPanel({0,0,0},Rotate(rotated,{0,0,-1}),Rotate(rotated,{0,0,-2}),rotated,2,1,hit));
    Near(hit.u,.5f);Near(hit.v,.5f);
    const Vec beamDir=Normalized({.2f,.3f,-1}),towardHead={0,1,.2f};
    const auto beam=BeamOrientation(beamDir,towardHead);
    const auto beamUp=Rotate(beam,{0,1,0}),beamNormal=Rotate(beam,{0,0,1});
    Near(Dot(beamUp,beamDir),1);Near(Dot(beamNormal,beamDir),0);
    expect(Dot(beamNormal,towardHead)>0);
    // A controller aimed almost along the head-to-controller line used to
    // generate a non-unit laser pose, invalidating the entire OpenXR frame.
    const Vec nearParallelDirection={-.11118374f,.191314846f,-.975211143f};
    const auto nearParallel=BeamOrientation(nearParallelDirection,{-.212656036f,.365919948f,-1.8652482f});
    Near(nearParallel.x*nearParallel.x+nearParallel.y*nearParallel.y+nearParallel.z*nearParallel.z+nearParallel.w*nearParallel.w,1);
    Near(Dot(Rotate(nearParallel,{0,1,0}),Normalized(nearParallelDirection)),1);
    for(Vec direction:{Vec{0,1,0},Vec{0,0,-1},Vec{1,0,0}}) {
        const auto parallel=BeamOrientation(direction,direction*2);
        Near(parallel.x*parallel.x+parallel.y*parallel.y+parallel.z*parallel.z+parallel.w*parallel.w,1);
        Near(Dot(Rotate(parallel,{0,1,0}),direction),1);
    }
    expect(framevr::LocalStandingBody(100,200,100,200,6,6));
    expect(framevr::LocalStandingBody(101,201,100,200,3,6)); // crouching, sub-tile camera offset
    expect(!framevr::LocalStandingBody(100,200,100,200,.5f,6)); // corpse at respawn
    expect(!framevr::LocalStandingBody(110,200,100,200,6,6)); // another player rig
    expect(!framevr::LocalStandingBody(100,200,100,200,6,NAN));
    // room-scale: stepped 4 units (about a metre) away, the hero's body stands under the eyes
    expect(!framevr::LocalStandingBody(104,200,100,200,6,6));
    expect(framevr::LocalStandingBodyInRoom(104,200,100,200,true,104.2f,200.1f,6,6));
    expect(!framevr::LocalStandingBodyInRoom(104,200,100,200,false,104.2f,200.1f,6,6)); // no eye point: as before
    expect(!framevr::LocalStandingBodyInRoom(104,200,100,200,true,104.2f,200.1f,.5f,6)); // a corpse still is not
    expect(!framevr::LocalStandingBodyInRoom(110,200,100,200,true,104,200,6,6)); // another rig, near neither
    // Fixed foveation preserves the optical center, whole boundary tiles,
    // asymmetric eye centers, and the unscaled area outside a scene viewport.
    expect(framevr::FixedRate(31,31,16,0,0,1024,1024,.5f,.5f,.55f)==0);
    expect(framevr::FixedRate(0,0,16,0,0,1024,1024,.5f,.5f,.55f)==5);
    expect(framevr::FixedRate(49,31,16,0,0,1024,1024,.5f,.5f,.55f)==0);
    expect(framevr::FixedRate(50,31,16,0,0,1024,1024,.5f,.5f,.55f)==5);
    expect(framevr::FixedRate(11,19,16,16,0,800,640,.2f,.5f,.55f)==0);
    expect(framevr::FixedRate(60,60,16,0,0,800,640,.5f,.5f,.55f)==0);
    // The optional coarser periphery changes only peripheral tiles.
    expect(framevr::FixedRate(0,0,16,0,0,1024,1024,.5f,.5f,.55f,framevr::Rate4x4)==10);
    expect(framevr::FixedRate(31,31,16,0,0,1024,1024,.5f,.5f,.55f,framevr::Rate4x4)==0);
    // Medium keeps the original radii at 2x2; each stronger level coarsens or widens the periphery.
    const auto medium=framevr::FoveationStrengthPreset(framevr::DefaultFoveationStrength);
    expect(medium.fixedRadius==.55f&&medium.gazeRadius==.35f&&medium.peripheralRate==2);
    for(int level=1;level<framevr::FoveationStrengthCount;++level){
        const auto weaker=framevr::FoveationStrengthPreset(level-1),stronger=framevr::FoveationStrengthPreset(level);
        expect(stronger.fixedRadius<=weaker.fixedRadius&&stronger.gazeRadius<=weaker.gazeRadius&&stronger.peripheralRate>=weaker.peripheralRate&&
               (stronger.fixedRadius<weaker.fixedRadius||stronger.peripheralRate>weaker.peripheralRate));
        expect(stronger.fixedRadius>=.35f&&stronger.gazeRadius>=.30f);
    }
    expect(framevr::FoveationStrengthPreset(-1).fixedRadius==.55f&&framevr::FoveationStrengthPreset(9).peripheralRate==2);
    // The added sky takes the same ellipse and rate as numbers.
    const auto skyFixed=framevr::SkyEdgeAt(.6f,.45f,.55f,false,framevr::Rate4x4);
    expect(skyFixed.x==.6f&&skyFixed.y==.45f&&skyFixed.radius==.55f&&skyFixed.block==4);
    expect(framevr::SkyEdgeAt(.5f,.5f,.55f,false,framevr::Rate2x2).block==2&&framevr::SkyEdgeAt(.5f,.5f,.55f,false,0).block==0);
    const auto skyGaze=framevr::SkyEdgeAt(.52f,.3f,.35f,true,framevr::Rate2x2);
    expect(skyGaze.x==.5f&&skyGaze.y==.25f&&skyGaze.radius==.35f+framevr::GazeQuantizationMargin);
    expect(framevr::SkyEdgeFull>2*std::sqrt(2.f));   // full quality to the far corner
    // Both eye label projections and their inverse rays must meet the same
    // creature anchor, including asymmetric FOV and a rotated world view.
    const auto attitude=Multiply(Yaw(.5f),Multiply({std::sin(.15f),0,0,std::cos(.15f)},{0,0,std::sin(.2f),std::cos(.2f)}));
    const Vec headOrigin{5,2,-7},anchor=headOrigin+Rotate(attitude,{1.2f,.8f,-6.f});
    for(int mode=0;mode<2;++mode)for(int e=0;e<2;++e){
        const Vec pos=headOrigin+Rotate(attitude,{e? .032f:-.032f,0,0});float view[16],proj[16],pixel[2];
        View(pos,attitude,view);Projection(e?-.7f:-.9f,e?.9f:.7f,-.8f,.8f,.05f,proj);
        if(mode)Projection(centered.left,centered.right,centered.down,centered.up,.05f,proj);
        const float xyz[]={anchor.x,anchor.y,anchor.z};
        expect(d2rcam::m4::ProjectToPixels(xyz,view,proj,1920,1080,pixel));
        const float x=2*pixel[0]/1920-1,y=1-2*pixel[1]/1080;
        const auto recovered=pos+Rotate(attitude,{((x+proj[8])/proj[0])*6,((y+proj[9])/proj[5])*6,-6});
        Near(recovered.x,anchor.x);Near(recovered.y,anchor.y);Near(recovered.z,anchor.z);
    }
    float labelView[16],labelProj[16],pixel[2];View({0,0,0},Yaw(0),labelView);Projection(-.8f,.8f,-.8f,.8f,.05f,labelProj);
    const float behind[]={0,0,1},tooNear[]={0,0,-.01f},badPoint[]={NAN,0,-1};
    expect(!d2rcam::m4::ProjectToPixels(behind,labelView,labelProj,1920,1080,pixel));
    expect(!d2rcam::m4::ProjectToPixels(tooNear,labelView,labelProj,1920,1080,pixel));
    expect(!d2rcam::m4::ProjectToPixels(badPoint,labelView,labelProj,1920,1080,pixel));
    {   // lens_culling: a Quest 3-like pair, drawn centred: the drawn area is narrower on the inner side and at the top, whole on the outer side and at the bottom
        using framevr::DrawnArea;using framevr::HeadsetArea;
        const auto rad=[&](float d){return d*pi/180;};
        const Fov left{rad(-54),rad(40),rad(-55),rad(44)},right{rad(-40),rad(54),rad(-55),rad(44)};
        const auto drawn=EnclosingSymmetricFov(left,right);
        const DrawnArea a=HeadsetArea(left,drawn),b=HeadsetArea(right,drawn);
        expect(a.left==0&&a.right<framevr::AreaSteps&&a.top>0&&a.bottom==framevr::AreaSteps);
        expect(b.right==framevr::AreaSteps&&b.left==framevr::AreaSteps-a.right&&b.top==a.top&&b.bottom==a.bottom);
        expect(a.Share()>.70f&&a.Share()<.80f);
        // Every ray of the headset's view, and the margin, is inside.
        const float x=(std::tan(left.right+framevr::HeadsetMargin)-std::tan(drawn.left))/(std::tan(drawn.right)-std::tan(drawn.left));
        const float y=(std::tan(drawn.up)-std::tan(left.up+framevr::HeadsetMargin))/(std::tan(drawn.up)-std::tan(drawn.down));
        expect(float(a.right)/framevr::AreaSteps>=x-1e-4f&&float(a.top)/framevr::AreaSteps<=y+1e-4f);
        expect(DrawnArea::Unpack(a.Pack())==a&&DrawnArea::Unpack(DrawnArea{}.Pack()).Whole());
        // Drawn as the headset reports it, or nothing usable reported: everything.
        expect(HeadsetArea(left,left).Whole()&&HeadsetArea({0,0,0,0},drawn).Whole()&&HeadsetArea({NAN,rad(40),rad(-55),rad(44)},drawn).Whole());
        expect(HeadsetArea({rad(54),rad(-40),rad(-55),rad(44)},drawn).Whole());
        const auto p=framevr::PixelsOf(a,0,0,1536,1536);
        expect(p.left==0&&p.right==a.right*12&&p.top==a.top*12&&p.bottom==1536);
        expect(framevr::Common({0,0,1000,1000},p)==framevr::AreaPixels{0,p.top,1000,1000});
        expect(framevr::Common({1500,0,1536,1536},p)==framevr::AreaPixels{});
        // The levels: Off is the whole picture, 1 to 4 the headset's rectangle with rounder corners, 5 to 8 inside it, each less.
        using framevr::EdgeCulledArea;
        expect(EdgeCulledArea(left,drawn,0).Whole()&&EdgeCulledArea(left,drawn,9).Whole()&&EdgeCulledArea({0,0,0,0},drawn,8).Whole());
        expect(framevr::MaxEdgeCullingLevel==8&&framevr::EdgeCullingLevelFrom(8)==8&&framevr::EdgeCullingLevelFrom(9)==9&&framevr::EdgeCullingLevelFrom(10)==0&&
               framevr::EdgeCullingLevelFrom(-1)==0&&framevr::EdgeCullingLevelFrom(1.5f)==0&&framevr::EdgeCullingLevelFrom(NAN)==0);
        float share=a.Share();
        for(int level=1;level<=framevr::MaxEdgeCullingLevel;++level) {
            const DrawnArea v=EdgeCulledArea(left,drawn,level),w=EdgeCulledArea(right,drawn,level);
            expect(v.Share()<share&&v.Share()>0&&v.corner>0&&!v.Whole()&&DrawnArea::Unpack(v.Pack())==v);share=v.Share();
            const bool sameSides=v.left==a.left&&v.top==a.top&&v.right==a.right&&v.bottom==a.bottom;
            expect(sameSides==(level<=4)&&v.left>=a.left&&v.top>=a.top&&v.right<=a.right&&v.bottom<=a.bottom);
            expect(w.left==framevr::AreaSteps-v.right&&w.right==framevr::AreaSteps-v.left&&w.top==v.top&&w.bottom==v.bottom&&w.corner==v.corner);
            // Straight ahead is drawn by both.
            expect(v.left<64&&v.right>64&&w.left<64&&w.right>64);
            // The corners' rectangles: no pixel inside the curve is in one, none twice, and together nearly all that is outside.
            const auto box=framevr::PixelsOf(v,0,0,512,512);const auto corners=framevr::CornersOf(v,0,0,512,512);
            framevr::CornerCache<framevr::AreaPixels> cache;
            const auto& cached=cache.Get(v,0,0,512,512);
            expect(cached.count==corners.count&&cached.rects==corners.rects);
            cache.Get(v,4,0,256,256);
            expect(&cached==&cache.Get(v,0,0,512,512));
            const float cx=float(v.left+v.right)*2,cy=float(v.top+v.bottom)*2,rx=float(v.right-v.left)*2,ry=float(v.bottom-v.top)*2,c=v.Corner();
            expect(corners.count>0&&corners.count<=int(corners.rects.size()));
            long long marked=0,wrong=0;
            for(int i=0;i<corners.count;++i) {
                const auto& r=corners.rects[size_t(i)];
                expect(r.left>=box.left&&r.top>=box.top&&r.right<=box.right&&r.bottom<=box.bottom&&r.left<r.right&&r.top<r.bottom);
                marked+=(long long)(r.right-r.left)*(r.bottom-r.top);
                for(int j=0;j<i;++j)expect(framevr::Common(r,corners.rects[size_t(j)])==framevr::AreaPixels{});
                for(int y=r.top;y<r.bottom;++y)for(int x=r.left;x<r.right;++x) {
                    const float px=std::max(std::fabs((float(x)+.5f-cx)/rx)-(1-c),0.f)/c,py=std::max(std::fabs((float(y)+.5f-cy)/ry)-(1-c),0.f)/c;
                    if(px*px+py*py<1)++wrong;
                }
            }
            int cleared=0;   // every rectangle once, in order, never more in a clear than a driver takes
            framevr::ClearInParts(corners.count,[&](int first,int count){expect(first==cleared&&count>0&&count<=framevr::RectsPerClear);cleared+=count;});
            expect(cleared==corners.count);
            const float outside=rx*2*ry*2*(1-pi/4)*c*c;
            expect(wrong==0&&float(marked)>outside*.8f&&float(marked)<=outside);
        }
        expect(framevr::CornersOf(a,0,0,512,512).count==0);
        // Automatic: the headset's own rectangle, its corners rounded only as far as the reported mesh allows.
        const auto fan=[&](){maskIndices.clear();for(uint32_t i=1;i+1<uint32_t(maskPoints.size());++i){maskIndices.push_back(0);maskIndices.push_back(i);maskIndices.push_back(i+1);}};
        const auto read=[&](framevr::LensMask& mask){return mask.Read(FakeMask,XR_NULL_HANDLE,0);};
        for(int i=0;i<32;++i){const float t=float(i)/32*2*pi;maskPoints.push_back({-.268f+std::cos(t),-.231f+1.1f*std::sin(t)});}
        fan();
        {
            framevr::LensMask mask;expect(read(mask));
            const DrawnArea v=mask.Area(left,drawn);
            expect(v.left==a.left&&v.top==a.top&&v.right==a.right&&v.bottom==a.bottom&&v.corner>0&&v.corner<=framevr::AreaSteps);
            expect(mask.Area(left,drawn)==v&&mask.Area({0,0,0,0},drawn).Whole());
            const float l=std::tan(drawn.left),r=std::tan(drawn.right),u=std::tan(drawn.up),d=std::tan(drawn.down),c=v.Corner();
            for(const auto& point:maskPoints) {
                const float px=(point.x-l)/(r-l)*framevr::AreaSteps,py=(u-point.y)/(u-d)*framevr::AreaSteps;
                const float qx=std::max(std::fabs((px*2-float(v.left+v.right))/float(v.right-v.left))-(1-c),0.f)/c;
                const float qy=std::max(std::fabs((py*2-float(v.top+v.bottom))/float(v.bottom-v.top))-(1-c),0.f)/c;
                expect(qx*qx+qy*qy<=1);
            }
        }
        {   // broken meshes: refused, and the rectangle alone stays
            framevr::LensMask mask;
            expect(!mask.Read(nullptr,XR_NULL_HANDLE,0)&&mask.Area(left,drawn)==a);
            maskIndices.back()=32;expect(!read(mask)&&mask.Area(left,drawn)==a);
            maskIndices.pop_back();expect(!read(mask));
            fan();maskPoints[5].x=NAN;expect(!read(mask)&&mask.Area(left,drawn)==a);
            maskPoints.clear();maskIndices.clear();expect(!read(mask)&&mask.Area(left,drawn)==a);
        }
        {   // a mesh as wide as the whole field of view: next to nothing to round
            maskPoints={{std::tan(left.left),std::tan(left.up)},{std::tan(left.right),std::tan(left.up)},{std::tan(left.right),std::tan(left.down)},{std::tan(left.left),std::tan(left.down)}};
            fan();
            framevr::LensMask mask;expect(read(mask)&&mask.Area(left,drawn).corner<=16);
        }
    }
    std::puts("OpenXR camera math passed");
}
