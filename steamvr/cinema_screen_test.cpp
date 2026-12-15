#include "cinema_screen.h"
#include "native_panels.h"
#include "panel_input_mode.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>
using namespace framevr;
using cinema::Signal;
static void Check(bool ok,const std::string& label){if(!ok){std::fprintf(stderr,"FAIL: %s\n",label.c_str());std::exit(1);}}
static bool Near(double a,double b,double within=1e-4){return std::fabs(a-b)<=within;}
static std::string Slurp(const char* path){   // line ends as LF, whatever the checkout wrote
    std::ifstream f(path,std::ios::binary);std::string text{std::istreambuf_iterator<char>(f),{}};
    std::erase(text,'\r');return text;
}
// A source file holds the line (whitespace as written).
static void Has(const std::string& text,const char* file,const char* line,const char* label){
    Check(text.find(line)!=std::string::npos,std::string(file)+": "+label+" (missing: "+line+")");
}

struct Ui {const char* target;const char* command;const char* text;};
// Replays UI messages through Classify and a tracker, one millisecond apart from `at`.
static bool Replay(cinema::Tracker& t,const std::vector<Ui>& messages,uint64_t& at){
    for(const auto& m:messages)t.Message(cinema::Classify(m.target,m.command,m.text),at++);
    return t.Playing();
}

