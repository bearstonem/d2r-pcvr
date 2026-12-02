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
 // Actual layout recorded from the offline VR game on 2026-12-02.
 Rect anchor{-1440,100,2880,1763},container{-1440,0,2880,1763},viewport{75,12,2730,90},bar{0,0,2730,90};
 auto character=Place(anchor,container,viewport,bar,{547,0,546,90});
 assert(character.x==1608&&character.y==126.5f&&character.size==65);
 assert(character.y-character.size/2<112); // the badge intentionally overhangs the viewport
 auto skills=Place(anchor,container,viewport,bar,{1637,0,546,90});assert(skills.x==2698);
 auto quest=Place(anchor,container,viewport,bar,{2,0,546,90});assert(quest.x==1063);
 assert(Place(anchor,container,viewport,bar,{0,0,0,0}).size==0);
 auto art=Paint(64);assert(art.size()==64*64*4&&art[3]==0);
 for(size_t i=0;i<art.size();i+=4)for(int c=0;c<3;++c)assert(art[i+c]<=art[i+3]);
}
