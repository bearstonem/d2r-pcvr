#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string_view>
#include "vr_resolution.h"

// The game's cinematics on a screen in the world (owner 2026-11-12: "making sure that the cutscenes
// are playing on a in 3D worlds quad plane").
//
// How D2R plays them: each is a WebM (data/hd/local/video/<name>.webm, with its .flac) shown by a
// UI widget, MoviePlayerWidget, in a movie panel - InGameMoviePlayerPanel in a game (the act videos
// and the ending, asked for by 'ProgressionMessage' 'PlayVideo'), MoviePlayerPanel from the main
// menu's Cinematics, LogoMenuPanel for the logos and the first launch's intro. TitleScreenPanel
// loops its logo ('PlayLooped'): a menu, not a cinematic. Being a widget, the movie is drawn in the
// interface's full-screen box: the UI canvas band at the top of the frame (resolution::UiCanvas),
// the whole frame when it is 16:9.
//
// What the headset showed: in a game the world stops being drawn while one plays (the 2026-10-15
// Act II -> III video: no stereo pair for its 4 min 22 s, 'MoviePlayerMessage' 'Play' at
// 16:40:57.044 to 'Cinematics' 'MovieComplete' at 16:45:19.164, pairs again two seconds later),
// but the area stays a world and no menu is open, so the frames stayed on the stereo path with
// the eye of the last pair: one eye's copy a frame and never the other's - no layer submitted, or
// a frame never ended. Out of a game a movie was the flat menu panel's whole frame, ~1 m away,
// the movie in its upper part.
//
// Told by the game's own UI messages (data, not code bytes: no game build is assumed), with two
// failsafes: in a game, the world drawn again for a while (a message missed), and a cap.
namespace framevr::cinema {

enum class Signal : uint8_t { None, Start, End };

// The movie panels: one closed or unloaded ends what played in it.
inline bool MoviePanel(std::string_view name) {
    return name=="InGameMoviePlayerPanel"||name=="MoviePlayerPanel"||name=="LogoMenuPanel";
}

// One UI message (target, command, text) as the D2RLoader UI message event gives it.
inline Signal Classify(std::string_view target,std::string_view command,std::string_view text) {
    if(target=="MoviePlayerMessage") {
        if(command=="Play")return Signal::Start;
        // PlayLooped: the title screen's loop, a menu. Cancel: sent as a movie panel closes. Stop: not seen yet.
        if(command=="PlayLooped"||command=="Cancel"||command=="Stop")return Signal::End;
        return Signal::None;   // DisableHoldToSkip and the like: still playing
    }
    if(target=="Cinematics")   // MovieComplete: an act video done; Close: the main menu's Cinematics left
        return command=="MovieComplete"||command=="Close"?Signal::End:Signal::None;
    if(target=="FrontEndNavigation")return Signal::End;   // to the main menu, a game, the exit: menus
    if(target=="PanelManager") {
        if(command=="UnloadAll"||command=="CloseAll")return Signal::End;
        if((command=="ClosePanel"||command=="UnloadPanel")&&MoviePanel(text))return Signal::End;
    }
    return Signal::None;
}

enum class Why : uint8_t { None, Message, WorldDrawn, TooLong };
inline const char* Reason(Why why) {
    switch(why) {
    case Why::Message:return "the game's message";
    case Why::WorldDrawn:return "the game drew its world again (no end message seen)";
    case Why::TooLong:return "longer than any cinematic (a stuck start?)";
    default:return "";
    }
}
struct Change { bool changed=false,playing=false; Why why=Why::None; };

// Whether a cinematic plays. Not thread-safe: the caller holds one lock round all of it.
class Tracker {
public:
    // The game's world drawn (DrawGameScreen) this long without a gap ends a cinematic whose end
    // message was missed: none draws it while a movie plays. Draws in the first GraceMs of a
    // movie are the frames already on their way.
    static constexpr uint64_t GraceMs=2000,WorldMs=750,GapMs=250;
    // The longest of D2R's cinematics is a few minutes; past this a start was stuck.
    static constexpr uint64_t MaxMs=12*60*1000;

