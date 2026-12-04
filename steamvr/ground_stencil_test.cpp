#include "ground_stencil.h"
#include <cassert>
#include <cstdint>
using namespace reshade::api;
using namespace framevr::groundstencil;

// The states as the trace of 2026-12-04 (3.4.95041) recorded them.
static depth_stencil_desc State(bool write,compare_op depthFunc,uint8_t read,uint8_t wmask,compare_op func,stencil_op pass,
                                compare_op back=compare_op::never) {
    depth_stencil_desc d{};
    d.depth_enable=true;d.depth_write_mask=write;d.depth_func=depthFunc;d.stencil_enable=true;
    d.front_stencil_read_mask=d.back_stencil_read_mask=read;d.front_stencil_write_mask=d.back_stencil_write_mask=wmask;
    d.front_stencil_func=func;d.front_stencil_pass_op=pass;
    d.front_stencil_fail_op=d.front_stencil_depth_fail_op=stencil_op::keep;
    d.back_stencil_func=back;d.back_stencil_pass_op=back==func?pass:stencil_op::keep;
    d.back_stencil_fail_op=d.back_stencil_depth_fail_op=stencil_op::keep;
    return d;
}
static bool Compare(compare_op f,uint32_t a,uint32_t b) {
    switch(f){
    case compare_op::never:return false;case compare_op::less:return a<b;case compare_op::equal:return a==b;
    case compare_op::less_equal:return a<=b;case compare_op::greater:return a>b;case compare_op::not_equal:return a!=b;
    case compare_op::greater_equal:return a>=b;default:return true;
    }
}
static uint8_t Op(stencil_op o,uint8_t s,uint8_t ref){
    switch(o){case stencil_op::zero:return 0;case stencil_op::replace:return ref;default:return s;}
}
// One pixel through one draw (front face), D3D12's rules: the stencil test compares (ref & read) with
// (stencil & read); the depth (reverse-Z: greater is nearer) is written only if both pass.
struct Pixel {float depth=0;uint8_t stencil=0;};
static bool Draw(Pixel& p,const depth_stencil_desc& d,uint8_t ref,float z) {
    const bool s=!d.stencil_enable||Compare(d.front_stencil_func,ref&d.front_stencil_read_mask,p.stencil&d.front_stencil_read_mask);
    const bool z_ok=!d.depth_enable||Compare(d.depth_func,uint32_t(z*1e6f),uint32_t(p.depth*1e6f));
    if(d.stencil_enable) {
        const stencil_op op=!s?d.front_stencil_fail_op:!z_ok?d.front_stencil_depth_fail_op:d.front_stencil_pass_op;
        const uint8_t v=Op(op,p.stencil,ref);
        p.stencil=uint8_t((p.stencil&~d.front_stencil_write_mask)|(v&d.front_stencil_write_mask));
    }
    if(s&&z_ok&&d.depth_write_mask)p.depth=z;
    return s&&z_ok;
}

