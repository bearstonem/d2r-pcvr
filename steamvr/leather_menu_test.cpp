#include "leather_menu.h"
#include <array>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
using namespace framevr;
static void Check(bool b,const char* label){if(!b){std::fprintf(stderr,"FAIL: %s\n",label);std::exit(1);}}
static bool Near(float a,float b,float e=1e-4f){return std::fabs(a-b)<=e;}
static bool Near(math::Vec a,math::Vec b,float e=1e-4f){return Near(a.x,b.x,e)&&Near(a.y,b.y,e)&&Near(a.z,b.z,e);}
struct Sim {
    leather::Reach g;leather::ReachInput in;leather::ReachOutput out;
    Sim(){in.time=1;in.session=7;in.epoch=1;in.active=in.tracked=in.allowed=true;in.head={0,1.7f,0};in.hand={-.23f,1.5f,.14f};}
    leather::ReachOutput Step(int n=1){while(n--){in.time+=.02;out=g.Step(in);}return out;}
};
int main(){
    using leather::OnSheet;
    using Names=std::vector<std::string>;
    // Which menus ride the leather (the panel names Cal's 2026-10 logs show).
    const Names hud{"EmoteWheelPanel","HUDPanel","HireablesPanel","MiniMenuPanel","TooltipsPanel"};
    auto with=[&](std::initializer_list<const char*> extra){Names n=hud;for(auto e:extra)n.push_back(e);return n;};
    Check(!OnSheet(hud),"the HUD alone is not a menu");
    Check(OnSheet(with({"UISwitcher"})),"the tabbed menu goes on the leather");
    for(auto page:{"PlayerInventoryExpansionLayout","SkillsTreePanel","CharacterStatsPanel","QuestLogPanelExpansion","DropGoldModal","HirelingInventory"})
        Check(OnSheet(with({"UISwitcher",page})),"every page and dialog of the tabbed menu stays on it");
    Check(OnSheet(with({"UISwitcher","HoradricCubeLayout"}))&&OnSheet(with({"HoradricCubeLayout","PlayerInventoryExpansionLayout"})),
          "a cube opened from the inventory stays on the leather");
    for(auto room:{"BankExpansionLayout","VendorPanelLayout","TradeLayout","GambleLayout","WaypointsPanelExpansion","NpcDialogPanel",
                   "ImbueItemsPanel","HireMenuPanel","ScrollSpeechPanel","ScrollOfInifuss"}) {
        Check(!OnSheet(with({room})),"world-opened panels keep the room panel");
        Check(!OnSheet(with({room,"HoradricCubeLayout","PlayerInventoryExpansionLayout"})),"a cube beside the stash stays in the room");
        Check(!OnSheet(with({"UISwitcher",room})),"a world panel over the tabbed menu takes the room panel");
    }
    Check(!OnSheet(with({"PlayerInventoryExpansionLayout"})),"the stash's inventory alone is not the tabbed menu");
    Check(OnSheet(with({"UISwitcher","AdvancedStatsPanel"}))&&OnSheet(with({"AdvancedStatsPanel","CharacterStatsPanel"})),
          "Advanced Stats (the stats button's Start) stays on the leather, even should the game close UISwitcher for it");
    Check(!OnSheet(with({"QuestLogPanelExpansion"})),"the quest log alone keeps its own handheld book");
    Check(!OnSheet(Names{"PauseLayout"})&&!OnSheet(Names{"CharacterSelectPanel","MainMenuPanel"}),"pause and title menus are not on it");

    // Right B: the mod closes the menu only when the game left the press unanswered,
    // and only with nothing but the tabbed menu and its pages open.
    {
        using leather::BackCloses;
        Check(BackCloses(with({"UISwitcher","ControllerOverlay","PlayerInventoryExpansionLayout"})),"the inventory page: B may close the menu");
        for(auto page:{"CharacterStatsPanel","AdvancedStatsPanel","SkillsTreePanel","QuestLogPanelExpansion","HirelingInventoryPanel","MercenaryInventoryLayout"})
            Check(BackCloses(with({"UISwitcher","ControllerOverlay",page})),"every page of the tabbed menu");
        Check(!BackCloses(hud)&&!BackCloses(with({"PlayerInventoryExpansionLayout"})),"no tabbed menu, nothing to close");
        for(auto own:{"HoradricCubeLayout","DropGoldModal","GoldTransferPanel","QuantityPanel","ConfirmationPanel","PauseLayout","SettingsPanel","SkillSelect","SomeNewPopup"})
            Check(!BackCloses(with({"UISwitcher","ControllerOverlay","PlayerInventoryExpansionLayout",own})),"a cube, dialog or options page keeps its own Back");
        leather::Back b;uint32_t changes=4;uint64_t t=1000;
        auto step=[&](bool pressed,bool dragging=false){return b.Step(true,pressed,dragging,changes,t);};
        Check(!step(true)&&b.Waiting(),"a press: the game goes first");
        t+=leather::BackWaitMs-1;Check(!step(true),"held, still waiting for the game");
        t+=1;Check(step(false)&&!b.Waiting(),"unanswered: the mod closes the menu, once");
        t+=1000;Check(!step(false),"nothing more");
        Check(!step(true),"a new press");++changes;t+=10;Check(!step(true)&&!b.Waiting(),"the game closed a panel: it answered B");
        t+=1000;Check(!step(true),"a held press never repeats");
        Check(!step(false)&&!step(true,true)&&!b.Waiting(),"no press during a laser drag");
        Check(!step(false)&&!step(true)&&b.Waiting(),"pressed again");
        t+=10;Check(!step(false,true)&&!b.Waiting(),"a drag after the press cancels it");
        Check(!step(false)&&!step(true)&&b.Waiting(),"and again");
        Check(!b.Step(false,false,false,changes,t)&&!b.Waiting(),"the menu closing resets it");
        t+=1000;Check(!step(false)&&!b.Waiting(),"nothing left over when it opens again");
    }
    {   // Premultiplied for the headset: the transparent surround adds nothing.
        std::vector<uint8_t> px{88,66,46,0, 200,100,50,255, 200,100,50,128, 255,255,255,1};
        leather::Premultiply(px);
        Check(px[0]==0&&px[1]==0&&px[2]==0&&px[3]==0,"alpha 0: black, whatever colour the cache kept");
        Check(px[4]==200&&px[5]==100&&px[6]==50&&px[7]==255,"solid hide unchanged");
        Check(px[8]==100&&px[9]==50&&px[10]==25&&px[11]==128,"half alpha: half colour, rounded");
        Check(px[12]==1&&px[13]==1&&px[14]==1&&px[15]==1,"colour never exceeds its alpha");
    }

    // The art: the stand-in's menu inside a Border; the game's hide from the cache.
    const auto stand=leather::PlaceholderArt();
    Check(stand.Valid()&&stand.width==leather::PlaceholderWidth&&stand.height==leather::PlaceholderHeight&&
          Near(stand.menuX,leather::PlaceholderWidth*leather::Border)&&Near(stand.menuY*2+stand.menuW*9/16,leather::PlaceholderHeight,.01f),
          "stand-in: the menu centred inside its border");
    const leather::Art hide{914,700,183.3f,219.f,624.7f};   // what prepare_leather.py makes of the Rogue hide
    Check(hide.Valid(),"the cached hide's layout is valid");
    for(const auto& bad:{leather::Art{0,700,1,1,100},leather::Art{1025,700,1,1,100},leather::Art{914,801,1,1,100},leather::Art{914,700,-1,1,100},
                         leather::Art{914,700,400,1,600},leather::Art{914,700,1,500,600},leather::Art{914,700,1,1,NAN},leather::Art{914,700,1,1,4}})
        Check(!bad.Valid(),"art that does not fit its picture or the atlas is refused");
    for(float mw:{.30f,.57f,.90f}) {
        const auto s=leather::Measure(hide,mw);
        Check(Near(s.menuWidth,mw)&&Near(s.menuHeight,mw*9/16),"the menu keeps its size");
        Check(Near(s.width,mw*914/624.7f,1e-3f)&&Near(s.width/s.height,914.f/700,1e-3f),"the hide grows round it, its own proportions");
        Check(Near(s.menuCentre.x,(183.3f+624.7f/2-457)*mw/624.7f,1e-4f)&&Near(s.menuCentre.y,(350-219-624.7f*9/32)*mw/624.7f,1e-4f),
              "menu centre from the hide's, y up");
    }
    {
        const auto s=leather::Measure(stand,.57f);
        Check(Near(s.menuCentre.x,0)&&Near(s.menuCentre.y,0,1e-4f)&&Near(s.width,.57f/(1-2*leather::Border),1e-4f),"stand-in centred, border round it");
        Check(Near(leather::Measure(leather::Art{},.57f).width,s.width),"no valid art: the stand-in's layout");
    }
    Check(Near(leather::Measure(hide,5).menuWidth,leather::MaxMenuWidth)&&Near(leather::Measure(hide,.1f).menuWidth,leather::MinMenuWidth)&&
          Near(leather::Measure(hide,NAN).menuWidth,leather::DefaultMenuWidth),"menu width clamped, nonfinite = default");
    Check(Near(leather::NormalizeTilt(200),leather::MaxTilt)&&Near(leather::NormalizeTilt(INFINITY),leather::DefaultTilt),"tilt clamped");

    // The cache file.
    {
        auto file=[](uint32_t format,uint32_t w,uint32_t h,float x,float y,float mw,size_t pixels) {
            std::vector<uint8_t> f{'P','V','L','H'};uint32_t head[4]{format,w,h,0};float menu[3]{x,y,mw};
            f.insert(f.end(),reinterpret_cast<uint8_t*>(head),reinterpret_cast<uint8_t*>(head)+16);
            f.insert(f.end(),reinterpret_cast<uint8_t*>(menu),reinterpret_cast<uint8_t*>(menu)+12);
            for(size_t i=0;i<pixels;++i)f.push_back(uint8_t(i));
            return f;
        };
        leather::Art art;std::vector<uint8_t> rgba;
        auto good=file(1,32,20,2,2,28,32*20*4);
        Check(leather::ParseCache(good.data(),good.size(),art,rgba)&&art.width==32&&art.height==20&&Near(art.menuW,28)&&
              rgba.size()==32*20*4&&rgba[5]==5,"a good cache reads its size, menu and pixels");
        auto shortFile=file(1,32,20,2,2,28,32*20*4-1);
        auto badMagic=good;badMagic[0]='X';
        auto newFormat=file(2,32,20,2,2,28,32*20*4);
        auto tooBig=file(1,2000,20,2,2,28,0);
        auto offPicture=file(1,32,20,10,2,28,32*20*4);
        for(auto* f:{&shortFile,&badMagic,&newFormat,&tooBig,&offPicture})
            Check(!leather::ParseCache(f->data(),f->size(),art,rgba),"a short, foreign, newer, oversized or misplaced cache is refused");
        Check(!leather::ParseCache(nullptr,0,art,rgba)&&art.width==32,"nothing read keeps the last art");
    }

    // The band of the canvas: the top of a tall one (Cal's 3072x3264), the middle of a wide one.
    {
        auto b=leather::Band(3072,3264);Check(b.x==0&&b.y==0&&b.w==3072&&b.h==1728,"tall canvas: its upper 16:9 band");
        b=leather::Band(1920,1080);Check(b.x==0&&b.y==0&&b.w==1920&&b.h==1080,"16:9 canvas: all of it");
        b=leather::Band(2560,1080);Check(b.w==1920&&b.h==1080&&b.x==320&&b.y==0,"wide canvas: centred 16:9");
        b=leather::Band(3072,3072);Check(b.x==0&&b.y==0&&b.w==3072&&b.h==1728,"the cube from the inventory: the same upper band (2026-10-29 capture)");
        b=leather::Band(0,100);Check(b.w==0&&b.h==0,"no canvas, no band");
    }
    // Below the band, down to the canvas's foot: a tooltip running past the band shows on.
    {
        const float bandHeight=.57f*9/16;
        auto f=leather::WithFoot(leather::Band(3072,3072),3072,bandHeight);
        Check(f.rect.x==0&&f.rect.y==0&&f.rect.w==3072&&f.rect.h==3072,"square canvas: the band and all below it");
        Check(Near(f.height,bandHeight*3072/1728)&&Near(f.drop,(f.height-bandHeight)*.5f),"the same metres per pixel, centre lowered by half the foot");
        Check(Near(f.height*.5f-f.drop,bandHeight*.5f),"the band's top stays where it was");
        f=leather::WithFoot(leather::Band(2560,2560),2560,.3f);
        Check(f.rect.h==2560&&Near(f.height,.3f*2560/1440),"a 2560 canvas too");
        f=leather::WithFoot(leather::Band(1920,1080),1080,bandHeight);
        Check(f.rect.h==1080&&Near(f.height,bandHeight)&&f.drop==0,"16:9: nothing below");
        f=leather::WithFoot(leather::Band(2560,1080),1080,bandHeight);
        Check(f.rect.x==320&&f.rect.h==1080&&f.drop==0,"wide: nothing below");
        f=leather::WithFoot({0,0,0,0},3072,bandHeight);Check(f.rect.h==0&&f.drop==0,"no band: nothing");
        f=leather::WithFoot(leather::Band(3072,3072),3072,NAN);Check(f.rect.h==1728&&f.drop==0,"a bad height: the band alone");
        f=leather::WithFoot(leather::Band(3072,3072),1000,bandHeight);Check(f.rect.h==1728&&f.drop==0,"a canvas shorter than the band: the band alone");
    }

    // The strap: the fist at the middle of the menu's left edge, the face as the quest log's.
    for(const auto& art:{hide,stand})for(float yaw:{-2.f,0.f,1.f})for(float tilt:{0.f,30.f}) {
        const auto grip=math::Multiply(math::Yaw(yaw),leather::AboutX(.6f));
        const math::Vec hand{.3f,1.1f,-.4f};
        const auto s=leather::Measure(art,.57f);
        const auto strapped=leather::Strap(hand,grip,art,.57f,tilt);
        const auto& sheet=strapped.sheet;const auto& menu=strapped.menu;
        const auto right=math::Rotate(sheet.q,{1,0,0}),face=math::Rotate(sheet.q,{0,0,1});
        const auto edge=menu.p-right*(s.menuWidth*.5f)-face*(leather::Raise+leather::Lift);
        Check(Near(edge,hand+right*leather::Gap,1e-5f),"the fist holds the leather at the menu's left edge, Gap short of it");
        Check(Near(menu.p,sheet.p+math::Rotate(sheet.q,s.menuCentre)+face*leather::Lift,1e-5f),"the menu sits on its spot of the leather, Lift in front");
        Check(Near(right,math::Rotate(grip,{1,0,0})),"the menu runs out to the right of the left fist");
        const auto quest=math::Rotate(grip,{0,1,0});
        const float lean=std::acos(std::clamp(math::Dot(face,quest),-1.f,1.f))*180/3.14159265f;
        Check(Near(lean,tilt,.05f),"tilt leans the face back from the quest log's");
        Check(Near(menu.q.w,sheet.q.w)&&Near(menu.q.x,sheet.q.x),"menu and leather face the same way");
    }
    // The HUD held with the menu (owner 2026-10-29): life / mana above the menu, the map
    // on the band's left edge above the fist.
    {
        const float w=.57f,h=w*9/16;const auto hud=leather::HudPlaces(w);
        Check(Near(hud.vitals.x,0)&&Near(hud.vitals.y-hud.vitalsHeight*.5f,h*.5f+leather::HudGap),"life / mana centred just above the menu");
        Check(Near(hud.vitalsWidth,.14f)&&Near(hud.vitalsWidth,2*hud.vitalsHeight),"slightly larger (14 cm, was 10), 2:1 as the wrist's picture");
        Check(Near(hud.map.x,-w*.5f)&&hud.map.x+hud.mapSize*.5f<-w*.5f+leather::MenuArtInset*w,"the map on the band's left edge, clear of the art");
        Check(Near(hud.map.y+hud.mapSize*.5f,h*.5f+leather::HudAbove)&&hud.map.y-hud.mapSize*.5f>.04f,"its top a little above the band, above the fist");
        Check(hud.vitals.x-hud.vitalsWidth*.5f>hud.map.x+hud.mapSize*.5f,"the two never overlap");
        Check(hud.map.z>0&&Near(hud.map.z,hud.vitals.z),"in front of the menu");
        Check(Near(leather::HudPlaces(NAN).map.x,leather::HudPlaces(leather::DefaultMenuWidth).map.x),"a bad width is the default's");
    }
    // Menu only (owner 2026-10-29): no hide, and the fist holds the menu art's own left edge.
    {
        using leather::Style;using leather::NormalizeStyle;
        Check(NormalizeStyle(0)==Style::Off&&NormalizeStyle(1)==Style::Hide&&NormalizeStyle(2)==Style::MenuOnly,"Off, On, Menu only");
        Check(NormalizeStyle(.4f)==Style::Hide&&NormalizeStyle(3)==Style::Hide&&NormalizeStyle(-1)==Style::Hide&&NormalizeStyle(NAN)==Style::Hide,
              "an odd value reads On");
        const auto grip=math::Multiply(math::Yaw(.7f),leather::AboutX(.6f));const math::Vec hand{.3f,1.1f,-.4f};
        const float width=.57f,inset=leather::MenuArtInset*width;
        const auto only=leather::Strap(hand,grip,hide,width,0,inset),with=leather::Strap(hand,grip,hide,width,0);
        const auto right=math::Rotate(only.menu.q,{1,0,0}),face=math::Rotate(only.menu.q,{0,0,1});
        const auto art=only.menu.p-right*(width*.5f-inset)-face*(leather::Raise+leather::Lift);
        Check(Near(art,hand+right*leather::Gap,1e-5f),"menu only: the art's left edge (12.5% in) in the fist, Gap short of it");
        Check(Near(only.menu.p,with.menu.p-right*inset,1e-5f),"menu only: the menu slid toward the hand by the see-through margin");
        Check(Near(leather::MenuArtInset,.125f),"the art starts 384 of 3072 in");
        Check(Near(leather::Strap(hand,grip,hide,width,0,-1).menu.p,with.menu.p,1e-5f)&&
              Near(leather::Strap(hand,grip,hide,width,0,NAN).menu.p,with.menu.p,1e-5f),"a bad inset is none");
        leather::Holder h;h.Step(hand,grip,true,hide,width,0,inset);Check(Near(h.Get().menu.p,only.menu.p,1e-5f),"the holder passes the inset");
    }
    {
        leather::Holder h;Check(!h.Placed(),"nothing to show before a tracked hand");
        h.Step({0,1,0},{0,0,0,1},false,hide,.57f,0);Check(!h.Placed(),"untracked first frame is not latched");
        h.Step({0,1,0},{0,0,0,2},true,hide,.57f,0);
        Check(h.Placed()&&Near(h.Get().sheet.p,leather::Strap({0,1,0},{0,0,0,1},hide,.57f,0).sheet.p),"follows the hand, grip normalized");
        const auto held=h.Get();h.Step({5,5,5},{0,0,0,1},false,hide,.57f,0);
        Check(Near(h.Get().sheet.p,held.sheet.p)&&Near(h.Get().menu.p,held.menu.p),"a lost hand leaves the leather where it was");
        h.Step({NAN,1,0},{0,0,0,1},true,hide,.57f,0);Check(Near(h.Get().menu.p,held.menu.p),"a nonfinite pose is ignored");
        h.Open();Check(!h.Placed(),"a new menu waits for the hand again");
    }

    // Opening it: left hand over the left shoulder, a fresh grip.
    for(float yaw:{-2.f,0.f,2.f}) {
        Sim s;s.in.heading=math::Yaw(yaw);s.in.head={2,1.2f,-4};
        s.in.hand=s.in.head+math::Rotate(s.in.heading,{-.23f,-.2f,.14f});
        s.Step(10);Check(!s.out.block&&!s.out.open,"over the shoulder without grip leaves combat free");
        s.in.grip=1;Check(s.Step().open&&s.out.block,"grip over the left shoulder opens the menu at any yaw");
        for(int i=0;i<15;++i)Check(!s.Step().open&&s.out.block,"held grip never opens twice");
        s.in.grip=0;Check(!s.Step().block,"release frees the hand");
    }
    for(math::Vec p:{math::Vec{.23f,1.5f,.14f},math::Vec{-.23f,1.5f,-.14f},math::Vec{-.23f,.9f,.14f},math::Vec{0,1.5f,.14f},math::Vec{-.9f,1.5f,.14f}}) {
        Sim s;s.in.hand=p;s.Step(10);s.in.grip=1;
        Check(!s.Step().open&&!s.out.block,"right shoulder, front, hip, behind the head and far out are not the leather");
    }
    {   // A dwell is needed: the first frame in reach after arriving is not enough.
        Sim t;t.in.hand.z=-.2f;t.Step(10);t.in.hand.z=.14f;t.in.grip=1;Check(!t.Step().open,"no open on the frame the hand arrives");}
    {Sim s;s.in.grip=1;s.Step(10);Check(!s.out.open,"grip held when it becomes possible cannot open");
     s.in.grip=0;s.Step();s.in.grip=1;Check(s.Step().open,"a fresh press after release opens");}
    {Sim s;s.in.hand.z=-.2f;s.Step(10);s.in.grip=1;s.Step();s.in.hand.z=.14f;
     for(int i=0;i<15;++i)Check(!s.Step().open,"arriving with grip held cannot open");}
    {Sim s;s.Step(10);s.in.allowed=false;s.in.grip=1;Check(!s.Step().open,"wheel, bottle, holster or pending action prevent it");
     s.in.allowed=true;Check(!s.Step().open,"and cannot replay the held press after");}
    {Sim s;s.Step(10);s.in.tracked=false;s.in.grip=1;s.Step();s.in.tracked=true;
     for(int i=0;i<12;++i)Check(!s.Step().open,"tracking return with grip held cannot open");}
    for(int change=0;change<2;++change){Sim s;s.Step(10);s.in.grip=1;if(change)++s.in.session;else ++s.in.epoch;
        Check(!s.Step().open,"recenter or session change consumes the press");}
    {Sim s;s.Step(10);s.in.time+=1;s.in.grip=1;Check(!s.Step().open,"a frame hitch cannot replay it");}

    // The stand-in hide: transparent beyond its edge, solid under the menu band.
    {
        const int w=leather::PlaceholderWidth,h=leather::PlaceholderHeight;const auto px=leather::PaintPlaceholder(w,h);
        Check(px.size()==size_t(w)*h*4,"RGBA of the requested size");
        auto at=[&](int x,int y){return &px[(size_t(y)*w+x)*4];};
        Check(at(0,0)[3]==0&&at(w-1,h-1)[3]==0&&at(w-1,0)[3]==0&&at(0,h-1)[3]==0,"corners are outside the hide");
        bool solid=true;
        for(int y=int(stand.menuY);y<int(stand.menuY+stand.menuW*9/16);y+=7)for(int x=int(stand.menuX);x<int(stand.menuX+stand.menuW);x+=7)
            solid=solid&&at(x,y)[3]==255;
        Check(solid,"the whole menu band is on leather");
        const auto* c=at(w/2,h/2);Check(c[0]>c[1]&&c[1]>c[2]&&c[0]>40,"brown");
        Check(leather::PaintPlaceholder(0,5).empty(),"no size, no pixels");
    }
    // Left-handed play (hand_role.h): the menu held in the RIGHT hand - the mirror image of all of the above,
    // with the menu itself still reading left to right.
    {
        const auto mirrorP=[](math::Vec v){return math::Vec{-v.x,v.y,v.z};};
        const auto mirrorQ=[](math::Quat q){return math::Quat{q.x,-q.y,-q.z,q.w};};   // the same turn in the mirror x -> -x
        for(const auto& art:{hide,stand})for(float yaw:{-2.f,0.f,1.f})for(float tilt:{0.f,30.f})for(float inset:{0.f,leather::MenuArtInset*.57f}) {
            const auto grip=math::Multiply(math::Yaw(yaw),leather::AboutX(.6f));
            const math::Vec hand{-.3f,1.1f,-.4f};
            const auto s=leather::Measure(art,.57f);
            const auto left=leather::Strap(hand,grip,art,.57f,tilt,inset);
            const auto right=leather::Strap(mirrorP(hand),mirrorQ(grip),art,.57f,tilt,inset,true);
            Check(Near(right.menu.p,mirrorP(left.menu.p),1e-5f),"right hand: the menu's centre is the left hand's in a mirror");
            const auto face=math::Rotate(right.menu.q,{0,0,1}),across=math::Rotate(right.menu.q,{1,0,0}),up=math::Rotate(right.menu.q,{0,1,0});
            Check(Near(face,mirrorP(math::Rotate(left.menu.q,{0,0,1})),1e-5f)&&Near(up,mirrorP(math::Rotate(left.menu.q,{0,1,0})),1e-5f),"it faces and stands the mirrored way");
            const auto leftAcross=math::Rotate(left.menu.q,{1,0,0});
            Check(Near(across,math::Vec{leftAcross.x,-leftAcross.y,-leftAcross.z},1e-5f),"and still reads left to right: the picture itself is never mirrored");
            const auto edge=right.menu.p+across*(s.menuWidth*.5f-inset)-face*(leather::Raise+leather::Lift);
            Check(Near(edge,mirrorP(hand)-across*leather::Gap,1e-5f),"the right fist holds the menu's RIGHT edge (the art's with Menu only), Gap short of it");
            Check(Near(right.menu.p,right.sheet.p+math::Rotate(right.sheet.q,s.menuCentre)+face*leather::Lift,1e-5f),"the menu on its spot of the leather, as in the left hand");
            Check(Near(leather::Strap(hand,grip,art,.57f,tilt,inset,false).menu.p,left.menu.p,1e-7f),"OFF: the left hand's strap is what it was");
        }
        const float w=.57f;const auto hud=leather::HudPlaces(w),mirrored=leather::HudPlaces(w,true);
        Check(Near(mirrored.map.x,w*.5f)&&Near(mirrored.map.x,-hud.map.x)&&Near(mirrored.map.y,hud.map.y)&&Near(mirrored.map.z,hud.map.z),"the held map over the right fist: the band's right edge");
        Check(mirrored.map.x-mirrored.mapSize*.5f>w*.5f-leather::MenuArtInset*w,"clear of the art there too");
        Check(Near(mirrored.vitals,hud.vitals)&&Near(mirrored.vitalsWidth,hud.vitalsWidth),"life / mana stay centred above the menu");
        leather::Holder h;h.Step({.3f,1,0},{0,0,0,1},true,hide,.57f,0,0,true);
        Check(h.Placed()&&Near(h.Get().menu.p,leather::Strap({.3f,1,0},{0,0,0,1},hide,.57f,0,0,true).menu.p)&&h.Get().menu.p.x<.3f,"the holder straps it to the right hand, the menu to its left");
        // the reach: the right hand over the right shoulder, the left shoulder's volume mirrored
        const math::Vec head{.4f,1.7f,-.2f};
        for(float yaw:{-1.f,0.f,2.f})for(float x=-.6f;x<=.6f;x+=.04f)for(float y=-.5f;y<=.3f;y+=.06f)for(float z=-.1f;z<=.5f;z+=.04f) {
            const auto heading=math::Yaw(yaw);
            const math::Vec local{x,y,z};
            Check(leather::OverRightShoulder(head+math::Rotate(heading,local),head,heading)==leather::OverLeftShoulder(head+math::Rotate(heading,mirrorP(local)),head,heading),
                  "over the right shoulder is over the left shoulder in a mirror");
        }
        Check(!leather::OverRightShoulder({NAN,0,0},head,{0,0,0,1})&&!leather::OverRightShoulder({0,0,0},{NAN,0,0},{0,0,0,1}),"a nonfinite hand or head is nowhere");
        Sim s;s.in.right=true;s.in.hand={.23f,1.5f,.14f};s.Step(10);s.in.grip=1;
        Check(s.Step().open,"left-handed: the right hand behind the right shoulder and a fresh grip opens it (and puts it away)");
        Sim wrong;wrong.in.right=true;wrong.Step(10);wrong.in.grip=1;   // the fixture's hand: behind the LEFT shoulder
        Check(!wrong.Step().open&&!wrong.out.inReach,"not over the left shoulder then");
        Sim asBefore;asBefore.Step(10);asBefore.in.grip=1;Check(asBefore.Step().open,"OFF: the left shoulder, as before");
    }
    // A swing with the menu open closes it; pointing, carrying and tracking jumps do not.
    {
        struct Swing {
            leather::SwingClose g;leather::SwingInput in;
            Swing(){in.time=5;in.open=in.tracked=in.velocityKnown=true;in.hand={.3f,1.2f,-.3f};Move(0,60);}
            int Move(float speed,int frames,float dt=1.f/90){   // how many times it closed
                int closed=0;
                while(frames--){in.time+=dt;in.hand.x+=speed*dt;in.velocity={speed,0,0};closed+=g.Step(in);}
                return closed;
            }
        };
        Swing s;
        Check(s.Move(4,12)==1,"a swing closes the menu, once");
        Check(s.Move(4,40)==0,"not again while the game closes it");
        s.Move(0,90);Check(s.Move(-4,12)==1,"still open a second later: the next swing asks again");
        Swing slow;Check(slow.Move(2,120)==0,"moving the laser hand about is not a swing");
        Swing twitch;for(int i=0;i<10;++i)Check(twitch.Move(4,4)==0&&twitch.Move(0,4)==0,"short twitches do not add up");
        Swing held;held.in.held=true;Check(held.Move(4,60)==0,"not with an item on the cursor, a drag or VR Settings");
        held.in.held=false;Check(held.Move(4,4)==0&&held.Move(4,8)==1,"let go: only the travel after it counts");
        Swing lost;lost.in.tracked=false;Check(lost.Move(4,60)==0,"not from a lost hand");
        Swing jump;jump.in.hand.x+=2;Check(jump.Move(0,3)==0,"a recentred room is not a swing");
        Swing gap;Check(gap.Move(4,5,.2f)==0,"nor is a gap in the frames");
        Swing plain;plain.in.velocityKnown=false;Check(plain.Move(4,12)==1,"without a runtime velocity, from the travel");
        Swing shut;shut.in.open=false;Check(shut.Move(4,60)==0,"nothing with the menu closed");
        shut.in.open=true;Check(shut.Move(4,30)==0,"nor in the moment it opens");
        Swing bad;bad.in.hand.y=NAN;Check(bad.Move(4,30)==0,"a nonfinite hand is no swing");
    }
    // Left open and out of view: closed after two seconds, or at once by a swing, wherever the hand is.
    {
        using leather::Closing;
        struct Auto {
            leather::AutoClose g;leather::AutoCloseInput in;int swings=0,closed=0;
            Auto(){in.swing.time=5;in.swing.open=in.swing.tracked=in.swing.velocityKnown=in.tracked=true;in.head={0,1.7f,0};in.swing.hand={.3f,1.2f,-.3f};
                in.menu={{.05f,1.4f,-.45f},leather::AboutX(-.588f)};Look();Move(0,60);}   // 54 cm off, facing the head
            void Look(){in.look=leather::AboutX(-.5f);}              // down at the menu held in front
            void Over(){in.look=leather::AboutX(.2f);}               // well over it, its lower half still in the picture
            void Ahead(){in.look=math::Yaw(-1.9f);}                  // turned away from it, the hand where it was: out of view
            static std::array<leather::LookEye,2> Eyes(math::Vec head,math::Quat look) {   // a headset's, 54 degrees to every side
                const auto right=math::Rotate(look,{.032f,0,0});
                return {{{head-right,look,-1.376f,1.376f,-1.376f,1.376f},{head+right,look,-1.376f,1.376f,-1.376f,1.376f}}};
            }
            void Move(float speed,int frames) {
                swings=closed=0;
                while(frames--) {
                    in.swing.time+=1./90;in.swing.hand.x+=speed/90;in.swing.velocity={speed,0,0};
                    in.eyes=Eyes(in.head,in.look);const auto c=g.Step(in);swings+=c==Closing::Swing;closed+=c==Closing::Unseen;
                }
            }
        };
        Auto read;read.Move(0,900);Check(!read.g.Away()&&!read.closed,"looked at: it stays open");
        read.Move(4,12);Check(!read.swings&&!read.closed,"a swing while looking at it leaves it open");
        read.Ahead();read.Move(4,12);Check(read.swings==1,"looking away right after: the next swing closes it at once");
        Auto low;low.in.menu={{-.1f,.9f,-.2f},leather::AboutX(-1.3f)};low.in.look=leather::AboutX(-1.3f);low.Move(0,900);Check(!low.closed,"held low and looked at: it stays open");
        // The orbs and the durability figure above the menu, looked at with the head still a little over them.
        Auto orbs;orbs.in.look=leather::AboutX(-.09f);orbs.Move(0,900);Check(!orbs.g.Unseen()&&!orbs.closed,"the orbs above it are the menu: it stays open");
        orbs.in.look=math::Multiply(math::Yaw(-.2f),leather::AboutX(-.15f));orbs.Move(0,900);Check(!orbs.closed,"so is the durability figure beside them");
        {   // near the face the menu is wide: its corners and orbs were more than 30 degrees off its middle
            const leather::Placement menu{{0,0,-.36f},{0,0,0,1}};
            const auto at=[&](float x,float y){const math::Quat q=math::Multiply(math::Yaw(-std::atan2(x,.36f)),leather::AboutX(std::atan2(y,std::hypot(x,.36f))));return leather::LookCos({},q,menu,.57f);};
            for(const auto& p:{math::Vec{0,0,0},math::Vec{.21f,.15f,0},math::Vec{-.21f,-.15f,0},math::Vec{.05f,.23f,0},math::Vec{.13f,.2f,0},math::Vec{.1f,-.25f,0}})
                Check(at(p.x,p.y)>leather::BackCos,"corners, orbs, durability and a tooltip past the foot are on the menu");
            Check(at(.6f,0)<leather::StrikeCos&&at(-.6f,0)<leather::StrikeCos&&at(0,.6f)<leather::StrikeCos,"well past an edge is not");
            Check(leather::LookCos({},{0,1,0,0},menu,.57f)<0,"nor is behind the head");
        }
        {   // what of it the headset shows
            const leather::Placement menu{{0,0,-.5f},{0,0,0,1}};
            const auto shown=[&](math::Quat look){return leather::InView(Auto::Eyes({},look),menu,.57f);};
            Check(shown({0,0,0,1})>1,"faced: all of it, and the orbs over it");
            Check(shown(leather::AboutX(.9f))>.1f&&shown(leather::AboutX(.9f))<.9f,"the head 52 degrees over it: a part");
            Check(shown(leather::AboutX(1.15f))>leather::BackShare,"only the orbs and its top: still in view");
            Check(shown(leather::AboutX(1.5f))==0&&shown(math::Yaw(-1.9f))==0&&shown({0,1,0,0})==0,"past the edge of the picture or behind the head: nothing");
            Check(leather::InView(Auto::Eyes({0,0,-1},{0,1,0,0}),menu,.57f)==0,"nor from its back, where it is not drawn");
            auto none=Auto::Eyes({},{0,0,0,1});none[0].right=none[0].left;Check(leather::InView(none,menu,.57f)==1,"no picture yet is not out of view");
        }
        // The eyes read on where the head stops (Piotrek, 2027-01-01: "i change skills or check char and it closes").
        Auto over;over.Over();over.Move(0,900);Check(over.g.Away()&&!over.g.Unseen()&&!over.closed,"the head well over it, part of it in the picture: it stays open");
        // Straight ahead over a menu held up like a shield: a swing at what is there strikes, and the menu stays.
        Auto shield;shield.in.look={0,0,0,1};shield.Move(0,900);Check(shield.g.Away()&&!shield.g.Unseen()&&!shield.closed,"held like a shield: it stays open, and the weapon strikes");
        shield.Move(4,12);shield.in.struck=true;const int swung=shield.swings;shield.Move(0,1);Check(!swung&&!shield.swings,"a swing or a hit past it leaves it open");
        Auto down;down.in.menu={{-.25f,.75f,-.05f},leather::AboutX(-1.4f)};down.in.look={0,0,0,1};down.Move(0,170);Check(down.g.Unseen()&&!down.closed,"the hand let down, looking ahead: out of view");
        down.Move(0,20);Check(down.closed==1,"and two seconds later closed");
        Auto a;a.Ahead();a.Move(0,170);Check(a.g.Unseen()&&!a.closed,"turned away from it, not yet two seconds");
        a.Move(0,20);Check(a.closed==1&&!a.swings,"two seconds with the hand still up: closed, once");
        Auto s;s.Ahead();s.Move(0,5);s.Move(4,12);Check(s.swings==1&&!s.closed,"a swing with it out of view: closed at once");
        Auto hit;hit.Ahead();hit.Move(0,5);hit.in.struck=true;hit.Move(0,1);Check(hit.swings==1,"a hit by the wrist alone closes it as a swing does");
        hit.Move(0,30);Check(!hit.swings,"more hits while the game closes it ask nothing more");
        Auto seen;seen.in.struck=true;seen.Move(0,90);Check(!seen.swings&&!seen.closed,"no hit closes it in view");
        Auto back;back.Ahead();back.Move(0,150);back.Look();back.Move(0,5);back.Ahead();back.Move(0,150);
        Check(!back.closed,"in view again in between: the two seconds start over");
        Auto item;item.Ahead();item.in.swing.held=true;item.Move(0,900);Check(!item.closed,"not with an item on the cursor");
        item.in.swing.held=false;item.Move(0,170);Check(!item.closed,"let go: the two seconds start then");
        item.Move(0,20);Check(item.closed==1,"and then it closes");
        Auto used;used.Ahead();used.Move(0,150);used.in.used=true;used.Move(0,3);used.in.used=false;used.Move(0,150);Check(!used.closed,"a trigger pull on it starts them over");
        Auto skills;skills.Ahead();skills.in.skills=true;skills.Move(0,900);Check(!skills.closed,"a skill page stays open, in view or not");
        skills.in.skills=false;skills.Move(0,170);Check(!skills.closed,"another page: the two seconds start then");
        skills.Move(0,20);Check(skills.closed==1,"and it closes as before");
        Auto struck;struck.Ahead();struck.in.skills=true;struck.Move(0,200);struck.Move(4,12);Check(struck.swings==1,"a swing with it out of view closes a skill page too");
        using Pages=std::vector<std::string>;
        Check(leather::SkillPage(Pages{"UISwitcher","SkillsTreePanel"})&&leather::SkillPage(Pages{"UISwitcher","SkillSelect"})&&
              !leather::SkillPage(Pages{"UISwitcher","PlayerInventoryExpansionLayout"})&&!leather::SkillPage(Pages{}),"the skill pages, not the inventory");
        Auto fresh;fresh.g.Reset();fresh.Ahead();fresh.Move(0,350);Check(!fresh.closed,"just opened and not in view yet: twice as long");
        fresh.Move(0,20);Check(fresh.closed==1,"then it closes too");
        Auto lost;lost.Ahead();lost.Move(0,5);lost.in.tracked=false;lost.Look();lost.Move(0,190);Check(lost.closed==1,"a lost head keeps looking where it did");
        Auto off;off.Ahead();off.in.seconds=0;off.Move(0,900);off.Move(4,12);Check(!off.closed&&!off.swings,"0: never");
        Auto shut;shut.Ahead();shut.in.swing.open=false;shut.Move(0,900);Check(!shut.closed,"nothing with the menu closed");
        Auto bad;bad.Ahead();bad.in.menu.p.y=NAN;bad.Move(0,900);Check(!bad.closed,"a nonfinite menu is not out of view");
        Check(leather::NormalizeAutoClose(NAN)==2&&leather::NormalizeAutoClose(-1)==0&&leather::NormalizeAutoClose(0)==0&&
              leather::NormalizeAutoClose(.1f)==.5f&&leather::NormalizeAutoClose(99)==10&&leather::NormalizeAutoClose(3)==3,"leather_auto_close is kept in range");
    }
    std::puts("Leather menu: out of view it closes, after two seconds or at once on a swing (travel at speed, one per second; not pointing, drags, lost hands or jumps)");
    std::puts("Leather menu: left-handed, the mirror image in the right hand (strap, held HUD, shoulder reach)");
    std::puts("Leather menu: tabbed menu and cube on the sheet, world panels in the room, Right B fallback (unanswered presses, pages only, drags), premultiplied hide, 16:9 band, stand-in and cached hide layouts, cache file, strap at the menu edge and tilt, held/lost hand, left-shoulder grip with fresh-press/dwell/tracking guards, stand-in hide passed");
}
