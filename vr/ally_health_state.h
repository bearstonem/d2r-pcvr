#pragma once
#include "../steamvr/ally_health.h"
#include "../steamvr/party_health.h"
namespace allyhealthstate {
// Value-only UI-thread acquisition; never dereference native units from XR.
using NameReader=void(*)(uint64_t,uint32_t,uint32_t,uint16_t,std::array<char,64>&);
void Capture(uintptr_t verifiedClientPlayer,uint64_t session,uint32_t localId,NameReader nameReader=nullptr,uint32_t mercUnit=0,uint16_t mercNameId=0);
void Clear();
uint32_t OwnedMercenary(uint64_t session,uint64_t now);
// UI thread only, used at once and never kept: the living mercenary's client unit, 0 when there is none.
uintptr_t MercenaryUnit(uint32_t localId);
// Its name as the ally bars show it ("Mercenary" until the game's is known).
std::array<char,64> MercenaryName();
void PublishMerc(const framevr::partyhealth::Report&);
framevr::allyhealth::List Current(uint64_t session,uint64_t now,framevr::allyhealth::List* identities=nullptr);
}
