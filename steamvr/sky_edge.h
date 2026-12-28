#pragma once
#include "foveation_math.h"

namespace framevr {
// The added sky is painted by the fog effect, whose one pass writes the whole picture: a rate image there would
// coarsen the scenery's edges too. It takes the same ellipse and rate as numbers instead (reshade/D2R_Sky.fxh
// SkyEdge0/1): the center (0-1, y down), the full-quality radius, and the pixels a side one sky colour covers
// beyond it (2 or 4; 0: full quality everywhere).
struct SkyEdge {float x=.5f,y=.5f,radius=8,block=0;};
constexpr float SkyEdgeFull=8;   // a radius past every corner from any center
inline SkyEdge SkyEdgeAt(float cx,float cy,float radius,bool gaze,uint8_t rate) {
    SkyEdge edge{cx,cy,radius,rate==Rate4x4?4.f:rate==Rate2x2?2.f:0.f};
    if(gaze){   // the cell the gaze bank would take
        const int cell=GazeCell(cx,cy);
        edge.x=GazeGridCoordinate(cell%GazeGrid);edge.y=GazeGridCoordinate(cell/GazeGrid);edge.radius=radius+GazeQuantizationMargin;
    }
    return edge;
}
}
