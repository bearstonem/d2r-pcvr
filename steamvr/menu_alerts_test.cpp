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
 assert(BadgeY(-18,65,90)==4);
 assert(BadgeY(8,65,90)==8);
 assert(BadgeY(40,65,90)==21);
 assert(BadgeY(-18,65,30)==-18);
}
