#pragma once
#include <cstdint>
namespace portalplacement {
void Publish(uint64_t session,float forwardX,float forwardY,bool active);
void Hold(uint64_t session);   // a flat menu is up: keep the last heading
void Install();
}
