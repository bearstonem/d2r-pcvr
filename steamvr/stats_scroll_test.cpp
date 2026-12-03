#include "stats_scroll.h"
#include <cassert>
using namespace framevr::statsscroll;
int main(){
 const uint64_t nativeSize=uint64_t(1536)|(uint64_t(864)<<32);
 auto r=NativeContent({-1386,-237,0,0},{71,151,2587,819},nativeSize);
 assert(Hit(r,768,500)); // visible middle of the stats list: previously missed after swapping width/height
 auto wrong=NativeContent({-1386,-237,0,0},{71,151,2587,819},uint64_t(864)|(uint64_t(1536)<<32));
 assert(!Hit(wrong,768,500));
 assert(r.x==242&&r.y==397&&r.w==1034&&r.h==327);
 assert(Hit(r,300,450)&&!Hit(r,1300,450)); // body, not scrollbar
 assert(!Hit(r,300,330)); // header
 auto big=Content({-1386,-237,0,0},{71,151,2587,819},3072,1728);assert(big.w>=r.w*2);
 Drag small;const float step=DragStep(327);
 small.Step(true,true,false,200,step);small.Step(true,true,true,200,step);
 assert(small.Step(true,true,true,198,step).wheel==0); // small drag must not jump the list
 assert(small.Step(true,true,true,175,step).wheel==0);
 assert(small.Step(true,true,true,170,step).wheel==-120);
 assert(small.Step(true,true,true,170,step).wheel==0); // no inertial/queued wheel events
 assert(DragStep(654)==2*step); // same physical gesture at doubled UI resolution
 Drag d;assert(!d.Step(true,true,true,100,20).consume); // already held on entry
 d.Step(true,true,false,100,20);
 assert(d.Step(true,true,true,100,20).consume);assert(d.Held());
 assert(d.Step(true,true,true,97,20).wheel==0); // jitter
 assert(d.Step(true,true,true,80,20).wheel==-120); // pull content up, scroll down
 assert(d.Step(true,true,true,120,20).wheel==120);
 assert(d.Step(true,false,true,-1,20).consume); // leaving content cannot leak a click
 assert(d.Step(true,true,true,300,20).wheel==0); // re-entry does not jump
 assert(d.Step(false,true,true,100,20).consume); // lost focus: no click or scroll
 assert(!d.Step(false,false,false,0,20).consume);assert(!d.Held());
 assert(!d.Step(true,false,true,100,20).consume); // scrollbar press stays native
 assert(!d.Step(true,true,true,80,20).consume); // cannot steal existing scrollbar drag
 d.Reset();d.Step(true,true,false,100,20);d.Step(true,true,true,100,20);
 assert(d.Step(true,true,true,-10000,20).wheel==-120); // bounded per frame
 assert(d.Step(true,true,true,-10000,20).wheel==0); // no queued runaway scrolling
}
