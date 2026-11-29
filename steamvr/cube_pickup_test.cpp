#include "cube_pickup.h"
#include <cassert>
#include <cstdio>
#include <initializer_list>
int main(){
    using namespace framevr;
    for(int left:{0,1}){
        const int grip=skills::HandSlot(left,3);
        for(int pickup:{357,358})assert(cubepickup::Chord(grip,left,pickup,true));
        assert(!cubepickup::Chord(grip,left,54,true));
        assert(!cubepickup::Chord(grip,left,357,false));
        assert(!cubepickup::Chord(skills::HandSlot(left,1),left,357,true));
        assert(!cubepickup::Chord(skills::HandSlot(left,4),left,357,true));
        assert(!cubepickup::Chord(skills::HandSlot(1-left,3),left,357,true));
        // Pickup may be on either hand and either layer; the left grip is a modifier.
        for(int slot=0;slot<skills::Count;++slot)for(int pickup:{357,358}){
            assert(cubepickup::Chord(slot,left,54,true,pickup));
            assert(!cubepickup::Chord(slot,left,54,false,pickup));
            assert(!cubepickup::Chord(slot,left,54,true,54));
        }
        assert(!cubepickup::Chord(-1,left,357,true,357));
    }
    cubepickup::Press press;
    assert(press.Step(true));assert(!press.Step(true));assert(!press.Step(false));assert(press.Step(true));
    std::puts("Cube pickup: physical-hand mapping, pickup-only chord and one attempt per press passed");
}
