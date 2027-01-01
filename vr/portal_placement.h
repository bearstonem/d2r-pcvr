#pragma once
#include <cstdint>
namespace portalplacement {
void Publish(uint64_t session,float forwardX,float forwardY,bool active);
void Hold(uint64_t session);   // a flat menu is up: keep the last heading
// The id of the portal the player opened from the inventory a moment ago (Opened); false otherwise.
bool JustOpened(uint64_t session,uint32_t& id);
void Entering(uint64_t session);   // A was pressed for it in time: it stays current while that press is carried out
void Install();
}