    Change Message(Signal signal,uint64_t now) {
        if(signal==Signal::Start) {
            const bool was=playing;
            playing=true;since=now;worldFrom=worldLast=0;
            return {!was,true,Why::Message};
        }
        if(signal==Signal::End&&playing)return Stop(Why::Message);
        return {};
    }
    Change WorldDrawn(uint64_t now) {
        if(!playing||now<since+GraceMs)return {};
        if(!worldFrom||now>worldLast+GapMs)worldFrom=now;
        worldLast=now;
        return now-worldFrom>=WorldMs?Stop(Why::WorldDrawn):Change{};
    }
    Change Tick(uint64_t now) {
        return playing&&now>=since+MaxMs?Stop(Why::TooLong):Change{};
    }
    bool Playing() const {return playing;}
    uint64_t Since() const {return since;}
private:
    Change Stop(Why why){playing=false;worldFrom=worldLast=0;return {true,false,why};}
    bool playing=false;
    uint64_t since=0,worldFrom=0,worldLast=0;
};

// The part of the frame the movie is in. The movie itself is drawn by MoviePlayerWidget::Draw (0x8e4c30 in
// 3.3.93787) through its frame helper (0x667e60), which fits the film's own shape, centred, into the size the
// engine's canvas query (0x6545d0) gives it - its two calls return at 0x667ff1 and 0x668003. Left native,
// that query gives the physical window, so the film lay at the window's size in the frame's top left corner,
// cut off wherever the window is bigger than the frame (owner 2026-12-12: "its all clipped" - a 2560x1440
// window and a 1536x1536 frame left the film's right 40% outside the picture, the game itself never drew it).
// panel_input.cpp now answers those two calls with the interface's band (resolution::UiSize) as it does the
// interface, so the film fills the band at the frame's top. windowWidth/windowHeight: the size the film is
// fitted into - fitted, resolution::MovieCanvas (the band of the live VR source, or the window with none applied);
// unfitted (the calls not verified in this game build), the window's own client size - 0 = not known.
struct Crop { uint32_t x=0,y=0,w=0,h=0; };
inline Crop MovieBand(uint32_t width,uint32_t height,uint32_t windowWidth=0,uint32_t windowHeight=0) {
    if(width&&height&&windowWidth&&windowHeight)return {0,0,std::min(windowWidth,width),std::min(windowHeight,height)};
    const auto band=resolution::UiCanvas({width,height});
    return {0,0,band.w,band.h};
}
// [cinema] distance and width (metres): a screen ahead at eye height, 6 m wide at 5 m by default - about 62
// degrees across, the whole film in view. Owner, 2026-11-12: first 3 m at 3 m (53 degrees, the film then in
// only its upper left), "four times as large" (12 m at 3 m, 127 degrees), then, the film filling it: "half as
// large ... it's too big ... very up close to our face". Width up to 48 m, distance up to 20 m.
// curved (owner 2026-12-12: "a curved rectangle just like in any other vr players"): the screen is part of a
// cylinder round you, its axis upright through your eyes where it was placed, so every point of the film is the same
// distance away; width is then the length of the arc. Flat where the runtime has no cylinder layers.
struct Screen { float distance=5.f,width=6.f; bool curved=true; };
inline Screen Clamped(float distance,float width) {
    const auto keep=[](float v,float fallback,float lo,float hi){return std::isfinite(v)?std::clamp(v,lo,hi):fallback;};
    return {keep(distance,5.f,1.f,20.f),keep(width,6.f,.5f,48.f),true};
}
// The film's edge texels are left off the screen: the runtime filters across the picture's edge, and the rows
// under the band are whatever the frame held there, so a light fringe showed round the film (owner 2026-12-12:
// "white artifacts on edges ... like some antialiasing"). A few texels of a 864-row or larger band: unseen.
constexpr uint32_t EdgeTexels=2;
// The film inside the band: the game fits the video's own shape into the band, centred (its frame helper,
// panel_input_mode.h MovieVideoSizeReads), and leaves the rest - bars above and below a film wider than the
// band - to whatever the frame held there (owner 2026-12-12: dark purple, not black). The screen shows only
// this rectangle, rounded inwards to whole pixels; nothing round it is sent, so round it is the black void.
inline Crop FilmIn(Crop band,uint32_t videoWidth,uint32_t videoHeight) {
    if(!band.w||!band.h||!videoWidth||!videoHeight)return band;
    const double video=double(videoWidth)/videoHeight,box=double(band.w)/band.h;
    if(std::fabs(video/box-1)<.002)return band;   // the band's own shape: all of it
    if(video>box) {   // wider: bars above and below
        const double h=band.w/video,y=(band.h-h)*.5;
        const auto top=uint32_t(std::ceil(y)),bottom=uint32_t(std::floor(y+h));
        return bottom>top?Crop{band.x,band.y+top,band.w,bottom-top}:band;
    }
    const double w=band.h*video,x=(band.w-w)*.5;   // narrower: bars left and right
    const auto left=uint32_t(std::ceil(x)),right=uint32_t(std::floor(x+w));
    return right>left?Crop{band.x+left,band.y,right-left,band.h}:band;
}
inline Crop Inset(Crop c,uint32_t by) {
    if(c.w<=4*by||c.h<=4*by)return c;
    return {c.x+by,c.y+by,c.w-2*by,c.h-2*by};
}
struct Size { float width=0,height=0; };
// The screen's size in metres: the band's own shape at the width asked for.
inline Size ScreenSize(Crop band,float width) {
    if(!band.w||!band.h)return {width,width*9.f/16.f};
    return {width,width*float(band.h)/float(band.w)};
}
// The curved screen (XR_KHR_composition_layer_cylinder): centred on the cylinder's axis (the pose: your eyes
// when it was placed, turned only about the vertical; the film straight ahead along its -Z), radius the distance
// asked for, the arc's angle the width over the radius - under a full turn - and the runtime's aspect ratio the
// arc's length over the screen's height, so the film keeps its shape.
struct Curve { float radius=0,angle=0,aspect=0,height=0; };
inline Curve Curved(Size screen,float distance) {
    constexpr float most=6.2f;   // a little under 2 pi: the runtime takes [0, 2 pi)
    if(!(distance>0)||!(screen.width>0)||!(screen.height>0))return {};
    const float angle=std::min(screen.width/distance,most);
    const float arc=angle*distance;
    return {distance,angle,arc/screen.height,screen.height};
}
// A ray (origin o, direction d, in the screen's own frame: axis +Y through the origin, the film's middle along -Z)
// against the curved screen: from inside, the far crossing of the cylinder. u across, v down, both 0..1; t along d.
struct CurveHit { float u=0,v=0,t=0,x=0,y=0,z=0; };
inline bool IntersectCurve(float ox,float oy,float oz,float dx,float dy,float dz,Curve c,CurveHit& hit) {
    if(!(c.radius>0)||!(c.angle>0)||!(c.height>0))return false;
    const float a=dx*dx+dz*dz;if(a<1e-10f)return false;
    const float b=2*(ox*dx+oz*dz),k=ox*ox+oz*oz-c.radius*c.radius;
    const float disc=b*b-4*a*k;if(disc<0)return false;
    const float t=(-b+std::sqrt(disc))/(2*a);   // the far root: the inner wall in front of an eye inside it
    if(!(t>0))return false;
    const float x=ox+dx*t,y=oy+dy*t,z=oz+dz*t;
    const float theta=std::atan2(x,-z);          // 0 straight ahead, positive to the right
    const float u=.5f+theta/c.angle,v=.5f-y/c.height;
    if(u<0||u>1||v<0||v>1)return false;
    hit={u,v,t,x,y,z};return true;
}
// A laser hit (u across, v down the screen) as a share of the whole frame, which is what the
// game's window stands for (its pointer conversions take the full VR source).
inline void ToFrame(float u,float v,Crop band,uint32_t width,uint32_t height,float& x,float& y) {
    if(!width||!height||!band.w||!band.h){x=u;y=v;return;}
    x=(float(band.x)+std::clamp(u,0.f,1.f)*float(band.w))/float(width);
    y=(float(band.y)+std::clamp(v,0.f,1.f)*float(band.h))/float(height);
}
}
