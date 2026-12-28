#include "corpse_bodies.h"
#include <cassert>
#include <cstdio>
using namespace framevr::corpsebodies;
int main() {
    const auto root=[](float x,float y,float height=0){return framevr::coordinates::RenderGround({2*x,0,2*y},height);};
    Board board;Vec at{};
    assert(!board.Wanted()&&!board.Near(root(100,200)));
    const Place two[]{{7,100,200},{8,102,200}};
    board.Want(two,2,1000);
    assert(board.Wanted()&&board.Near(root(100.5f,200))&&!board.Near(root(100,203)));
    assert(board.Near(root(100,200,5)));   // raised ground is drawn sheared

    // A corpse: the same pose for StillMs. Its aim point is the floor under the body's middle.
    const Vec r=root(100.2f,200,5);
    board.Offer(1,r,{r.x+3,6,r.z},11,1000);
    assert(!board.Find(7,1100,at));
    board.Offer(1,r,{r.x+4,6,r.z},12,1100);   // still falling
    assert(!board.Find(7,1000+StillMs,at)&&board.Find(7,1100+StillMs,at));
    assert(at.x==r.x+4&&at.y==5&&at.z==r.z&&!board.Find(8,2000,at));

    // A living monster on the same spot keeps moving, and is never it.
    for(uint64_t t=1000;t<=2400;t+=100)board.Offer(2,root(100,200),{0,0,0},t,t);
    assert(board.Find(7,2000,at)&&at.x==r.x+4);
    // Of two still bodies, the one nearer the place.
    board.Offer(3,root(100,200),{50,0,60},5,2000);
    assert(board.Find(7,2000+StillMs,at)&&at.x==50);
    // The instance is another body elsewhere now.
    board.Offer(3,root(300,300),{50,0,60},5,2400);
    assert(board.Find(7,2400,at)&&at.x==r.x+4);
    board.Offer(1,r,{NAN,0,0},12,2400);
    assert(board.Find(7,2400+StillMs,at)&&at.x==0);   // the last one posed there

    // Kept a while after the hand looks away, then forgotten.
    board.Want(nullptr,0,2500);assert(!board.Wanted());
    board.Want(two,2,2600);assert(board.Find(7,2800,at));
    board.Want(nullptr,0,2600+KeptMs+1);board.Want(two,2,2600+KeptMs+2);
    assert(!board.Find(7,9000,at));
    std::puts("corpse bodies: the place, still bodies, living monsters and forgetting passed");
}