int main() {
    const auto ge=compare_op::greater_equal,eq=compare_op::equal,gt=compare_op::greater,al=compare_op::always;
    const depth_stencil_desc floor=State(true,gt,0x34,0,ge,stencil_op::keep);
    const depth_stencil_desc terrain=State(true,gt,0x24,0,eq,stencil_op::keep);
    const depth_stencil_desc twoSided=State(true,gt,0x34,0,ge,stencil_op::keep,ge);
    const depth_stencil_desc character=State(true,gt,0,0x10,al,stencil_op::replace);
    const depth_stencil_desc object=State(true,gt,0,0x20,al,stencil_op::replace);
    const depth_stencil_desc forward=State(false,eq,0x02,0,eq,stencil_op::keep);
    const depth_stencil_desc decal=State(false,gt,0x34,0,ge,stencil_op::keep);

    // Which pipelines are the ground's.
    assert(SkipsUnits(floor)&&SkipsUnits(terrain)&&SkipsUnits(twoSided));
    assert(!SkipsUnits(character)&&!SkipsUnits(object));                   // they write the bits
    assert(!SkipsUnits(forward)&&!SkipsUnits(decal));                       // no depth written: they follow it
    depth_stencil_desc off=floor;off.stencil_enable=false;assert(!SkipsUnits(off));
    off=floor;off.depth_enable=false;assert(!SkipsUnits(off));
    off=floor;off.front_stencil_read_mask=0x06;assert(!SkipsUnits(off));     // not the unit bits
    off=floor;off.front_stencil_func=al;assert(!SkipsUnits(off));
    off=floor;off.front_stencil_write_mask=0x01;assert(!SkipsUnits(off));    // writes the stencil: not a pure test

    // The copies: the unit bits out of the test, 0x04 kept as the game has it, the unit bits cleared where it draws.
    depth_stencil_desc f=floor;HideUnits(f);
    assert(f.front_stencil_read_mask==0x04&&f.front_stencil_func==ge&&f.front_stencil_write_mask==UnitBits);
    assert(f.front_stencil_pass_op==stencil_op::zero&&f.front_stencil_fail_op==stencil_op::keep&&f.front_stencil_depth_fail_op==stencil_op::keep);
    assert(f.back_stencil_func==compare_op::never&&f.back_stencil_read_mask==0x04&&f.back_stencil_write_mask==UnitBits);
    assert(f.depth_enable&&f.depth_write_mask&&f.depth_func==gt);
    depth_stencil_desc t=terrain;HideUnits(t);
    assert(t.front_stencil_read_mask==0x04&&t.front_stencil_func==eq&&t.front_stencil_write_mask==UnitBits);
    depth_stencil_desc two=twoSided;HideUnits(two);
    assert(two.back_stencil_func==ge&&two.back_stencil_pass_op==stencil_op::zero);
    depth_stencil_desc only=floor;only.front_stencil_read_mask=only.back_stencil_read_mask=0x30;HideUnits(only);
    assert(only.front_stencil_read_mask==0&&only.front_stencil_func==al);
    assert(!SkipsUnits(f)&&!SkipsUnits(t)&&!SkipsUnits(two));                // a copy is never copied again

    // The Harrogath steps: the NPC at the gate (depth 0.2, far) behind a step (0.6, near). Prepass order:
    // the character with reference 0x30, then the ground with reference 0.
    {
        Pixel game{};Draw(game,character,0x30,0.2f);assert(game.stencil==0x10);
        assert(!Draw(game,floor,0x00,0.6f)&&game.depth==0.2f);                // the game: the step skips him
        Pixel vr{};Draw(vr,character,0x30,0.2f);
        assert(Draw(vr,f,0x00,0.6f)&&vr.depth==0.6f&&vr.stencil==0);           // ours: the step hides him, bits cleared
        assert(Draw(vr,decal,0x00,0.61f));                                      // the snow on the step is drawn there
        Pixel corpse{};Draw(corpse,object,0x30,0.2f);assert(corpse.stencil==0x20);
        assert(!Draw(corpse,terrain,0x00,0.6f));
        corpse=Pixel{};Draw(corpse,object,0x30,0.2f);
        assert(Draw(corpse,t,0x00,0.6f)&&corpse.depth==0.6f&&corpse.stencil==0);  // terrain hides objects too
    }
    // A unit in front of the ground (feet above it): the ground fails the depth test and his bits stay.
    {
        Pixel p{};Draw(p,character,0x30,0.7f);
        assert(!Draw(p,f,0x00,0.6f)&&p.depth==0.7f&&p.stencil==0x10);
        assert(!Draw(p,decal,0x00,0.61f));                                      // decals still skip him
    }
    // Whatever bit 0x04 marks, the ground still leaves it alone, as the game does.
    {
        Pixel p{};p.stencil=0x04;p.depth=0.2f;
        assert(!Draw(p,f,0x00,0.6f)&&p.depth==0.2f&&p.stencil==0x04);
        p.stencil=0x14;assert(!Draw(p,f,0x00,0.6f)&&p.stencil==0x14);
    }
    // Plain ground with nothing on it: drawn as before.
    {
        Pixel a{},b{};assert(Draw(a,floor,0x00,0.6f)&&Draw(b,f,0x00,0.6f)&&a.depth==b.depth&&a.stencil==b.stencil);
    }
    return 0;
}
