#pragma once
#include <cmath>

namespace framevr {
// The camera target identifies the local player's location. Corpse and remote
// player rigs share the same model folder; names alone cannot select the body.
inline bool LocalStandingBody(float modelX,float modelZ,float playerX,float playerZ,
                              float posedHeadHeight,float standingHeadHeight) {
    if(!std::isfinite(modelX)||!std::isfinite(modelZ)||!std::isfinite(playerX)||!std::isfinite(playerZ)||
       !std::isfinite(posedHeadHeight)||!std::isfinite(standingHeadHeight)||standingHeadHeight<=2)return false;
    return std::fabs(modelX-playerX)<3&&std::fabs(modelZ-playerZ)<3&&posedHeadHeight>standingHeadHeight*.35f;
}
// Room-scale (2026-11-08): stepped away in the room, the local hero's drawn body stands under the player's
// eyes, a metre or more from the hero's spot - still the hero's, if standing there.
inline bool LocalStandingBodyInRoom(float modelX,float modelZ,float playerX,float playerZ,bool eyeOk,float eyeX,float eyeZ,
                                    float posedHeadHeight,float standingHeadHeight) {
    return LocalStandingBody(modelX,modelZ,playerX,playerZ,posedHeadHeight,standingHeadHeight)||
           (eyeOk&&LocalStandingBody(modelX,modelZ,eyeX,eyeZ,posedHeadHeight,standingHeadHeight));
}
// The very rig that stood at the player's spot a moment ago (sinceMs) is still the hero's when a hitch leaves that
// spot, published every 10 ms, behind a running or teleporting hero. Refused, that one pose was the game's own: the
// whole head in front of the eyes for a frame (owner, 2026-12-22; 3.1-6.1 units apart in the log). A fallen one never is.
constexpr float TrailingHeroUnits=12;
constexpr unsigned long long TrailingHeroMs=500;
inline bool TrailingHero(bool sameRig,unsigned long long sinceMs,float modelX,float modelZ,float playerX,float playerZ,
                         float posedHeadHeight,float standingHeadHeight) {
    return sameRig&&sinceMs<=TrailingHeroMs&&std::isfinite(modelX)&&std::isfinite(modelZ)&&
           std::hypot(modelX-playerX,modelZ-playerZ)<=TrailingHeroUnits&&
           LocalStandingBody(modelX,modelZ,modelX,modelZ,posedHeadHeight,standingHeadHeight);
}
}
