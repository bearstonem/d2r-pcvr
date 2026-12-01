#include "menu_alerts.h"
#include <cassert>
#include <limits>
using namespace framevr::menualerts;
int main(){
 State s;assert(!s.Pending(4,5)[Character]);s.Session(11);
 auto p=s.Pending(4,5);assert(p[Character]&&p[Skills]&&!p[Quest]);
 s.VisitQuest();p=s.Pending(4,5);assert(p[Character]&&p[Skills]); // visiting never consumes points
 p=s.Pending(0,5);assert(!p[Character]&&p[Skills]);p=s.Pending(0,0);assert(!p[Skills]);
 s.QuestAlert(false);assert(s.Pending(0,0)[Quest]);
 s.Session(11);assert(s.Pending(0,0)[Quest]); // reopen menu, still unread
 s.VisitQuest();assert(!s.Pending(0,0)[Quest]);
 s.QuestAlert(true);assert(!s.Pending(0,0)[Quest]);
 s.QuestAlert(false);s.Session(12);assert(!s.Pending(0,0)[Quest]); // different hero
 s.QuestAlert(false);s.Session(0);s.QuestAlert(false);assert(!s.Pending(3,3)[Quest]);
 Rect r{10,12,300,90};assert(Parent(r,{75,12,2730,90},1));
 assert(Parent(r,{100,40,2880,1763},.5f));assert(r.x==142.5f&&r.y==52&&r.w==150&&r.h==45);
 auto m=Place(r,1536,864);assert(m.size>0&&m.x<r.x+r.w&&m.y>r.y);
 assert(Place({-200,0,20,20},1536,864).size==0);
 assert(Place({10,900,20,20},1536,864).size==0);
 assert(!Parent(r,{},std::numeric_limits<float>::quiet_NaN()));
 assert(!Parent(r,{},0));assert(!Parent(r,{},100));
 auto pixels=Paint(64);assert(pixels.size()==64*64*4&&pixels[3]==0);
 for(size_t i=0;i<pixels.size();i+=4)for(int c=0;c<3;++c)assert(pixels[i+c]<=pixels[i+3]);
}