int main(int argc,char** argv){
    Check(argc>=4,"usage: transport.cpp vrcam.cpp gamestate.cpp");
    {   // The messages the game sent in the owner's logs.
        Check(cinema::Classify("MoviePlayerMessage","Play","")==Signal::Start,"a movie played starts a cinematic");
        Check(cinema::Classify("MoviePlayerMessage","PlayLooped","")==Signal::End,"the title screen's loop is a menu, not a cinematic");
        Check(cinema::Classify("MoviePlayerMessage","Cancel","")==Signal::End,"Cancel ends it");
        Check(cinema::Classify("MoviePlayerMessage","DisableHoldToSkip","")==Signal::None,"hold-to-skip changes nothing");
        Check(cinema::Classify("Cinematics","MovieComplete","")==Signal::End,"an act video complete");
        Check(cinema::Classify("Cinematics","Close","")==Signal::End,"the main menu's Cinematics left");
        Check(cinema::Classify("FrontEndNavigation","ToFrontEnd","")==Signal::End,"menus");
        Check(cinema::Classify("PanelManager","UnloadAll","")==Signal::End,"every panel gone");
        for(const char* panel:{"InGameMoviePlayerPanel","MoviePlayerPanel","LogoMenuPanel"}) {
            Check(cinema::Classify("PanelManager","ClosePanel",panel)==Signal::End,std::string(panel)+" closed ends it");
            Check(cinema::Classify("PanelManager","UnloadPanel",panel)==Signal::End,std::string(panel)+" unloaded ends it");
            Check(cinema::Classify("PanelManager","OpenPanel",panel)==Signal::None,std::string(panel)+" opened is not a movie yet");
        }
        // The in-game movie panel is open all game (it is in every "menu OPEN" list): only a movie counts.
        Check(cinema::Classify("PanelManager","ClosePanel","NpcDialogPanel")==Signal::None,"other panels change nothing");
        Check(cinema::Classify("ProgressionMessage","PlayVideo","")==Signal::None,"the request alone waits for the movie's own Play");
        Check(cinema::Classify("LogoMenu","NextMovie","")==Signal::None,"the next logo: still playing");
        Check(cinema::Classify("InputMessage","Play","")==Signal::None,"another target's Play is not a movie");
    }
    {   // 2026-10-15 16:40:57: Meshif's boat to Kurast - the Act II -> III video in a game.
        cinema::Tracker t;uint64_t at=1000;
        Check(Replay(t,{{"PanelManager","ClosePanel","NpcDialogPanel"},{"ProgressionMessage","PlayVideo",""},
                        {"MoviePlayerMessage","Play",""}},at),"the act video plays");
        Check(!Replay(t,{{"Cinematics","MovieComplete",""}},at),"and ends with MovieComplete");
    }
    {   // 2026-10-14 16:24: a first launch - the logos, the title screen, calibration, the intro, the main menu.
        cinema::Tracker t;uint64_t at=1000;
        Check(Replay(t,{{"PanelManager","OpenPanel","LogoMenuPanel"},{"MoviePlayerMessage","Play",""},
                        {"MoviePlayerMessage","DisableHoldToSkip",""},{"LogoMenu","NextMovie",""}},at),"the logos play");
        Check(!Replay(t,{{"PanelManager","ClosePanel","LogoMenuPanel"},{"MoviePlayerMessage","Cancel",""},
                         {"PanelManager","OpenExclusivePanel","TitleScreenPanel"},{"MoviePlayerMessage","PlayLooped",""}},at),
              "the title screen's loop is the menu panel's");
        Check(Replay(t,{{"PanelManager","UnloadPanel","GammaCalibrationPanel"},{"LogoMenu","PlayIntro",""},{"MoviePlayerMessage","Play",""}},at),
              "the intro plays");
        Check(!Replay(t,{{"PanelManager","UnloadPanel","LogoMenuPanel"},{"PanelManager","OpenPanel","TitleScreenPanel"}},at),
              "and ends as its panel goes");
    }
    {   // A launch that skips the logos: the panel opens and goes, no movie.
        cinema::Tracker t;uint64_t at=1000;
        Check(!Replay(t,{{"PanelManager","OpenPanel","LogoMenuPanel"},{"PanelManager","UnloadPanel","LogoMenuPanel"},
                         {"MoviePlayerMessage","Cancel",""},{"PanelManager","OpenExclusivePanel","TitleScreenPanel"}},at),"nothing plays");
    }
    {   // The main menu's Cinematics: picked, played, left (2026-10-15 23:23 opened and closed it).
        cinema::Tracker t;uint64_t at=1000;
        Check(!Replay(t,{{"FrontEndNavigation","ToCinematics",""},{"PanelManager","OpenPanel","CinematicsModal"},
                         {"PanelManager","OpenPanel","MoviePlayerPanel"}},at),"the list is a menu");
        Check(Replay(t,{{"MoviePlayerMessage","Play",""}},at),"one picked plays");
        Check(!Replay(t,{{"Cinematics","Close",""},{"PanelManager","UnloadPanel","MoviePlayerPanel"}},at),"leaving the list ends it");
    }
    {   // A game left during a video: every panel unloaded.
        cinema::Tracker t;uint64_t at=1000;
        Replay(t,{{"MoviePlayerMessage","Play",""}},at);
        Check(!Replay(t,{{"PanelManager","UnloadPanel","InGameMoviePlayerPanel"}},at),"the in-game movie panel unloaded ends it");
    }
    {   // Changes are told once each way.
        cinema::Tracker t;
        auto c=t.Message(Signal::Start,10);Check(c.changed&&c.playing&&c.why==cinema::Why::Message,"a start is a change");
        c=t.Message(Signal::Start,20);Check(!c.changed&&c.playing&&t.Since()==20,"a second movie (the next logo) is no change, timed anew");
        c=t.Message(Signal::End,30);Check(c.changed&&!c.playing,"an end is a change");
        c=t.Message(Signal::End,40);Check(!c.changed,"a second end is none");
        c=t.Message(Signal::None,50);Check(!c.changed&&!t.Playing(),"no signal, nothing");
    }
    {   // The failsafe in a game: no world is drawn while a movie plays.
        using T=cinema::Tracker;
        cinema::Tracker t;t.Message(Signal::Start,1000);
        for(uint64_t now=1000;now<1000+T::GraceMs;now+=11)Check(!t.WorldDrawn(now).changed,"frames on their way when it starts end nothing");
        Check(t.Playing(),"still playing after the grace");
        // A few stray draws, then a gap: no end.
        uint64_t now=1000+T::GraceMs+100;
        for(int i=0;i<10;++i,now+=11)t.WorldDrawn(now);
        now+=T::GapMs+50;
        for(int i=0;i<40;++i,now+=11)Check(!t.WorldDrawn(now).changed,"a run of draws begun again after a gap");
        Check(t.Playing(),"440 ms of world is not yet the game back");
        cinema::Change last;
        for(int i=0;i<40&&t.Playing();++i,now+=11)last=t.WorldDrawn(now);
        Check(!t.Playing()&&last.changed&&last.why==cinema::Why::WorldDrawn,"750 ms of world drawn ends a cinematic whose end was missed");
        Check(!t.WorldDrawn(now+11).changed,"drawn on, nothing more");
        // Not playing: draws do nothing.
        cinema::Tracker idle;Check(!idle.WorldDrawn(5000).changed&&!idle.Playing(),"no cinematic, no change");
    }
    {   // The cap.
        using T=cinema::Tracker;
        cinema::Tracker t;t.Message(Signal::Start,1000);
        Check(!t.Tick(1000+T::MaxMs-1).changed&&t.Playing(),"under the cap: playing");
        const auto c=t.Tick(1000+T::MaxMs);
        Check(c.changed&&!c.playing&&c.why==cinema::Why::TooLong,"past the cap: over");
        Check(T::MaxMs>=6*60*1000,"the cap is longer than any of D2R's cinematics");
        Check(*cinema::Reason(cinema::Why::WorldDrawn)&&*cinema::Reason(cinema::Why::TooLong)&&*cinema::Reason(cinema::Why::Message),"every end has a reason");
    }
    {   // The movie's band: the interface's full-screen box, at the top.
        auto band=cinema::MovieBand(3072,3072);
        Check(band.x==0&&band.y==0&&band.w==3072&&band.h==1728,"a square 3072 source: the top 3072x1728");
        band=cinema::MovieBand(2560,1440);Check(band.w==2560&&band.h==1440,"a 16:9 source: all of it");
        band=cinema::MovieBand(2160,2400);Check(band.w==2160&&band.h==1215,"a portrait source: its top 16:9");
        band=cinema::MovieBand(3840,1600);Check(band.w==3840&&band.h==1600,"wider than 16:9: all of it (the movie keeps its shape in it)");
        const auto canvas=resolution::UiCanvas({4096,4096});
        band=cinema::MovieBand(4096,4096);Check(band.w==canvas.w&&band.h==canvas.h,"the same box the game's interface is given");
        // The movie at the window's own size, top left (owner 2026-11-12: it played in the upper left of the screen):
        // a 1920x1080 window under a 3072x3072 frame - the session's log - is the top left 1920x1080.
        band=cinema::MovieBand(3072,3072,1920,1080);
        Check(band.x==0&&band.y==0&&band.w==1920&&band.h==1080,"the window's size, top left: the whole film on the screen");
        band=cinema::MovieBand(3072,3072,2560,1600);Check(band.w==2560&&band.h==1600,"a 16:10 window: its own shape (the film letterboxed in it)");
        band=cinema::MovieBand(2560,1440,3840,2160);Check(band.w==2560&&band.h==1440,"a window larger than the frame: the frame");
        band=cinema::MovieBand(3072,3072,0,1080);Check(band.w==3072&&band.h==1728,"no window size: the interface's box, as before");
        band=cinema::MovieBand(1920,1080,1920,1080);Check(band.w==1920&&band.h==1080,"VR resolution off (frame = window): all of it");
        const auto screen=cinema::ScreenSize(cinema::MovieBand(3072,3072,1920,1080),3);
        Check(Near(screen.width,3)&&Near(screen.height,1.6875),"a 16:9 window: a 16:9 screen");
        float fx=0,fy=0;cinema::ToFrame(1,1,cinema::MovieBand(3072,3072,1920,1080),3072,3072,fx,fy);
        Check(Near(fx,1920/3072.)&&Near(fy,1080/3072.),"the laser's far corner is the film's, in the frame");
    }
    {   // The screen: the band's shape at the width asked for, comfortably ahead.
        const cinema::Screen d;
        Check(Near(d.distance,5)&&Near(d.width,6),"6 m wide, 5 m ahead by default");
        const double across=2*std::atan(d.width*.5/d.distance)*57.29578;
        Check(across>55&&across<70,"about 62 degrees across: the whole film in view, not close to the face");
        auto s=cinema::ScreenSize(cinema::MovieBand(3072,3072),3);
        Check(Near(s.width,3)&&Near(s.height,1.6875),"a 16:9 film, 3 x 1.69 m - not stretched to the square frame");
        s=cinema::ScreenSize(cinema::MovieBand(3840,1600),3.2f);Check(Near(s.height,3.2*1600/3840.),"other shapes kept");
        s=cinema::ScreenSize({},2);Check(Near(s.width,2)&&Near(s.height,1.125),"no frame yet: 16:9");
        auto c=cinema::Clamped(0,100);Check(Near(c.distance,1)&&Near(c.width,48),"limits");
        c=cinema::Clamped(NAN,INFINITY);Check(Near(c.distance,5)&&Near(c.width,6),"a broken value: the default");
        c=cinema::Clamped(100,6);Check(Near(c.distance,20),"20 m at most");
        c=cinema::Clamped(4,3.5f);Check(Near(c.distance,4)&&Near(c.width,3.5),"in range: as written");
        // World-locked: placed once from the head; the head moving later moves nothing.
        const auto placed=panels::AtEyeLevel({.2f,1.65f,.1f},math::Yaw(.6f),d.distance);
        Check(Near(placed.position.y,1.65f),"at eye height");
        const auto ahead=placed.position-math::Vec{.2f,1.65f,.1f};
        Check(Near(std::sqrt(math::Dot(ahead,ahead)),d.distance),"the distance asked for");
        Check(Near(placed.orientation.x,0)&&Near(placed.orientation.z,0),"upright: turned only about the vertical");
        // Why the transport poses it directly: the menus' grab limits would pull it in to 1.5 m.
        const math::Vec head{.2f,1.65f,.1f};
        const auto limited=panels::Apply(placed,panels::Limit(placed,{},head)).position-head;
        Check(Near(std::sqrt(math::Dot(limited,limited)),panels::FarDistance),"Limit keeps a menu within 1.5 m - not for the cinema screen");
    }
    {   // The laser on the screen points at the band's own pixels of the frame.
        float x=0,y=0;const auto band=cinema::MovieBand(3072,3072);
        cinema::ToFrame(0,0,band,3072,3072,x,y);Check(Near(x,0)&&Near(y,0),"top left");
        cinema::ToFrame(1,1,band,3072,3072,x,y);Check(Near(x,1)&&Near(y,1728/3072.),"bottom right: the band's bottom, not the frame's");
        cinema::ToFrame(.5f,.5f,band,3072,3072,x,y);Check(Near(x,.5)&&Near(y,864/3072.),"the middle");
        cinema::ToFrame(.25f,2,cinema::MovieBand(2560,1440),2560,1440,x,y);Check(Near(x,.25)&&Near(y,1),"a 16:9 frame maps one to one, clamped");
        cinema::ToFrame(.3f,.7f,{},0,0,x,y);Check(Near(x,.3f)&&Near(y,.7f),"no frame: as hit");
    }
    {   // The cause of the clipping (owner 2026-12-12): MoviePlayerWidget's frame helper fits the film into the
        // canvas query's size, the physical window unless the hook answers it. Now it gets the interface's band.
        Check(panels::MovieFitCaller(0x667ff1)&&panels::MovieFitCaller(0x668003),"both of the movie fit's size calls");
        Check(!panels::MovieFitCaller(0x846239)&&!panels::UiCanvasCaller(0x667ff1)&&!panels::UiCanvasCaller(0x668003),
              "kept apart from the interface's audited callers (their own guard)");
        // The owner's 2026-12-11 session: a 2560x1440 window, a 1536x1536 frame.
        auto band=cinema::MovieBand(1536,1536,2560,1440);
        Check(band.w==1536&&band.h==1440,"unfitted: the frame's width only - the film's right 40% was never in the picture");
        // Fitted, the film is fitted into resolution::MovieCanvas: the band of whatever VR source is applied,
        // whatever the window. Every VR resolution choice, and windows of every shape, give the whole film.
        for(const resolution::Size frame:{resolution::Size{1536,1536},{2048,2048},{2560,2560},{3072,3072},{4096,4096},{2112,2304},{2160,2160},{2448,2448}}) {
            const auto canvas=resolution::UiCanvas(frame);
            band=cinema::MovieBand(frame.w,frame.h,canvas.w,canvas.h);
            Check(band.x==0&&band.y==0&&band.w==frame.w&&band.h==canvas.h&&band.h<=frame.h,"fitted: the band at the frame's top, the whole film");
            const auto s=cinema::ScreenSize(band,6);Check(Near(s.height,6*9/16.,.01),"a 16:9 screen at every VR size");
        }
        band=cinema::MovieBand(1536,1536,1536,864);Check(band.w==1536&&band.h==864,"the owner's 1536 square: 1536x864, not 1536x1440");
        // Desktop (no VR source applied): the film is fitted into the window, which is the frame - all of it, any shape.
        band=cinema::MovieBand(1920,1200,1920,1200);Check(band.w==1920&&band.h==1200,"a 16:10 desktop: the whole frame (the film letterboxed in it)");
        band=cinema::MovieBand(3440,1440,3440,1440);Check(band.w==3440&&band.h==1440,"an ultrawide desktop: the whole frame");
        const auto screen=cinema::ScreenSize(cinema::MovieBand(1536,1536,1536,864),6);
        Check(Near(screen.width,6)&&Near(screen.height,3.375),"a 16:9 film, 6 x 3.375 m");
    }
    {   // The film's edges: a few texels in on every side, never more than a sliver.
        auto c=cinema::Inset({0,0,1536,864},cinema::EdgeTexels);
        Check(c.x==2&&c.y==2&&c.w==1532&&c.h==860,"two texels off each edge");
        c=cinema::Inset({0,0,6,6},2);Check(c.w==6&&c.h==6,"too small to trim: left whole");
        Check(cinema::EdgeTexels*2*100<864,"under half a percent of the film");
    }
    {   // Only the film: the band less the game's bars round a film of another shape.
        auto f=cinema::FilmIn({0,0,1536,864},1920,800);   // a 2.4:1 film in a 16:9 band: bars above and below
        Check(f.x==0&&f.w==1536&&f.y==112&&f.h==640,"2.4:1: 1536x640, 112 rows of bar above and below left off");
        f=cinema::FilmIn({0,0,1536,864},1920,1080);Check(f.y==0&&f.h==864&&f.w==1536,"16:9: all of the band");
        f=cinema::FilmIn({0,0,1536,864},1440,1080);Check(f.y==0&&f.h==864&&f.x==192&&f.w==1152,"4:3: bars left and right left off");
        f=cinema::FilmIn({0,0,1537,864},1920,1080);Check(f.w==1537&&f.h==864,"a pixel off 16:9: all of it");
        f=cinema::FilmIn({0,0,2112,1188},2048,858);Check(f.y==152&&f.y+f.h<=1188-151&&f.w==2112,"other sources: inside the bars");
        f=cinema::FilmIn({0,0,1536,864},0,0);Check(f.h==864,"no video size known: the band, as before");
        const auto s=cinema::ScreenSize(cinema::Inset(cinema::FilmIn({0,0,1536,864},1920,800),cinema::EdgeTexels),6);
        Check(Near(s.height,6*636/1532.,1e-3),"the screen takes the film's own shape");
    }
    {   // The curved screen.
        Check(cinema::Screen{}.curved&&cinema::Clamped(5,6).curved,"curved by default");
        const auto c=cinema::Curved({6,3.375f},5);
        Check(Near(c.radius,5)&&Near(c.angle,1.2)&&Near(c.aspect,6/3.375,1e-3)&&Near(c.height,3.375),"6 m of arc at 5 m: 69 degrees, the film's shape");
        Check(Near(c.radius*c.angle/c.aspect,3.375,1e-3),"the runtime's height (radius x angle / aspect) is the film's");
        const auto wide=cinema::Curved({48,27},2);Check(wide.angle<6.2832f&&Near(wide.radius*wide.angle/wide.aspect,27,1e-3),"never a full turn, the shape kept");
        Check(cinema::Curved({6,3},0).radius==0&&cinema::Curved({0,3},5).radius==0,"nothing to curve: none");
        cinema::CurveHit h{};
        Check(cinema::IntersectCurve(0,0,0,0,0,-1,c,h)&&Near(h.u,.5)&&Near(h.v,.5)&&Near(h.t,5),"straight ahead from the axis: the film's middle, 5 m");
        const float th=.3f;
        Check(cinema::IntersectCurve(0,0,0,std::sin(th),0,-std::cos(th),c,h)&&Near(h.u,.5+.3/1.2,1e-4)&&Near(h.t,5,1e-3),"to the right: further right along the arc");
        Check(cinema::IntersectCurve(0,0,0,-std::sin(th),0,-std::cos(th),c,h)&&Near(h.u,.5-.3/1.2,1e-4),"to the left: left");
        Check(cinema::IntersectCurve(0,0,0,0,.3f,-1,c,h)&&h.v<.5f&&Near(h.v,.5-(.3*5/std::sqrt(1.0))/3.375,1e-3),"up: towards the top");
        Check(cinema::IntersectCurve(.2f,-.1f,.3f,0,0,-1,c,h)&&h.t>4.5f,"a hand off the axis still hits the inner wall ahead");
        Check(!cinema::IntersectCurve(0,0,0,std::sin(1.f),0,-std::cos(1.f),c,h),"past the arc's edge: off the screen");
        Check(!cinema::IntersectCurve(0,0,0,0,0,1,c,h),"behind you: no screen there");
        Check(!cinema::IntersectCurve(0,0,0,0,1,0,c,h),"straight up: none");
    }
    {   // Wiring: the cinematic reaches every place that decides what the headset shows.
        const std::string transport=Slurp(argv[1]),vrcam=Slurp(argv[2]),gamestate=Slurp(argv[3]);
        Check(!transport.empty()&&!vrcam.empty()&&!gamestate.empty(),"sources read");
        Has(gamestate,"gamestate.cpp","CinemaMessage(target, command, text);","every UI message is classified");
        Has(gamestate,"gamestate.cpp","bool CinemaPlaying() { return g_cinemaOn.load() && g_cinema.load(); }","[cinema] enabled=0 leaves things as they were");
        Has(vrcam,"vrcam.cpp","||gamestate::CinemaPlaying();}, +[](){return g_inWorld.load();}","the flat panel wanted while one plays");
        Has(vrcam,"vrcam.cpp","&& !gamestate::CinemaPlaying()\n#endif","no stereo eyes or pairs while one plays");
        Has(vrcam,"vrcam.cpp","if(gamestate::CinemaPlaying())return true;","no sky or fog over the movie");
        Has(vrcam,"vrcam.cpp","hud::SetMenuOpen(gamestate::MenuOpen() || !g_inWorld.load() || gamestate::CinemaPlaying());","no toolbar strip cleared out of the movie");
        Has(vrcam,"vrcam.cpp","if (!depth) gamestate::CinemaWorldDrawn(GetTickCount64());","the world drawn again is seen");
        Has(vrcam,"vrcam.cpp","gamestate::CinemaTick(nowMs);","the cap is ticked");
        Has(vrcam,"vrcam.cpp","framevr::SetCinemaScreen(screen.distance, screen.width, IniB(L\"cinema\", L\"curved\", true));","[cinema] distance, width and curved reach the transport");
        Has(transport,"transport.cpp","const bool spatial=!cinema&&SpatialMenu();","never the spatial menus over a world not drawn");
        Has(transport,"transport.cpp","const bool panel=cinema||(","in a game too, the flat panel");
        Has(transport,"transport.cpp","bool SpatialMenu(){return !gamestate::CinemaPlaying()&&","vrcam's stereo checks agree");
        Has(transport,"transport.cpp","quad.subImage.imageRect=flat.rect;","the quad shows the movie band only");
        Has(transport,"transport.cpp","const auto window=resolution::MovieFitted()?resolution::MovieCanvas():resolution::WindowClient();","the film's own canvas once fitted, else the window's size");
        Has(transport,"transport.cpp","enabled.push_back(XR_KHR_COMPOSITION_LAYER_CYLINDER_EXTENSION_NAME);","cylinder layers asked for where the runtime has them");
        Has(transport,"transport.cpp","cylinder.radius=curve.radius;cylinder.centralAngle=curve.angle;cylinder.aspectRatio=curve.aspect;","the curved screen is a cylinder layer");
        Has(transport,"transport.cpp","else if(l&&l->type==XR_TYPE_COMPOSITION_LAYER_CYLINDER_KHR) {","the cylinder keeps the eyes' steady place");
        Has(transport,"transport.cpp","pointerHit=cinema::IntersectCurve(","the laser hits the curve, not the flat quad's plane");
        Has(transport,"transport.cpp","if(cinemaMode&&gameSwapchain==swap&&session&&!failed){capturedAtPresent=true;Capture(rq,swap);}","the film taken before ReShade's effects and overlay");
        Has(transport,"transport.cpp","if(capturedAtPresent)capturedAtPresent=false;","and not taken again after them");
        Has(transport,"transport.cpp","band=cinema::FilmIn(band,vw,vh);","only the film, not the bars round it");
        Has(transport,"transport.cpp","band=cinema::Inset(band,cinema::EdgeTexels);","the edge texels left off");
        Has(transport,"transport.cpp","if(cinemaMode&&!spatialMode&&layer&&count) {","nothing but the film (and the laser on it) while one plays");
        Has(transport,"transport.cpp","menuPose=PanelPose(menuBase);menuPlaced=true;","placed once, world-locked, at its own distance (not the menus' grab limits)");
    }
    std::puts("cinema-screen-test: ok");
    return 0;
}
