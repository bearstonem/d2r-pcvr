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
 assert(character.x==1608&&character.y==130.f&&character.size==64);
 assert(character.y-character.size/2==98&&character.y+character.size/2==162); // slight overhang above tab top112, no viewport crop
 auto skills=Place(anchor,container,viewport,bar,{1637,0,546,90});assert(skills.x==2698);
 auto quest=Place(anchor,container,viewport,bar,{2,0,546,90});assert(quest.x==1063);
 assert(Place(anchor,container,viewport,bar,{0,0,0,0}).size==0);
 std::vector<uint8_t> cache(4+64*64*4,0),art;
 cache[0]='P';cache[1]='M';cache[2]='B';cache[3]='1';cache[4]=200;cache[5]=100;cache[6]=50;cache[7]=128;
 assert(ParseArt(cache,art));assert(art.size()==64*64*4&&art[0]==147&&art[1]==72&&art[2]==34&&art[3]==128);
 assert(ParseArt(cache,art,false));assert(art[0]==74&&art[1]==16&&art[2]==4);
 cache[7]=255;assert(ParseArt(cache,art));assert(art[0]==200&&art[1]==100&&art[2]==50); // opaque artwork unchanged
 cache[7]=0;assert(ParseArt(cache,art));assert(art[0]==0&&art[1]==0&&art[2]==0);
 cache[0]='X';assert(!ParseArt(cache,art));cache.pop_back();assert(!ParseArt(cache,art));
}
