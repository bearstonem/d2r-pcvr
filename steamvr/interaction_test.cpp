#include "interactions.h"
#include "interaction_icons.h"
#include "interaction_paint.h"
#include "potion_scene.h"
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <string>
using namespace framevr::interaction;
namespace math=framevr::math;
static void Check(bool b,const char* s){if(!b){std::fprintf(stderr,"FAIL: %s\n",s);std::exit(1);}}
static float distance(Vec a,Vec b){return std::sqrt(math::Dot(a-b,a-b));}
struct Sim {
    Engine e;Input in;Output out;
    Sim(){in.active=true;in.tracked[0]=in.tracked[1]=true;in.session=10;in.epoch=1;in.head.p={0,1.7f,0};
        in.hand[0].p={.25f,1.3f,-.4f};in.hand[1].p={-.25f,1.3f,-.4f};
        in.snapshot.session=10;in.snapshot.equipmentKnown=in.snapshot.beltKnown=true;in.snapshot.activeSet=1;
        auto& b=in.snapshot.belt[0];b.known=true;b.count=2;b.revision=4;b.items[0]={42,1,Code('h','p','1')};b.items[1]={43,2,Code('m','p','1')};
        in.stage.known=true; // identity room-to-world frame
        Step(3);}
    Output Step(int count=1){while(count--){in.time+=.02;in.at=1000000+uint64_t(in.time*1000);in.snapshot.at=in.at;out=e.Step(in);}return out;}
};
int main(){
    auto twoBottles=[](Sim& s,bool together=false) {
        auto& b=s.in.snapshot.belt[3];b.known=true;b.count=1;b.revision=2;
        b.items[0]={99,1,Code('m','p','1')};
        s.in.hand[0].p=s.out.belt[0].p;s.in.hand[1].p=s.out.belt[3].p;
        s.in.grip[0]=1;
        if(together)s.in.grip[1]=1;
        s.Step(12);
        s.in.grip[1]=1;s.Step(12);
        Check(s.out.Holding(0)&&s.out.Holding(1)&&s.out.BottleMask()==3,"one independently owned bottle per hand");
        Check(s.out.bottles[0].item.handle==42&&s.out.bottles[1].item.handle==99,"distinct exact potion identities");
    };
    {
        Sim s;s.in.clickToDrink=true;twoBottles(s);
        const auto scene=framevr::potions::MakeScene(s.in,s.out);
        Check(scene.count==2,"both bottles rendered, both reserved belt models hidden");
        s.in.bottleTrigger[0]=s.in.bottleTrigger[1]=1;s.Step();
        const auto first=s.out.request;
        Check(first.action==Action::Potion&&first.item.handle==42,"first simultaneous click dispatched");
        s.in.bottleTrigger[0]=s.in.bottleTrigger[1]=0;s.Step(3);
        Check(s.out.request.action==Action::None,"second click waits for native reply");
        s.in.reply={first.sequence,s.in.session,Result::Applied};s.Step();
        const auto second=s.out.request;
        Check(second.action==Action::Potion&&second.item.handle==99&&second.sequence!=first.sequence,"second click survives release while queued");
        Check(s.out.bottles[0].empty&&!s.out.bottles[1].empty,"reply empties only matching hand");
        s.in.reply={second.sequence,s.in.session,Result::Applied};s.Step();
        Check(s.out.bottles[0].empty&&s.out.bottles[1].empty,"both drinks confirmed separately");
        Check(s.Step(10).request.action==Action::None,"neither drink repeats");
        s.in.floorKnown=true;s.in.floor=0;s.in.grip[0]=s.in.grip[1]=0;s.Step();
        Check(s.out.discards[0].active&&s.out.discards[1].active,"both empty bottles can be released together");
    }
    {
        Sim s;s.in.spellGrips=true;twoBottles(s,true);
        s.in.grip[0]=0;s.Step();
        Check(!s.out.Holding(0)&&s.out.Holding(1),"releasing one grip keeps other bottle held with spell grips enabled");
        s.in.cancel=true;s.Step();Check(!s.out.Holding(0)&&!s.out.Holding(1),"cancel releases both hands");
    }
    {   // Both grips held for a motion (spell grips), the hands then passing two bottles on the belt: no potion
        // (owner, 2026-12-14). Pressed at the bottles, both are taken as before.
        Sim s;s.in.spellGrips=true;
        auto& b=s.in.snapshot.belt[3];b.known=true;b.count=1;b.revision=2;b.items[0]={99,1,Code('m','p','1')};
        s.in.grip[0]=s.in.grip[1]=1;s.Step(12);   // pressed with the hands ahead of the chest, away from the belt
        s.in.hand[0].p=s.out.belt[0].p;s.in.hand[1].p=s.out.belt[3].p;s.Step(12);
        Check(!s.out.Holding(0)&&!s.out.Holding(1)&&s.out.request.action==Action::None,"both grips held for a motion: the hands passing the belt take no potion");
        s.in.grip[0]=s.in.grip[1]=0;s.Step(3);s.in.grip[0]=s.in.grip[1]=1;s.Step(12);
        Check(s.out.Holding(0)&&s.out.Holding(1)&&s.out.bottles[0].item.handle==42&&s.out.bottles[1].item.handle==99,"let go and pressed again at the bottles: both taken");
    }
    {   // One grip pressed at its bottle, the other with its hand away: the other hand arriving takes nothing
        Sim s;s.in.spellGrips=true;
        auto& b=s.in.snapshot.belt[3];b.known=true;b.count=1;b.revision=2;b.items[0]={99,1,Code('m','p','1')};
        s.in.hand[0].p=s.out.belt[0].p;s.in.grip[0]=s.in.grip[1]=1;s.Step(12);
        s.in.hand[1].p=s.out.belt[3].p;s.Step(12);
        Check(!s.out.Holding(0)&&!s.out.Holding(1),"one hand at the belt as both grips close, the other arriving later: no potion");
    }
    {
        Sim s;twoBottles(s);
        for(int h=0;h<2;++h) {
            s.in.hand[h].q=math::Multiply({0,0,-.70710678f,.70710678f},{.70710678f,0,0,.70710678f});
            s.in.hand[h].p={-.115f,1.6f,-.08f};
        }
        Request first;
        for(int i=0;i<20;++i){s.Step();if(s.out.request.action==Action::Potion)first=s.out.request;}
        Check(first.item.handle==42,"two simultaneous mouth dwells start one native request");
        s.in.hand[0].p=s.out.belt[0].p;s.in.hand[1].p=s.out.belt[3].p;
        s.in.reply={first.sequence,s.in.session,Result::Applied};s.Step();
        Check(s.out.request.item.handle==99,"completed second sip survives lowering hand while first confirms");
    }
    {
        Sim s;s.in.clickToDrink=true;twoBottles(s);
        s.in.bottleTrigger[0]=s.in.bottleTrigger[1]=1;s.Step();const auto first=s.out.request;
        s.in.snapshot.belt[3].items[0]={100,2,Code('m','p','1')};++s.in.snapshot.belt[3].revision;
        s.in.reply={first.sequence,s.in.session,Result::Applied};s.Step();
        Check(!s.out.Holding(1)&&s.out.request.action==Action::None,"queued second drink cannot consume a replacement item");
    }
    {
        Sim s;s.in.hand[0].p=s.in.hand[1].p=s.out.belt[0].p;
        s.in.grip[0]=s.in.grip[1]=1;s.Step();
        Check(s.out.Holding(0)!=s.out.Holding(1),"one native item cannot be reserved by both hands");
    }
    // The player's own speed: steady running is measured, jumps and gaps reset it.
    {
        Carry c;double time=0;Vec at{100,2,50};
        for(int i=0;i<20;++i){time+=.011;at=at+Vec{4*.011f,0,0};c.Update(time,at);}
        Check(c.known&&distance(c.velocity,{4,0,0})<.05f,"a steady run is measured in world metres per second");
        at=at+Vec{30,0,0};time+=.011;c.Update(time,at);
        Check(!c.known&&distance(c.velocity,{})<1e-6f,"a waypoint or portal jump is not a run");
        for(int i=0;i<3;++i){time+=.011;at=at+Vec{4*.011f,0,0};c.Update(time,at);}
        Check(c.known,"running is measured again after the jump");
        time+=.5;c.Update(time,at);Check(!c.known,"a gap in the frames resets it");
        c.Update(time+.011,{std::numeric_limits<float>::quiet_NaN(),0,0});Check(!c.known&&!c.have,"a broken position resets it");
    }
    // Integration: the quick-use inventory has no skill-category strip.
    for(int i=0;i<8;++i){
        const float x=.05f+(i%2)*.46f,y=.23f+(i/2)*.145f;
        Check(WheelCell(x+.22f,y+.065f,-1,MenuPage::EditItems)==i,"quick-use item rows keep their painted hit regions");
    }
    Check(WheelCell(.1f,.21f,-1,MenuPage::EditItems)==-1,"no invisible category buttons in the item picker");
    auto quick=[](Sim& s) {
        s.in.wheel=true;s.in.wheelHand=1;s.in.hover=QuickUseCell;
        s.in.snapshot.quick.known=true;s.in.snapshot.quick.assigned=Code('t','b','k');
        s.in.snapshot.quick.count=1;
        s.in.snapshot.quick.items[0]={{91,4,Code('t','b','k')},7,"Tome of Town Portal"};s.Step(3);
    };
    {
        Sim s;quick(s);s.in.trigger=1;s.Step();
        Check(s.out.request.action==Action::None,"quick use never consumes on initial press");
        s.Step(5);s.in.trigger=0;s.Step();
        Check(s.out.request.action==Action::UseItem&&s.out.request.item.handle==91&&!s.out.wheel,"short click dispatches exact carried item once on release");
        Check(s.Step(3).request.action==Action::None,"released quick use does not repeat");
    }
    {
        Sim s;quick(s);s.in.trigger=1;s.Step(35);
        Check(s.out.editor==3&&Page(s.out)==MenuPage::EditItems&&s.e.Page()==MenuPage::EditItems,"hold opens item picker");
        Check(s.out.request.action==Action::None&&s.out.itemOptions[0].quantity==7,"hold exposes actual inventory without use");
        s.in.trigger=0;s.Step();Check(s.out.request.action==Action::None,"release after hold cannot consume");
        s.in.hover=0;s.in.trigger=1;s.Step();
        Check(s.out.request.action==Action::BindItem&&s.out.request.revision==Code('t','b','k'),"picker saves assignment with prior-value guard");
        s.in.reply={s.out.request.sequence,s.in.session,Result::Applied};s.in.trigger=0;s.Step();
        Check(s.out.editor==0,"confirmed assignment returns to wheel");
    }
    for(int change=0;change<7;++change) {
        Sim s;quick(s);s.in.trigger=1;s.Step();
        if(change==0)s.in.hover=-1;
        if(change==1)s.in.snapshot.quick.known=false;
        if(change==2)s.in.snapshot.quick.items[0].item.handle++;
        if(change==3)s.in.snapshot.quick.items[0].quantity=0;
        if(change==4)s.in.tracked[0]=false;
        if(change==5)s.in.session++;
        if(change==6)s.in.wheelHand=0;
        s.in.trigger=0;s.Step();Check(s.out.request.action==Action::None,"lost pointer/tracking/session or changed/empty item cancels use");
    }
    {
        Sim s;quick(s);s.in.snapshot.quick.assigned=0;s.in.trigger=1;s.Step();s.in.trigger=0;s.Step();
        Check(s.out.editor==3&&s.out.request.action==Action::None,"empty slot short click opens assignment");
        s.Step();s.in.hover=8;s.in.trigger=1;s.Step();Check(s.out.request.action==Action::BindItem&&!s.out.request.index&&!s.out.request.item.handle,"clear slot uses explicit empty assignment");
    }
    {
        Sim s;quick(s);
        // The game's run / walk toggle (Movement speed, the combat walk) no longer passes through the
        // engine (2026-11-02): transport sends it on its own slot (interactionstate::ToggleRunWalk), so it
        // never takes the request slot a potion, holster draw or merc toss needs, never sets block (motion
        // input stays live) and never buzzes. Idle, the engine asks for nothing and blocks nothing.
        Sim gait;gait.Step(10);
        Check(gait.out.request.action==Action::None&&gait.out.feedback==0&&!gait.out.block,"idle: no request, no buzz, motion input free");
        auto c=Context(s.in.snapshot,s.out,true);s.in.snapshot.quick.items[0].quantity--;
        Check(c!=Context(s.in.snapshot,s.out,true),"count changes invalidate paint and old click eligibility");
        Check(!SameChoices(c,Context(s.in.snapshot,s.out,true)),"count changes hold clicks until painted");
    }
    {   // the open wheel stays up while a newer picture is painted; it opens only on its own
        Sim s;s.in.wheel=true;s.in.wheelHand=0;s.Step();
        const auto painted=Context(s.in.snapshot,s.out,true);
        auto beside=painted;beside.location={};beside.companions={};beside.effects={};beside.cue.slot=painted.cue.slot+1;
        Check(beside!=painted&&SameChoices(painted,beside),"the hands' notes repaint the atlas and move no cell");
        auto turned=painted;turned.map=!turned.map;Check(!SameChoices(painted,turned),"another page holds clicks");
        WheelImage image;
        Check(!image.Step(true,true,painted,turned),"does not open on another page's picture");
        Check(image.Step(true,true,painted,beside)&&image.Step(true,true,painted,turned),"open, it stays up through a page turn");
        Check(!image.Step(false,true,painted,turned)&&!image.Step(true,true,painted,turned),"closing forgets it");
        Check(image.Step(true,true,painted,painted)&&!image.Step(true,false,painted,painted),"a lost picture is not shown");
        image.Step(true,true,painted,painted);auto other=turned;other.hand=1;
        Check(!image.Step(true,true,painted,other),"the other hand's wheel waits for its own");
        image.Step(true,true,painted,painted);other=turned;++other.session;
        Check(!image.Step(true,true,painted,other),"another game's wheel waits for its own");
        // Slow frames (320 ms, 3 fps) leave the wheel open; a real pause closes it.
        for(int i=0;i<4;++i){s.in.time+=.3;Check(s.Step().wheel,"slow frames keep the wheel");}
        s.in.time+=.8;Check(!s.Step().wheel,"a pause closes it");
    }
    {   // At 3 fps the wheel's SETTINGS box still answers.
        Sim s;s.in.wheel=true;s.in.wheelHand=0;s.Step(3);
        s.in.time+=.3;s.in.hover=10;s.in.trigger=1;Check(s.Step().settings,"a slow frame's click opens VR Settings");
    }
    {
        Sim s;quick(s);
        Check(WheelCell(.1f,.1f,-1,MenuPage::Spells,1)==QuickUseCell,"quick slot shares hit and paint bounds");
        // The RUN / WALK box's corner (now VR Settings > Comfort > Moving > Movement speed) holds the GLYPHS box (glyph casting).
        Check(WheelCell(.85f,.14f,-1,MenuPage::Spells,1)==GlyphsCell,"no RUN / WALK box or movement slider on the wheel; the GLYPHS box in its corner");
        for(auto page:{MenuPage::Map,MenuPage::Developer,MenuPage::EditSlots,MenuPage::EditSkills,MenuPage::EditItems})
            Check(WheelCell(.1f,.1f,-1,page,1)!=QuickUseCell,"hidden quick control never intercepts another page");
    }
    {   // Druid: the lower-left box toggles which trigger skill the left claw's strikes cast
        Sim s;quick(s);s.in.leftStrikes=0;s.Step();
        Check(s.out.wheel&&s.out.leftStrikes==0,"the wheel shows the left claw's choice");
        s.in.hover=LeftStrikesCell;s.in.trigger=1;s.Step();
        Check(s.out.toggleLeftStrikes&&s.out.wheel&&s.out.request.action==Action::None&&s.out.feedback==1,"a click asks to save the other choice; the wheel stays open");
        Check(!s.Step(40).toggleLeftStrikes,"holding the trigger never toggles again");
        s.in.trigger=0;s.Step();s.in.leftStrikes=1;s.in.trigger=1;s.Step();
        Check(s.out.toggleLeftStrikes&&s.out.leftStrikes==1,"a fresh click toggles back");
        Sim other;quick(other);other.Step();other.in.hover=LeftStrikesCell;other.in.trigger=1;other.Step();
        Check(other.out.leftStrikes<0&&!other.out.toggleLeftStrikes&&other.out.feedback==3,"another class: no box, and a stray click only buzzes");
        auto c=Context(s.in.snapshot,s.out,true);auto flipped=s.out;flipped.leftStrikes=0;
        Check(c!=Context(s.in.snapshot,flipped,true),"a changed choice repaints the box");
        for(int hand:{-1,0,1}) {
            Check(WheelCell(.1f,.77f,-1,MenuPage::Spells,hand,false,0,true)==LeftStrikesCell,"left claw box shares hit and paint bounds");
            Check(WheelCell(.1f,.77f,-1,MenuPage::Spells,hand,false,0,false)!=LeftStrikesCell,"no box for other classes");
        }
        for(auto page:{MenuPage::Map,MenuPage::Developer,MenuPage::EditSlots,MenuPage::EditSkills,MenuPage::EditItems})
            Check(WheelCell(.1f,.77f,-1,page,1,false,0,true)!=LeftStrikesCell,"the left claw box never intercepts another page");
    }
    {   // Motions: the lower-right box opens the MOTIONS page; a card turns its motion on or off
        for(int hand:{-1,0,1}) {
            Check(WheelCell(.87f,.77f,-1,MenuPage::Spells,hand,false,0,false,true)==MotionsCell,"the MOTIONS box shares hit and paint bounds");
            Check(WheelCell(.87f,.77f,-1,MenuPage::Spells,hand,false,0,false,false)!=MotionsCell,"no box without motion spells");
        }
        for(const int count:{4,14,16})for(int i=0;i<MotionCards;++i){const auto b=MotionCardBounds(i,count);   // 16: the Warlock's, eight lower rows
            const int cell=WheelCell((b.left+b.right)/2,(b.top+b.bottom)/2,-1,MenuPage::Motions,0,false,0,false,false,count);
            Check(i<count?cell==MotionCardCell(i):(cell<MotionCardCell(0)||cell>=MotionCardCell(MotionCards)),"each card shares hit and paint bounds, and none past the class's last");
            Check(i>=count||(b.bottom<=.885f&&b.bottom-b.top>=.085f&&(i<2||MotionCardBounds(i-2,count).bottom<b.top)),"the cards stand over the footer, one under another");}
        Check(WheelCell(.5f,.45f,-1,MenuPage::Motions,0)!=8&&WheelCell(.5f,.03f,-1,MenuPage::Motions,0)==-1,"no wheel behind the MOTIONS page");
        Check(WheelCell(.1f,.93f,-1,MenuPage::Motions,0)==9,"its footer: SPELLS goes back");
        Sim s;s.in.wheel=true;s.in.snapshot.skillClass=1;s.Step(3);
        Check(s.out.motionsBox,"a Sorceress has the box");
        s.in.hover=MotionsCell;s.in.trigger=1;s.Step();
        Check(s.out.motions&&Page(s.out)==MenuPage::Motions,"the box opens the page");
        s.in.trigger=0;s.Step(3);s.in.hover=MotionCardCell(4);s.in.trigger=1;s.Step();
        Check(s.out.request.action==Action::ToggleMotion&&s.out.request.index==framevr::spellmotion::Bit(framevr::spellmotion::PageSkills[4]),"a card asks to turn its motion over");
        s.in.trigger=0;s.in.reply={s.out.request.sequence,s.out.request.session,Result::Applied};s.Step();s.in.reply={};
        Check(s.out.motions&&s.out.result==Result::Applied,"saved, the page stays open");
        s.Step(3);s.in.hover=9;s.in.trigger=1;s.Step();
        Check(!s.out.motions&&Page(s.out)==MenuPage::Spells,"SPELLS goes back");
        Sim other;other.in.wheel=true;other.Step(3);other.in.hover=MotionsCell;other.in.trigger=1;other.Step();
        Check(!other.out.motionsBox&&!other.out.motions,"another class: no box, no page");
        // The Paladin's and the Druid's own pages (owner, 2026-11-04): a card's bit is the card's.
        for(int skillClass:{3,5,7}) {
            namespace sm=framevr::spellmotion;
            const auto motions=sm::PageOf(skillClass);
            Sim c;c.in.wheel=true;c.in.snapshot.skillClass=skillClass;c.Step(3);
            Check(c.out.motionsBox,"the Paladin and the Druid have the box");
            c.in.hover=MotionsCell;c.in.trigger=1;c.Step();
            Check(c.out.motions&&Page(c.out)==MenuPage::Motions,"their box opens the page");
            c.in.trigger=0;c.Step(3);c.in.hover=MotionCardCell(motions.count-1);c.in.trigger=1;c.Step();
            Check(c.out.request.action==Action::ToggleMotion&&c.out.request.index==motions.count-1,"a card turns its own bit over");
            c.in.trigger=0;c.in.reply={c.out.request.sequence,c.out.request.session,Result::Applied};c.Step();c.in.reply={};
            c.Step(3);
            if(motions.count<MotionCards) {   // the Warlock's sixteen fill the page: no cell past its last card
                c.in.hover=MotionCardCell(motions.count);c.in.trigger=1;c.Step();
                Check(c.out.request.action==Action::None&&c.out.feedback==3,"past the class's cards: nothing to turn over");
            }
            c.in.trigger=0;c.Step(3);c.in.hover=9;c.in.trigger=1;c.Step();
            Check(!c.out.motions&&Page(c.out)==MenuPage::Spells,"SPELLS goes back");
        }
        for(int skillClass:{8,-1}) {
            Sim c;c.in.wheel=true;c.in.snapshot.skillClass=skillClass;c.Step(3);c.in.hover=MotionsCell;c.in.trigger=1;c.Step();
            Check(!c.out.motionsBox&&!c.out.motions,"an unknown class: no motions, no box");
        }
    }

    {
        Sim s;s.in.wheel=true;s.Step(3);s.in.hover=13;s.in.trigger=1;s.Step();
        Check(!s.out.developer&&s.out.request.action==Action::None,"retail snapshot cannot open developer page");
        s.in.snapshot.developer=true;s.in.snapshot.devClass=3;
        s.in.trigger=0;s.Step();s.in.trigger=1;s.Step();
        Check(s.out.developer&&s.e.Page()==MenuPage::Developer,"developer footer opens page");
        Check(!MapWanted(s.in,s.out,s.in.at),"developer page does not capture map");
        s.in.hover=DeveloperCell(framevr::dev::Level10Choice);s.in.trigger=0;s.Step();s.in.trigger=1;s.Step();
        const auto r=s.out.request;
        Check(r.action==Action::Developer&&r.index==framevr::dev::Level10Choice&&s.out.select==-2,"destination requests native dev action, never casts");
        Check(s.Step(5).request.action==Action::None,"held trigger cannot repeat destination");
        s.in.reply={r.sequence,r.session,Result::Dispatched};s.in.trigger=0;s.Step();
        Check(s.out.result==Result::Dispatched,"dispatch remains distinct from applied");
        s.in.snapshot.devClass=-1;s.in.trigger=1;s.Step();
        Check(s.out.request.action==Action::None,"unknown/classic class cannot request mutations");
        s.in.trigger=0;s.Step();s.in.hover=9;s.in.trigger=1;s.Step();
        Check(!s.out.developer&&!s.out.map&&s.e.Page()==MenuPage::Spells,"spells footer leaves dev page");
        s.in.trigger=0;s.Step();s.in.hover=13;s.in.trigger=1;s.Step();
        s.in.wheel=false;s.Step();s.in.trigger=0;s.Step();s.in.wheel=true;s.in.hover=-1;s.Step();
        Check(s.out.developer&&s.e.Page()==MenuPage::Developer,"a plain close keeps the developer page for the next open");
        s.in.cancel=true;s.Step();s.in.cancel=false;s.in.wheel=false;s.Step();s.in.wheel=true;s.Step();
        Check(!s.out.developer&&s.e.Page()==MenuPage::Spells,"the engine's cancel (no button sends it in game) leaves the developer page, as before");
        for(bool chat:{false,true}) {   // DEV last: the fifth tab, the sixth with CHAT (a multiplayer game)
            const auto tab=FooterBounds(chat?5:4,MenuPage::Spells,true,chat);
            Check(WheelCell((tab.left+tab.right)/2,.93f,-1,MenuPage::Spells,0,true,0,false,false,14,chat)==13,"developer footer hit matches paint bounds");
        }
        Check(WheelCell(.5f,.45f,-1,MenuPage::Developer,0,true)==-1,"no hidden center spell behind developer page");
        Check(WheelCell(.25f,.27f,-1,MenuPage::Developer,0,true)==DeveloperCell(framevr::dev::Level10Choice),"developer rows share painter hit boxes");
        Check(WheelCell(.25f,.27f,-1,MenuPage::Developer,0,false)==-1,"disabled developer page has no actions");
        for(int i=0;i<int(framevr::dev::Choices.size());++i) {
            const auto b=DeveloperBounds(i);
            Check(WheelCell((b.left+b.right)/2,(b.top+b.bottom)/2,-1,MenuPage::Developer,0,true,framevr::dev::PageFor(i))==DeveloperCell(i),"every dev button has its own click target on its page");
            Check(b.bottom*768<628,"dev buttons do not overlap status text or footer");
        }
        Output o;o.developer=true;auto a=Context(s.in.snapshot,o,true);o.developer=false;
        Check(a!=Context(s.in.snapshot,o,true),"dev page switch invalidates painted atlas");
        o.developer=true;a=Context(s.in.snapshot,o,true);s.in.snapshot.devClass=0;
        Check(a!=Context(s.in.snapshot,o,true),"changing class invalidates gear names in the painted atlas");
        a=Context(s.in.snapshot,o,true);o.devPage=1;
        Check(a!=Context(s.in.snapshot,o,true),"scenic page invalidates the previous page's paint and click eligibility");
    }
    for(int choice=0;choice<int(framevr::dev::Choices.size());++choice) {
        Sim s;s.in.snapshot.developer=true;s.in.snapshot.devClass=3;s.in.wheel=true;s.Step(3);
        s.in.hover=13;s.in.trigger=1;s.Step();s.in.trigger=0;s.Step();
        const int page=framevr::dev::PageFor(choice);
        const auto tab=DeveloperPageBounds(page);
        s.in.hover=WheelCell((tab.left+tab.right)/2,(tab.top+tab.bottom)/2,-1,MenuPage::Developer,0,true,s.out.devPage);
        s.in.trigger=1;s.Step();
        Check(s.out.devPage==page&&s.out.request.action==Action::None,"developer page tab changes pages without teleporting or granting gear");
        Check(s.Step(5).request.action==Action::None,"holding a page tab cannot dispatch a command");
        s.in.trigger=0;s.Step();
        const auto b=DeveloperBounds(choice);
        s.in.hover=WheelCell((b.left+b.right)/2,(b.top+b.bottom)/2,-1,MenuPage::Developer,0,true,s.out.devPage);
        s.in.trigger=1;s.Step();
        Check(s.out.request.action==Action::Developer&&s.out.request.index==choice&&s.out.select==-2,"dev button requests its action without a spell or footer action");
        Check(s.Step(5).request.action==Action::None,"held dev button cannot repeat gear or travel");
    }
    {
        Sim s;s.in.snapshot.developer=true;s.in.snapshot.devClass=3;s.in.wheel=true;s.Step(3);
        s.in.hover=13;s.in.trigger=1;s.Step();s.in.trigger=0;s.Step();
        s.in.hover=DeveloperPageCell(1);s.in.trigger=1;s.Step();s.in.trigger=0;s.Step();
        s.in.hover=DeveloperCell(0);s.in.trigger=1;s.Step();
        Check(s.out.request.action==Action::None,"a stale choice from the previous page cannot grant gear or travel");
        Check(WheelCell(.25f,.82f,-1,MenuPage::Developer,0,true,1)==-1,"space below scenic rows has no hidden action");
        s.in.wheel=false;s.in.trigger=0;s.Step();s.in.wheel=true;s.in.hover=-1;s.Step();
        Check(s.out.developer&&s.out.devPage==1,"reopening the wheel: DEV on the page it was left on");
        s.in.hover=9;s.in.trigger=1;s.Step();s.in.trigger=0;s.Step();s.in.hover=13;s.in.trigger=1;s.Step();
        Check(s.out.developer&&s.out.devPage==1,"leaving DEV and coming back: its last page");
        s.in.trigger=0;s.in.cancel=true;s.Step();s.in.cancel=false;s.in.wheel=false;s.Step();s.in.wheel=true;s.Step();
        s.in.hover=13;s.in.trigger=1;s.Step();
        Check(s.out.developer&&s.out.devPage==0,"after the engine's cancel, DEV starts on gear and test controls, as before");
    }
    for(int footer=0;footer<FooterCount(MenuPage::Developer,true);++footer) {
        Sim s;s.in.snapshot.developer=true;s.in.snapshot.devClass=3;s.in.wheel=true;s.Step(3);
        s.in.hover=13;s.in.trigger=1;s.Step();s.in.trigger=0;s.Step();
        const auto b=FooterBounds(footer,MenuPage::Developer,true);
        s.in.hover=WheelCell((b.left+b.right)/2,(b.top+b.bottom)/2,-1,MenuPage::Developer,0,true);
        s.in.trigger=1;s.Step();
        Check(s.out.request.action==Action::None,"developer footer cannot trigger travel when destinations exceed nine");
    }
    for(int cls=0;cls<8;++cls) {
        Sim s;s.in.snapshot.developer=true;s.in.snapshot.devClass=cls;s.in.wheel=true;s.Step(3);
        s.in.hover=13;s.in.trigger=1;s.Step();s.in.trigger=0;s.Step();
        s.in.hover=DeveloperCell(0);s.in.trigger=1;s.Step();
        Check(s.out.request.action==Action::Developer&&s.out.request.index==0,"each expansion class can request preparation");
    }
    for(int hand:{0,1})for(float yaw:{0.f,1.2f}) {
        Sim s;s.in.head.q=math::Yaw(yaw);s.Step();
        s.in.hand[hand].p=s.out.belt[0].p;s.in.grip[hand]=1;
        Check(s.Step().bottleHand==hand,"grab before natural sip");
        const auto mouth=s.in.head.p+math::Rotate(s.in.head.q,{0,-.10f,-.08f});
        const float pitch=1.f+Pi/2;
        s.in.hand[hand].q=math::Multiply(math::Yaw(yaw),{std::sin(pitch/2),0,0,std::cos(pitch/2)});
        const auto offset=framevr::potions::Opening({},s.in.hand[hand].q);
        // A 57-degree tilt with the opening in front of the headset should
        // drink without forcing the controller into the physical headset.
        s.in.hand[hand].p=mouth-offset+math::Rotate(s.in.head.q,{0,0,-.14f});
        s.Step();int count=0;Request request;
        for(int i=0;i<20;++i) {
            const float gap=i%2?.14f:.18f;
            s.in.hand[hand].p=mouth-offset+math::Rotate(s.in.head.q,{0,0,-gap});
            s.Step();if(s.out.request.action==Action::Potion){++count;request=s.out.request;}
        }
        Check(count==1&&request.item.handle==42,"natural sip tolerates boundary wobble and requests exact bottle once");
        s.in.reply={request.sequence,s.in.session,Result::Applied};s.Step();
        Check(s.out.bottleEmpty&&s.out.feedbackHand==hand,"drink confirmation belongs to the holding hand");
    }
    {
        Sim s;s.in.hand[0].p=s.out.belt[0].p;s.in.grip[0]=1;s.Step();
        const auto mouth=s.in.head.p+Vec{0,-.10f,-.08f};
        s.in.hand[0].q={};s.in.hand[0].p=mouth-framevr::potions::Opening({},{} )+Vec{0,0,-.18f};
        for(int i=0;i<30;++i)Check(s.Step().request.action==Action::None,"exit tolerance alone cannot begin drinking");
    }
    for(int hand=0;hand<2;++hand)for(int key=0;key<5;++key){
        Sim s;s.in.snapshot.bindingsEditable=true;s.in.snapshot.bindingBank=0;s.in.snapshot.skillCount=1;
        auto& choice=s.in.snapshot.catalog[0];choice.id=47;choice.known=choice.available=true;
        s.in.wheelHand=hand;s.in.wheel=true;s.Step(3);
        s.in.hover=key;s.in.trigger=1;s.Step();
        const int slot=framevr::skills::HandSlot(hand,key);
        Check(s.out.editor==2&&s.out.editSlot==slot&&s.out.select==-2,"hand wedge edits its own binding without casting");
        s.in.trigger=0;s.Step();s.in.hover=0;s.in.trigger=1;s.Step();
        const auto r=s.out.request;
        Check(r.action==Action::BindSkill&&r.index==slot&&CanBind(s.in.snapshot,r,s.in.at),"all ten bindings use validated native requests");
        s.in.trigger=0;s.in.reply={r.sequence,s.in.session,Result::Applied};s.Step();
        Check(s.out.wheel&&s.out.editor==0&&s.out.select==-2,"assignment returns to same wheel, no cast or trigger reselection");
        s.in.wheelHand=1-hand;s.in.trigger=1;s.Step();
        Check(s.out.editor==0&&s.out.request.action==Action::None,"switching wheels with held selection trigger cannot edit another slot");
    }
    for(int dominant=0;dominant<2;++dominant)for(float side:{-.23f,.23f}){
        Sim s;Config c;c.dominant=dominant;s.e.Configure(c);s.Step(4);
        s.in.hand[dominant].p=s.in.head.p+Vec{side,-.2f,.14f};s.Step(10);
        s.in.trigger=1;
        Check(s.Step().request.action==Action::None&&!s.out.block,"trigger behind shoulder remains available for javelin wind-up");
        s.in.trigger=0;s.Step();s.in.grip[dominant]=1;
        const auto r=s.Step().request;
        Check(r.action==Action::Equip&&r.index==2&&s.out.block,"dominant grip at either shoulder requests opposite native set and blocks attacks");
        for(int i=0;i<12;++i)Check(s.Step().request.action==Action::None,"one shoulder press issues exactly one request");
        s.in.reply={r.sequence,s.in.session,Result::Applied};s.in.snapshot.activeSet=2;
        Check(s.Step().result==Result::Applied&&s.out.feedbackHand==dominant,"shoulder swap waits for native equipment confirmation and pulses the dominant hand");
        s.in.grip[dominant]=0;s.Step(3);
        s.in.grip[dominant]=1;
        Check(s.Step().request.index==1,"second deliberate shoulder press returns to set I");
    }
    // The tabbed menu on leather (leather_menu.h): the left hand over the left shoulder, a fresh grip.
    for(int dominant=0;dominant<2;++dominant){
        Sim s;Config c;c.dominant=dominant;s.e.Configure(c);s.in.leatherReach=true;s.Step(4);
        s.in.hand[1].p=s.in.head.p+Vec{-.23f,-.2f,.14f};s.Step(10);
        Check(!s.out.inventory&&!s.out.block,"the left hand behind the shoulder without grip changes nothing");
        s.in.grip[1]=1;const auto o=s.Step();
        if(dominant==0){
            Check(o.inventory&&o.block&&o.request.action==Action::None&&o.feedback==1&&o.feedbackHand==1,
                  "left grip over the left shoulder opens the tabbed menu with a tick, no weapon swap");
            for(int i=0;i<12;++i)Check(!s.Step().inventory,"one press opens it once");
            s.in.grip[1]=0;s.Step(3);s.in.grip[1]=1;Check(s.Step().inventory,"a new press asks again (the menu was not opened)");
        } else Check(!o.inventory&&o.request.action==Action::Equip,"with Dominant hand = Left the left shoulder stays the weapon swap");
    }
    {Sim s;s.Step(4);s.in.hand[1].p=s.in.head.p+Vec{-.23f,-.2f,.14f};s.Step(10);s.in.grip[1]=1;
     Check(!s.Step().inventory&&!s.out.block,"[interactions] leather_menu=0 leaves the left shoulder alone");}
    {Sim s;s.in.leatherReach=true;s.Step(4);s.in.hand[0].p=s.in.head.p+Vec{-.23f,-.2f,.14f};s.Step(10);s.in.grip[0]=1;
     const auto o=s.Step();Check(!o.inventory&&o.request.action==Action::Equip,"the right hand over the left shoulder still swaps weapons");}
    {Sim s;s.in.leatherReach=true;s.Step(4);s.in.hand[1].p=s.in.head.p+Vec{-.23f,-.2f,.14f};s.in.wheel=true;s.in.wheelHand=0;s.Step(10);
     s.in.grip[1]=1;Check(!s.Step().inventory,"an open wheel keeps the left grip");}
    {Sim s;s.in.hand[0]=s.out.holster[1];s.in.grip[0]=1;s.Step();s.in.hand[0].p.z-=.2f;
     Check(s.Step().request.action==Action::None,"hip pulls are disabled in the default controls");}
    {
        Sim s;
        // Resting hands previously froze the waist, even for a small step or turn.
        s.in.hand[0].p=s.out.belt[0].p;s.in.hand[1].p=s.out.belt[3].p;
        s.in.head.p={.04f,1.66f,.02f};s.in.head.q=math::Yaw(.25f);s.Step();
        auto center=(s.out.belt[0].p+s.out.belt[3].p)*.5f;
        auto delta=center-s.in.head.p;
        Check(std::fabs(delta.x+.26f*std::sin(.25f))<1e-5f&&
            std::fabs(delta.z+.26f*std::cos(.25f))<1e-5f&&std::fabs(delta.y+.57f)<1e-5f,
            "lowered hands cannot freeze front belt during a small turn, step or crouch");
        const math::Quat pitch{std::sin(-Pi/6),0,0,std::cos(-Pi/6)};
        const math::Quat roll{0,0,std::sin(.3f),std::cos(.3f)};
        s.in.head.p={1.2f,1.55f,.7f};
        s.in.head.q=math::Multiply(math::Yaw(Pi/2),math::Multiply(pitch,roll));s.Step();
        for(int i=0;i<4;++i) {
            const auto p=s.out.belt[i].p,up=math::Rotate(s.out.belt[i].q,{0,1,0});
            Check(std::fabs(p.x-.94f)<1e-5f&&std::fabs(p.y-.98f)<1e-5f&&
                std::fabs(p.z-(.7f-(i-1.5f)*.095f))<1e-5f&&up.y>.99999f,
                "quarter turn follows immediately; downward gaze and roll keep bottles upright at waist");
        }
        // Avoid an arbitrary 180-degree flip around a straight-down gaze.
        for(float tilt:{-Pi/2-.015f,-Pi/2,-Pi/2+.015f}) {
            s.in.head.q=math::Multiply(math::Yaw(-.8f),{std::sin(tilt/2),0,0,std::cos(tilt/2)});s.Step();
            Check(std::fabs(math::Heading(s.out.body.q)-Pi/2)<1e-5f,
                "near-vertical gaze retains last reliable waist heading");
        }
        s.in.head.q=math::Yaw(-Pi/2);s.Step();
        Check(std::fabs(s.out.belt[0].p.x-1.46f)<1e-5f,"belt resumes following when horizontal heading returns");
        s.in.snapshot.belt[1]=s.in.snapshot.belt[0];s.in.snapshot.belt[1].items[0].handle=99;
        s.in.hand[0]=s.out.belt[0];
        s.in.hand[0].q=math::Multiply(s.in.hand[0].q,{.70710678f,0,0,.70710678f});
        s.in.grip[0]=1;s.Step();
        Check(s.out.bottle==0,"grab uses the moved belt position");
        s.in.head.p={2,1.4f,1};s.in.head.q=math::Yaw(0);s.in.hand[0].p={2.3f,1.2f,.8f};s.Step();
        auto scene=framevr::potions::MakeScene(s.in,s.out);
        Check(s.out.bottle==0&&s.out.bottleItem.handle==42&&scene.count==2&&
            std::fabs(scene.items[0].pose.p.z-.74f)<1e-5f&&
            std::fabs(scene.items[1].pose.p.x-2.3f)<1e-5f&&s.out.request.action==Action::None,
            "belt follows while drinking hand moves independently; grabbed identity and other bottle remain intact");
        s.in.grip[0]=0;s.Step();scene=framevr::potions::MakeScene(s.in,s.out);
        Check(s.out.bottle<0&&scene.count==2&&std::fabs(scene.items[0].pose.p.z-.74f)<1e-5f,
            "unused bottle returns to current waist position, not original grab location");
        Config seated;seated.seated=true;s.e.Configure(seated);s.Step(3);
        Check(std::fabs(s.out.belt[0].p.y-1.05f)<1e-5f,"body-following belt retains seated reach height");
    }
    {
        Sim s;Config legacy;legacy.holsters=true;s.e.Configure(legacy);s.Step(3);s.in.hand[0]=s.out.holster[1];s.in.grip[0]=1;s.Step();
        const auto yaw=math::Yaw(.8f);const Vec step{.3f,0,.2f};
        for(auto* p:{&s.in.head,&s.in.hand[0],&s.in.hand[1]}) {
            p->p=math::Rotate(yaw,p->p)+step;p->q=math::Multiply(yaw,p->q);
        }
        Check(s.Step().owner[0]==Owner::Holster&&s.out.request.action==Action::None,
            "turning and stepping with hand on attached holster cannot swap weapons");
        s.in.hand[0].p=s.in.hand[0].p+math::Rotate(yaw,{0,0,-.15f});
        Check(s.Step().request.action==Action::Equip&&s.out.request.index==2,
            "intentional pull relative to moving body still draws the chosen weapon set");
    }
    for(int slot=4;slot<8;++slot) {
        Sim s;s.in.snapshot.bindingsEditable=true;s.in.snapshot.bindingBank=0;s.in.snapshot.skillCount=1;
        for(auto& skill:s.in.snapshot.skills)skill.known=true;
        auto& skill=s.in.snapshot.catalog[0];skill.id=70;skill.available=skill.known=true;
        auto click=[&](int hit){s.in.trigger=0;s.Step();s.in.hover=hit;s.in.trigger=1;return s.Step();};
        s.in.wheel=true;click(11);Check(click(slot).editSlot==slot,"alternate wheel slot opens editor");
        const auto r=click(0).request;
        Check(r.action==Action::BindSkill&&r.index==slot&&r.skill==70&&CanBind(s.in.snapshot,r,s.in.at),"all LT variant slots use validated native assignment");
    }
    {
        Sim s;s.in.hand[1].p=s.out.belt[0].p;s.in.quickCast=true;s.in.grip[1]=1;
        Check(s.Step().bottle<0&&s.out.owner[1]!=Owner::Bottle,"alternate shortcut grip cannot grab belt potion");
    }
    {
        Sim s;s.in.snapshot.bindingsEditable=true;s.in.snapshot.bindingBank=0;s.in.snapshot.skillCount=10;
        for(int i=0;i<8;++i)s.in.snapshot.skills[i].known=true;
        for(int i=0;i<10;++i){auto& skill=s.in.snapshot.catalog[i];skill.id=36+i;skill.available=skill.known=true;}
        auto click=[&](int hit){s.in.trigger=0;s.Step();s.in.hover=hit;s.in.trigger=1;return s.Step();};
        s.in.wheel=true;
        Check(click(11).editor==1&&s.out.select==-2,"editor does not select a combat slot");
        Check(click(2).editor==2&&s.out.editSlot==2&&s.out.editCount==8,"unassigned slot opens available skills");
        Check(click(10).editPage==1&&s.out.editCount==2,"skill pagination bounded by actual skills");
        Check(WheelCell(.1f,.34f,-1,MenuPage::EditSkills)==0&&WheelCell(.8f,.15f,-1,MenuPage::EditSkills)==8,"skill rows and clear button hit regions");
        Check(WheelCell(.5f,.34f,-1,MenuPage::EditSkills)==-1,"skill column gap cannot assign");
        // Choices stay fixed while this page is displayed. Native validation
        // checks the chosen identity, never a list index that can be reordered.
        s.in.snapshot.catalog[0].id=200;
        const auto request=click(0).request;
        Check(request.action==Action::BindSkill&&request.index==2&&request.skill==44&&request.bank==0&&s.out.select==-2,"binding names exact skill and slot without casting");
        Check(CanBind(s.in.snapshot,request,s.in.at),"fresh known learned skill can bind");
        for(int i=0;i<10;++i)Check(s.Step().request.action==Action::None&&s.out.block,"held trigger cannot repeat binding or cast");
        auto changed=s.in.snapshot;changed.bindingBank=16;
        Check(!CanBind(changed,request,s.in.at),"weapon-set change refuses stale binding");
        changed=s.in.snapshot;changed.skills[2].id=70;
        Check(!CanBind(changed,request,s.in.at),"concurrent slot change is not overwritten");
        changed=s.in.snapshot;changed.catalog[8].owner=123;
        Check(!CanBind(changed,request,s.in.at),"different item owner is not the chosen skill");
        Check(!CanBind(s.in.snapshot,request,s.in.at+651),"stale catalog refuses write");
        s.in.reply={request.sequence,10,Result::Applied};s.in.snapshot.skills[2]=s.in.snapshot.catalog[8];
        Check(s.Step().editor==1&&s.out.result==Result::Applied,"native readback returns to slots");
        click(2);const auto clear=click(8).request;
        Check(clear.action==Action::BindSkill&&clear.skill==-1&&clear.previousSkill==44&&CanBind(s.in.snapshot,clear,s.in.at),"clear is an explicit validated native request");
        s.in.cancel=true;Check(s.Step().cancelPending&&!s.out.wheel&&s.out.editor==0,"cancel drops pending edit and requires rearm");
        s.in.cancel=false;s.in.wheel=false;s.in.trigger=0;s.Step();s.in.wheel=true;click(11);click(1);
        s.in.tracked[0]=false;
        Check(s.Step().editor==0&&s.out.cancelPending&&s.out.block,"tracking loss closes editor without binding");
    }
    Check(icons::ItemKey({1,1,Code('h','p','1')})=="i20317068","native little-endian item icon code");
    Check(icons::ItemKey({1,1,Code('h','p','1',0)})=="i20317068","NUL-padded native item code");
    Check(icons::ItemKey({1,1,Code('h','a','x'),7,0})=="u0","unique item uses its record artwork");
    Check(icons::ItemKey({1,1,Code('h','a','x'),5,4})=="t4","set item uses its record artwork");
    Check(icons::ItemKey({}).empty(),"empty slot has no stale icon");
    {
        Sim s;s.in.hand[1].p={-.18f,1.35f,-.24f};
        Check(!s.Step().wrist,"natural grip orientation hides wrist vitals");
        s.in.hand[1].q={0,0,1,0};
        Check(!s.Step().wrist,"old upside-down +/-Y assumption is not a watch gesture");
        s.in.hand[1].q={0,0,.70710678f,.70710678f};
        Check(!s.Step().wrist,"left palm facing eyes does not reveal back-of-wrist watch");
        s.in.hand[1].q={0,0,-.70710678f,.70710678f};
        Check(s.Step().wrist,"OpenXR left grip -X rolled upward reveals watch");
        const auto panel=WristPanel(s.in.hand[1],s.in.head);
        const auto normal=math::Rotate(panel.q,{0,0,1});
        Check(math::Dot(normal,math::Normalized(s.in.head.p-panel.p))>.65f,
            "revealed panel front faces the eyes, not away from them");
        Check(math::Dot(panel.p-s.in.hand[1].p,normal)>.05f,
            "panel offset is on the same wrist face as its front");
        const auto headUp=math::Rotate(s.in.head.q,{0,1,0});
        Check(math::Dot(math::Rotate(panel.q,{0,1,0}),headUp)>=-1e-5f,
            "watch text cannot be upside down relative to the head");
        s.in.tracked[0]=false;
        Check(s.Step().wrist&&s.out.block&&s.out.request.action==Action::None,
            "untracked resting right hand keeps passive watch, blocks combat");
        s.in.tracked[0]=true;s.Step(2);
        s.in.tracked[1]=false;Check(!s.Step().wrist,"untracked left wrist hides watch");
        s.in.tracked[1]=true;s.Step(2);
        s.in.active=false;Check(!s.Step().wrist,"native menu hides passive watch");
        s.in.active=true;s.Step(2);
        const auto yaw=math::Yaw(1.2f);
        for(auto* p:{&s.in.hand[1],&s.in.head}){p->p=math::Rotate(yaw,p->p);p->q=math::Multiply(yaw,p->q);}
        Check(s.Step().wrist,"wrist reveal is independent of world heading");
        s.in.hand[1].p=s.in.head.p+Vec{0,-.8f,0};
        Check(!s.Step().wrist,"distant hand does not reveal panel");
        s.in.hand[1].p=s.in.head.p;
        Check(!s.Step().wrist,"coincident hand and eyes cannot reveal panel");
        s.in.hand[1].p.x=std::numeric_limits<float>::quiet_NaN();
        Check(!s.Step().wrist,"lost wrist tracking hides panel");
    }
    {
        using framevr::vitals::Location;
        Sim s;s.in.vitalsLocation=Location::Palm;
        s.in.hand[1].p={-.18f,1.35f,-.24f};s.in.hand[1].q={0,0,.70710678f,.70710678f};
        Check(!s.Step(10).palm&&!s.out.vitals,"brief palm-up motion cannot flash the HUD");
        Check(s.Step(5).palm&&s.out.vitals&&!s.out.wrist&&!s.out.block,"deliberate palm-up reveals passive vitals");
        const auto panel=PalmPanel(s.in.hand[1],s.in.head);
        Check(Valid(panel)&&math::Dot(math::Rotate(panel.q,{0,0,1}),PalmNormal(s.in.hand[1]))>.9999f&&
            math::Dot(panel.p-s.in.hand[1].p,PalmNormal(s.in.hand[1]))>.05f,"panel follows the palm face with a hover gap");
        const auto yaw=math::Yaw(1.2f);
        for(auto* pose:{&s.in.hand[1],&s.in.head}){pose->p=math::Rotate(yaw,pose->p);pose->q=math::Multiply(yaw,pose->q);}
        Check(s.Step().palm,"palm reveal follows world heading");
        s.in.tracked[0]=false;Check(s.Step(20).palm&&s.out.block,"occluded right hand does not hide passive left-palm vitals");
        s.in.tracked[1]=false;Check(!s.Step().palm,"left tracking loss immediately hides palm");
        s.in.tracked[1]=true;Check(!s.Step(10).palm&&s.Step(5).palm,"tracking recovery requires a fresh dwell");
        s.in.leftTrigger=1;Check(!s.Step(20).palm,"left trigger casting cannot summon palm HUD");
        s.in.leftTrigger=0;s.in.leftCasting=true;Check(!s.Step(20).palm,"left face-button casting also hides palm HUD");
        s.in.leftCasting=false;s.in.grip[1]=1;Check(!s.Step(20).palm,"left grip actions hide palm HUD");
        s.in.grip[1]=0;s.in.quickCast=true;Check(s.Step(15).palm,"right-hand casting permits checking idle left palm");
        s.in.wheel=true;Check(!s.Step().palm,"wheel hides palm");s.in.wheel=false;
        Check(s.Step(15).palm,"closing wheel re-enables deliberate gesture");
        s.in.active=false;Check(!s.Step().palm,"native menus hide palm");s.in.active=true;
        Check(!s.Step(10).palm&&s.Step(5).palm,"returning from menus rearms palm dwell");
        ++s.in.epoch;Check(!s.Step().palm&&s.Step(15).palm,"recenter resets palm dwell");
        ++s.in.session;Check(!s.Step(20).palm,"stale character snapshot hides palm");
        s.in.snapshot.session=s.in.session;Check(s.Step(15).palm,"new character gets fresh dwell");
        s.in.time+=.3;Check(!s.Step().palm&&s.Step(15).palm,"frame gap resets palm dwell");
        s.in.hand[1].p=s.in.head.p+Vec{0,-.9f,0};Check(!s.Step().palm,"lowered palm stays hidden");
        s.in.hand[1].p=s.in.head.p+math::Rotate(s.in.head.q,{0,-.3f,.3f});Check(!s.Step(20).palm,"palm behind head cannot reveal HUD");
        s.in.hand[1].p.x=NAN;Check(!s.Step(20).palm,"invalid palm pose cannot reveal HUD");
    }
    {
        using framevr::vitals::Location;
        for(auto location:{Location::Wrist,Location::Palm,Location::Either,Location::Off}){
            Sim s;s.in.vitalsLocation=location;s.in.hand[1].p={-.18f,1.35f,-.24f};
            s.in.hand[1].q={0,0,-.70710678f,.70710678f};s.Step(20);
            Check(s.out.wrist&&s.out.vitals==(location==Location::Wrist||location==Location::Either),"wrist vitals obey placement selection");
            Check(NavigationWanted(s.in,s.out,s.in.at),"navigation survives Palm and Off vitals choices");
            s.in.hand[1].q={0,0,.70710678f,.70710678f};s.Step(20);
            Check(s.out.vitals==(location==Location::Palm||location==Location::Either),"palm vitals obey placement selection");
        }
        Sim s;s.in.snapshot.vitalsKnown=true;s.in.snapshot.health=12;s.in.snapshot.maxHealth=100;
        Check(!s.Step().critical&&s.out.feedback!=4,"default low health cannot cause unsolicited popup or haptics");
        s.in.criticalAlerts=true;Check(s.Step().critical,"low health alert requires explicit opt-in");
        s.in.criticalAlerts=false;Check(!s.Step().critical,"opt-out immediately dismisses an active alert");
        s.in.criticalAlerts=true;s.in.vitalsLocation=Location::Off;Check(!s.Step().critical,"Off location suppresses alerts too");
        s.in.vitalsLocation=Location::Palm;s.in.snapshot.health=100;s.in.spell=true;s.in.snapshot.mana=1;s.in.snapshot.maxMana=100;
        Check(s.Step().critical,"explicit alert opt-in also covers low spell mana");
        s.in.criticalAlerts=false;Check(!s.Step().critical,"palm-only choice has no automatic low-mana popup");
    }
    {
        // Sweep rotations including head-up parallel to the watch normal.
        // Every rendered face must stay on -X with a unit, finite quaternion.
        Pose hand{{-.18f,1.35f,-.24f}},head{{0,1.7f,0}};
        for(int roll=-180;roll<=180;roll+=5)for(int pitch=-90;pitch<=90;pitch+=5) {
            hand.q={0,0,std::sin(roll*Pi/360),std::cos(roll*Pi/360)};
            head.q={std::sin(pitch*Pi/360),0,0,std::cos(pitch*Pi/360)};
            const auto p=WristPanel(hand,head);const auto q=p.q;
            Check(Valid(p)&&std::fabs(q.x*q.x+q.y*q.y+q.z*q.z+q.w*q.w-1)<1e-5f,
                "watch panel stays valid through head/wrist rotations");
            Check(math::Dot(math::Rotate(q,{0,0,1}),WristNormal(hand))>.99999f,
                "readability adjustment preserves back-of-wrist face");
            const auto palm=PalmPanel(hand,head);
            Check(Valid(palm)&&std::fabs(math::Dot(math::Rotate(palm.q,{0,0,1}),PalmNormal(hand))-1)<1e-5f,
                "palm surface remains valid through head/wrist rotations");
            for(bool palmFace:{false,true})for(float tilt:{-60.f,-30.f,0.f,30.f,60.f}) {
                const auto base=palmFace?palm:p;
                const auto panel=VitalsPanel(hand,head,palmFace,tilt);
                const auto offset=panel.p-base.p;
                const auto right=math::Rotate(panel.q,{1,0,0});
                const auto top=math::Rotate(math::Conjugate(base.q),math::Rotate(panel.q,{0,1,0}));
                Check(Valid(panel)&&math::Dot(offset,offset)<1e-10f&&
                    math::Dot(right,math::Rotate(base.q,{1,0,0}))>.99999f,"vitals tilt pivots around the panel center and horizontal axis");
                Check(std::fabs(top.x)<1e-5f&&std::fabs(top.y-std::cos(tilt*Pi/180))<1e-5f&&
                    std::fabs(top.z-std::sin(tilt*Pi/180))<1e-5f,"positive tilt brings the top toward the viewer on both wrist and palm");
            }
            for(float invalid:{NAN,INFINITY}) {
                const auto safe=VitalsPanel(hand,head,false,invalid);
                Check(Valid(safe)&&math::Dot(math::Rotate(safe.q,{0,0,1}),WristNormal(hand))>.99999f,
                    "invalid tilt retains the original hand face");
            }
            for(bool palmFace:{false,true})for(bool withVitals:{false,true}) {
                const auto base=palmFace?palm:p;
                const auto map=NavigationMapPanel(hand,head,palmFace,withVitals);
                const auto offset=math::Rotate(math::Conjugate(base.q),map.p-base.p);
                const float wanted=withVitals?((palmFace?PalmHeight:WristHeight)+WristMapSize)*.5f+.01f:0;
                Check(Valid(map)&&std::fabs(offset.x)<1e-5f&&std::fabs(offset.z)<1e-5f&&std::fabs(offset.y-wanted)<1e-5f,
                    "navigation uses chosen hand face and leaves space only for vitals on that face");
                const auto compass=NavigationCompassPanel(hand,head,palmFace,withVitals);
                const auto delta=math::Rotate(math::Conjugate(map.q),compass.p-map.p);
                Check(Valid(compass)&&std::fabs(delta.x)<1e-5f&&std::fabs(delta.z)<1e-5f&&
                    std::fabs(delta.y-(WristMapSize+WristCompassHeight)*.5f-.01f)<1e-5f,
                    "compass and map remain a single coplanar unit with a one-centimeter gap");
                const auto info=NavigationInfoPanel(hand,head,palmFace,withVitals);
                const auto infoDelta=math::Rotate(math::Conjugate(compass.q),info.p-compass.p);
                Check(Valid(info)&&std::fabs(infoDelta.x)<1e-5f&&std::fabs(infoDelta.z)<1e-5f&&
                    std::fabs(infoDelta.y-(WristCompassHeight+NavigationInfoHeight)*.5f-.006f)<1e-5f,
                    "area and act sit above the compass on the same wrist or palm face, clear of map and vitals");
            }
        }
    }
    {
        using framevr::vitals::Location;
        for(auto vitals:{Location::Wrist,Location::Palm,Location::Either,Location::Off})
        for(auto navigation:{Location::Wrist,Location::Palm,Location::Either,Location::Off}) {
            Sim s;s.in.vitalsLocation=vitals;s.in.navigationLocation=navigation;
            s.in.hand[1].p={-.18f,1.35f,-.24f};s.in.hand[1].q={0,0,-.70710678f,.70710678f};s.Step(20);
            Check(s.out.vitals==framevr::vitals::Wrist(vitals)&&NavigationWanted(s.in,s.out,s.in.at)==framevr::vitals::Wrist(navigation),
                "wrist vitals and navigation follow independent location choices");
            s.in.hand[1].q={0,0,.70710678f,.70710678f};
            Check(!s.Step(10).navigation,"brief palm turn cannot flash navigation");s.Step(5);
            Check(s.out.vitals==framevr::vitals::Palm(vitals)&&NavigationWanted(s.in,s.out,s.in.at)==framevr::vitals::Palm(navigation),
                "palm vitals and combined navigation follow independent choices");
            s.in.tracked[0]=false;s.Step(20);
            Check(NavigationWanted(s.in,s.out,s.in.at)==framevr::vitals::Palm(navigation),"resting right hand does not hide palm navigation");
            s.in.leftTrigger=1;s.Step();Check(!NavigationWanted(s.in,s.out,s.in.at),"casting hand cannot reveal palm navigation");
            s.in.leftTrigger=0;s.in.leftCasting=true;s.Step(20);Check(!NavigationWanted(s.in,s.out,s.in.at),"face-button spell casting hides palm navigation");
            s.in.leftCasting=false;s.in.grip[1]=1;s.Step(20);Check(!NavigationWanted(s.in,s.out,s.in.at),"grip actions hide palm navigation");
            s.in.grip[1]=0;s.Step(20);s.in.tracked[1]=false;s.Step();Check(!MapWanted(s.in,s.out,s.in.at),"lost left tracking hides navigation");
        }
    }
    for(int i=0;i<8;++i){float a=i*Pi/4+WheelPhase;Check(WheelCell(.5f+std::sin(a)*.28f,.45f-std::cos(a)*.28f)==i,"wedge centers agree");}
    Check(WheelCell(.5f,.45f)==8&&WheelCell(.18f,.93f)==9,"weapon center and the SPELLS tab");
    {   // No EQUIPMENT page (owner, 2026-11-24): the first tab reads SPELLS on every page and is lit on the spells page, as MAP
        // and DEV are on theirs; the editors keep BACK / DONE and PREVIOUS / NEXT / BACK.
        for(auto page:{MenuPage::Spells,MenuPage::Map,MenuPage::Developer,MenuPage::Glyphs,MenuPage::Motions})
            for(bool hand:{false,true})Check(std::string(FooterLabel(FooterCell(0,page),0,hand))=="SPELLS","the first tab is SPELLS on every page");
        Check(std::string(FooterLabel(11,0,true))=="INVENTORY"&&std::string(FooterLabel(11,0,false))=="EDIT SKILLS"&&std::string(FooterLabel(12,0,true))=="MAP"&&
              std::string(FooterLabel(10,0,true))=="VR SETTINGS"&&std::string(FooterLabel(217,0,true))=="CHAT"&&std::string(FooterLabel(13,0,true))=="DEV","the other tabs' labels");
        Check(std::string(FooterLabel(9,1,true))=="BACK"&&std::string(FooterLabel(10,1,true)).empty()&&std::string(FooterLabel(11,1,true))=="DONE"&&
              std::string(FooterLabel(9,2,true))=="PREVIOUS"&&std::string(FooterLabel(10,3,true))=="NEXT"&&std::string(FooterLabel(11,2,true))=="BACK","the editors' footers");
        for(int i=0;i<FooterCount(MenuPage::Spells,true);++i)Check(std::string(FooterLabel(FooterCell(i,MenuPage::Spells),0,true))!="EQUIPMENT","no EQUIPMENT tab");
        Check(FooterCurrent(9,MenuPage::Spells)&&FooterCurrent(12,MenuPage::Map)&&FooterCurrent(13,MenuPage::Developer)&&
              !FooterCurrent(9,MenuPage::Map)&&!FooterCurrent(9,MenuPage::Glyphs)&&!FooterCurrent(9,MenuPage::EditSlots)&&!FooterCurrent(12,MenuPage::Spells),
              "the page shown lights its own tab only");
        for(int i=0;i<8;++i){const float a=i*Pi/4+WheelPhase;
            Check(WheelCell(.5f+std::sin(a)*.28f,.45f-std::cos(a)*.28f,-1,MenuPage::Spells)==i,"the combined wheel's eight wedges, Journal's old one too");}
    }
    // CHAT (#598's wrist chat) only in a multiplayer game (owner, 2026-11-24), DEV only in developer mode: the row closes up,
    // 4 tabs, 5 with either, 6 with both; the editors keep 3.
    for(bool developer:{false,true})for(bool chat:{false,true}) {
        const int tabs=FooterCount(MenuPage::Spells,developer,chat);
        Check(tabs==4+int(developer)+int(chat),"4 tabs, 5 with CHAT or DEV, 6 with both");
        for(auto page:{MenuPage::EditSlots,MenuPage::EditSkills,MenuPage::EditItems})Check(FooterCount(page,developer,chat)==3,"the editors keep 3 tabs");
        bool hasChat=false,hasDev=false;
        for(int i=0;i<tabs;++i) {
            const auto b=FooterBounds(i,MenuPage::Spells,developer,chat);const int cell=FooterCell(i,MenuPage::Spells,chat);
            Check(WheelCell((b.left+b.right)/2,.93f,-1,MenuPage::Spells,-1,developer,0,false,false,14,chat)==cell,"every tab hits its painted bounds");
            Check(!i||b.left>FooterBounds(i-1,MenuPage::Spells,developer,chat).right,"the tabs in order, a gap between");
            hasChat=hasChat||cell==217;hasDev=hasDev||cell==13;
        }
        Check(hasChat==chat&&hasDev==developer,"CHAT only in a multiplayer game, DEV only in developer mode");
        Check(std::fabs(FooterBounds(0,MenuPage::Spells,developer,chat).left-.03f)<1e-5f&&std::fabs(FooterBounds(tabs-1,MenuPage::Spells,developer,chat).right-.97f)<1e-5f,
              "the tabs fill the row: no hole where CHAT or DEV is not");
        Check(FooterCell(0,MenuPage::Spells,chat)==9&&FooterCell(1,MenuPage::Spells,chat)==12&&FooterCell(2,MenuPage::Spells,chat)==10&&FooterCell(3,MenuPage::Spells,chat)==11,
              "SPELLS, MAP, VR SETTINGS, INVENTORY keep their places and cells");
    }
    Check(FooterCell(4,MenuPage::Spells,true)==217&&FooterCell(5,MenuPage::Spells,true)==13&&FooterCell(4,MenuPage::Spells,false)==13,
          "CHAT and DEV keep their own action IDs; without CHAT, DEV moves up a place");
    {
        const auto b=FooterBounds(4,MenuPage::Spells,false,true);const float u=(b.left+b.right)/2;
        Check(WheelCell(u,.93f,-1,MenuPage::Spells,0,false,0,false,false,14,true)==217&&WheelCell(u,.93f,-1,MenuPage::Spells,0,false,0,false,false,14,false)!=217,
              "the CHAT tab is there only while the game is a multiplayer one");
        for(float x=.03f;x<.97f;x+=.005f)Check(WheelCell(x,.93f,-1,MenuPage::Spells,0,true,0,false,false,14,false)!=217,"no CHAT hit anywhere on a single-player footer");
    }
    {   // the engine: CHAT opens the chat in a multiplayer game only, and a change repaints the footer
        Sim s;s.in.wheel=true;s.in.snapshot.multiplayer=true;s.Step();s.in.hover=217;s.in.trigger=1;
        Check(s.Step().chat&&s.out.wheel&&s.out.request.action==Action::None,"a multiplayer game: CHAT opens the chat, the wheel stays open");
        Sim offline;offline.in.wheel=true;offline.Step();offline.in.hover=217;offline.in.trigger=1;
        Check(!offline.Step().chat&&offline.out.wheel&&offline.out.request.action==Action::None,"single-player or offline: even a stale CHAT hit opens nothing");
        auto c=Context(s.in.snapshot,s.out,true);s.in.snapshot.multiplayer=false;
        Check(c!=Context(s.in.snapshot,s.out,true),"leaving or joining a multiplayer game repaints the footer");
    }
    Check(WheelCell(.5f,.57f)==-1,"dead zone cannot select");
    Check(WheelCell(FooterBounds(0,MenuPage::Spells).right+.005f,.94f)==-1&&WheelCell(.5f,.99f)==-1,"footer gap and outside frame cannot select");
    for(auto page:{MenuPage::EditSlots,MenuPage::EditSkills})
        Check(WheelCell(.18f,.93f,-1,page)==9&&WheelCell(.5f,.93f,-1,page)==10&&WheelCell(.82f,.93f,-1,page)==11,
            "editor keeps three original footer controls");
    for(int i=0;i<8;++i) {
        const float a=i*Pi/4+WheelPhase;
        Check(WheelCell(.5f+std::sin(a)*.28f,.45f-std::cos(a)*.28f,i,MenuPage::Map)==-1,
            "map cannot hit hidden spell wedges even with previous hover");
    }
    Check(WheelCell(.5f,.45f,-1,MenuPage::Map)==-1&&WheelCell(.38f,.93f,-1,MenuPage::Map)==12,
        "map body is passive while footer remains interactive");
    {
        Sim s;auto click=[&](int hit){s.in.trigger=0;s.Step();s.in.hover=hit;s.in.trigger=1;return s.Step();};
        s.in.hand[1].p={-.18f,1.35f,-.24f};s.in.hand[1].q={0,0,-.70710678f,.70710678f};
        s.Step();Check(s.out.wrist&&NavigationWanted(s.in,s.out,s.in.at)&&MapWanted(s.in,s.out,s.in.at),"wrist minimap is on by default");
        Check(NavigationWanted(s.in,s.out,s.in.at),"compass shares wrist reveal");
        Check(!NavigationWanted(s.in,s.out,s.in.at+651),"stale character cannot show compass");
        auto gated=s.in;gated.tracked[1]=false;Check(!NavigationWanted(gated,s.out,s.in.at),"left tracking loss hides compass");
        gated=s.in;gated.active=false;Check(!NavigationWanted(gated,s.out,s.in.at),"inactive gameplay hides compass");
        gated=s.in;++gated.session;Check(!NavigationWanted(gated,s.out,s.in.at),"another character cannot reuse compass");
        auto hidden=s.out;hidden.navigation=false;hidden.critical=true;Check(!NavigationWanted(s.in,hidden,s.in.at),"low-health alert alone cannot summon compass");
        hidden=s.out;hidden.settings=true;Check(!NavigationWanted(s.in,hidden,s.in.at),"settings hides compass");
        s.in.navigationLocation=framevr::vitals::Location::Off;s.Step();
        Check(!NavigationWanted(s.in,s.out,s.in.at),"Off hides the combined map and compass");
        Check(s.out.wrist&&!MapWanted(s.in,s.out,s.in.at),"disabling wrist map retains watch vitals");
        s.in.wheel=true;click(12);
        Check(!NavigationWanted(s.in,s.out,s.in.at),"wheel hides wrist compass");
        Check(s.out.wheel&&s.out.map&&s.out.block&&s.out.select==-2&&s.out.request.action==Action::None&&
            MapWanted(s.in,s.out,s.in.at)&&s.e.Page()==MenuPage::Map,"map tab opens without changing selected spell or requesting a native action");
        const auto mapContext=Context(s.in.snapshot,s.out,true);auto spells=s.out;spells.map=false;
        Check(mapContext!=Context(s.in.snapshot,spells,true),"map page invalidates a previously painted spell page");
        Check(!MapWanted(s.in,s.out,s.in.at+651),"stale character snapshot cannot display map");
        for(int i=0;i<8;++i)Check(s.Step().map&&s.out.select==-2&&s.out.request.action==Action::None,"held map selection cannot cast");
        for(int cell:{0,4,8})Check(click(cell).map&&s.out.wheel&&s.out.select==-2&&s.out.request.action==Action::None,
            "even stale body hits cannot select a spell, potion or basic attack on map");
        Check(!click(9).map&&s.out.wheel&&s.out.select==-2&&s.e.Page()==MenuPage::Spells,
            "SPELLS returns from map without selecting a spell");
        Check(!click(9).map&&s.out.wheel&&s.out.select==-2&&s.out.request.action==Action::None&&s.e.Page()==MenuPage::Spells,
            "SPELLS on the spells page keeps it: no EQUIPMENT page, no request");
        click(12);Check(s.out.map,"map opens from the spells page");
        Check(click(11).editor==1&&!s.out.map&&s.out.wheel,"map can open original skill editor");
        click(11);click(12);Check(click(10).settings&&!s.out.wheel&&!MapWanted(s.in,s.out,s.in.at),"settings closes map demand");
    }
    {
        Sim s;s.in.hand[1].p={-.18f,1.35f,-.24f};s.in.hand[1].q={0,0,-.70710678f,.70710678f};s.Step();
        Check(MapWanted(s.in,s.out,s.in.at)&&!MenuMapWanted(s.in,s.out,s.in.at),"watch alone requests the native map capture");
        Check(!MapWanted(s.in,s.out,s.in.at+651),"wrist map rejects stale area snapshots");
        auto snapshot=s.in.snapshot;++s.in.snapshot.session;
        Check(!MapWanted(s.in,s.out,s.in.at),"wrist map rejects another character session");s.in.snapshot=snapshot;
        s.in.tracked[0]=false;s.Step();Check(MapWanted(s.in,s.out,s.in.at),"occluded right hand does not hide wrist minimap");
        s.in.tracked[1]=false;s.Step();Check(!MapWanted(s.in,s.out,s.in.at),"lost left wrist tracking hides minimap");
        s.in.tracked[0]=s.in.tracked[1]=true;s.Step(3);s.in.wheel=true;s.Step();
        Check(s.out.wheel&&!MapWanted(s.in,s.out,s.in.at),"spell wheel hides wrist map without requesting capture");
        s.in.hover=12;s.in.trigger=1;s.Step();
        Check(MenuMapWanted(s.in,s.out,s.in.at)&&!NavigationWanted(s.in,s.out,s.in.at),"wheel MAP tab owns the map while open");
        s.in.wheel=false;s.in.trigger=0;s.Step();Check(NavigationWanted(s.in,s.out,s.in.at),"closing wheel restores presented wrist map");
        s.in.navigationLocation=framevr::vitals::Location::Off;s.Step();Check(!MapWanted(s.in,s.out,s.in.at),"saved Off removes wrist capture demand");
        s.in.navigationLocation=framevr::vitals::Location::Wrist;s.Step();Check(MapWanted(s.in,s.out,s.in.at),"saved On restores wrist capture demand");
        s.in.active=false;s.Step();Check(!MapWanted(s.in,s.out,s.in.at),"native menus and settings suppress wrist map");
        s.in.active=true;s.in.hand[1].q={0,0,0,1};s.Step();s.out.critical=true;
        Check(!MapWanted(s.in,s.out,s.in.at),"critical vitals cue alone does not display a floating minimap");
    }
    for(int interruption=0;interruption<6;++interruption) {
        Sim s;s.in.wheel=true;s.in.hover=12;s.in.trigger=1;Check(s.Step().map,"map opened before interruption");
        switch(interruption) {
            case 0:s.in.wheel=false;break;
            case 1:s.in.cancel=true;break;
            case 2:s.in.tracked[0]=false;break;
            case 3:s.in.active=false;break;
            case 4:++s.in.session;break;
            case 5:++s.in.epoch;break;
        }
        s.Step();Check(!s.out.map&&!MapWanted(s.in,s.out,s.in.at)&&s.out.block&&s.out.select==-2&&s.out.request.action==Action::None,
            "closing, cancellation, tracking loss, native menu, session change and recenter cancel map and block held trigger");
        s.in.wheel=false;s.in.cancel=false;s.in.active=true;s.in.tracked[0]=true;s.in.trigger=0;s.Step(3);
        // Menus remember the last page: the engine's cancel (unused by the game since the per-hand wheels) and a
        // new game start over on Spells; a plain close, tracking loss, a native menu or a recenter keep the map
        // for the next open (the map itself is still canceled above).
        const bool startsOver=interruption==1||interruption==4;
        s.in.wheel=true;s.Step();
        Check(s.out.wheel&&s.out.map==!startsOver&&s.e.Page()==(startsOver?MenuPage::Spells:MenuPage::Map),
              "reopening after the engine's cancel or a new game starts on spells; after any other interruption, on the map it was left on");
    }
    // Menus remember (2026-10-26): the transport sends wheelHand -1 while a wheel is closed, so every
    // close here does too. reopen(s,hand) closes, then opens that hand's wheel.
    auto press=[](Sim& s,int cell){s.in.hover=cell;s.in.trigger=1;s.Step();s.in.trigger=0;s.in.hover=-1;s.Step();};
    auto reopen=[](Sim& s,int hand){s.in.wheel=false;s.in.wheelHand=-1;s.in.trigger=0;s.Step(3);s.in.wheelHand=hand;s.in.wheel=true;s.in.hover=-1;s.Step();};
    auto join=[](Sim& s,uint64_t session){s.in.wheel=false;s.in.wheelHand=-1;s.in.session=s.in.snapshot.session=session;s.Step(3);};
    {   // each hand's page across a plain close (hand -1 while closed); never an editor
        Sim s;s.in.wheelHand=1;s.in.wheel=true;s.Step();press(s,12);Check(s.e.Page()==MenuPage::Map,"map open");
        reopen(s,1);Check(s.out.wheel&&s.out.map&&s.e.Page()==MenuPage::Map&&s.out.select==-2&&s.out.request.action==Action::None,
                          "a plain close (hand -1 while closed) keeps Map; reopening on it selects nothing");
        press(s,9);reopen(s,1);Check(s.e.Page()==MenuPage::Spells,"SPELLS from the map, then closed: Spells");
        press(s,9);reopen(s,1);Check(s.e.Page()==MenuPage::Spells,"SPELLS on the spells page, then closed: still Spells (no EQUIPMENT page)");
        press(s,GlyphsCell);reopen(s,1);Check(s.e.Page()==MenuPage::Glyphs,"Glyphs kept");
        press(s,12);reopen(s,0);Check(!s.out.map&&s.e.Page()==MenuPage::Spells,"the other hand shows its own page (Spells, never opened)");
        press(s,GlyphsCell);reopen(s,1);Check(s.out.map&&s.e.Page()==MenuPage::Map,"back on the first hand: its own Map");
        reopen(s,0);Check(s.e.Page()==MenuPage::Glyphs,"and the other hand its own Glyphs");
    }
    {   // a direct switch: the other stick clicked while a wheel is open (no closed frame between)
        Sim s;s.in.wheelHand=0;s.in.wheel=true;s.Step();press(s,12);Check(s.e.Page()==MenuPage::Map,"right wheel on Map");
        s.in.wheelHand=1;s.Step();Check(s.out.wheel&&s.e.Page()==MenuPage::Spells,"switched straight to the left wheel: its own Spells");
        s.in.wheelHand=0;s.Step();Check(s.out.wheel&&s.out.map&&s.e.Page()==MenuPage::Map,"switched straight back: the right wheel's Map");
    }
    {   // the combined wheel (wheelHand -1 while open, tests only): an editor is never reopened
        Sim s;s.in.wheel=true;s.Step();press(s,11);Check(s.e.Page()==MenuPage::EditSlots,"the skill editor open");
        reopen(s,-1);Check(s.e.Page()!=MenuPage::EditSlots&&s.out.editor==0,"an editor is never reopened");
    }
    {   // only a new game (a new non-zero session) starts the menus over; a 0 or a blip back does not
        Sim s;s.in.wheelHand=1;s.in.wheel=true;s.Step();press(s,12);
        join(s,0);reopen(s,1);Check(s.out.map,"character select (session 0) keeps the map");
        join(s,0);join(s,10);reopen(s,1);Check(s.out.map,"a loading blip (0, then the same session) keeps the map");
        reopen(s,0);press(s,GlyphsCell);
        join(s,0);join(s,11);reopen(s,1);Check(!s.out.map&&s.e.Page()==MenuPage::Spells,"a new game: the map is not kept");
        reopen(s,0);Check(s.e.Page()==MenuPage::Spells,"a new game: the other hand starts over too");
    }
    {   // each hand keeps its own Developer page
        Sim s;s.in.snapshot.developer=true;s.in.snapshot.devClass=3;s.in.wheelHand=1;s.in.wheel=true;s.Step(3);
        press(s,13);press(s,DeveloperPageCell(1));Check(s.out.devPage==1,"DEV on page 2");
        reopen(s,0);Check(!s.out.developer,"the other hand's wheel opens on its own Spells");
        press(s,13);Check(s.out.developer&&s.out.devPage==0,"and its DEV starts on page 1");
        reopen(s,1);Check(s.out.developer&&s.out.devPage==1,"the first hand: DEV page 2 again");
    }
    {   // the skill editor reopens on the tree picked in this game (all on page 1); an empty tree falls back to All
        Sim s;s.in.snapshot.bindingsEditable=true;s.in.snapshot.bindingBank=0;s.in.snapshot.skillClass=1;s.in.snapshot.skillCount=10;
        for(int i=0;i<8;++i)s.in.snapshot.skills[i].known=true;
        for(int i=0;i<10;++i){auto& skill=s.in.snapshot.catalog[i];skill.id=36+i;skill.available=skill.known=true;}   // Sorceress 36-45: Cold at 39, 40, 44, 45
        const int cold[4]={3,4,8,9};
        s.in.wheelHand=1;s.in.wheel=true;s.Step();
        press(s,0);Check(s.out.editor==2&&s.out.editCategory==framevr::skillcategories::All,"first open: All");
        s.in.hover=SkillCategoryCell(3);s.in.trigger=1;s.Step();
        Check(s.out.treePicked&&s.out.editCategory==3&&s.out.wheelHand==1,"a tree click reports the pick (for its log line), with its hand");
        s.Step();Check(!s.out.treePicked,"the pick is reported once, not while the trigger is held");
        s.in.trigger=0;s.in.hover=-1;s.Step();Check(s.out.editCategory==3&&s.out.editCount==4&&!s.out.treePicked,"Cold picked");
        reopen(s,1);Check(s.out.editor==0,"a close closes the editor");
        press(s,0);Check(s.out.editor==2&&s.out.editCategory==3&&s.out.editPage==0&&s.out.editCount==4,"reopened: Cold kept, page 1");
        Check(s.e.TreeFilter()==3,"the open line can name it");
        reopen(s,0);press(s,0);Check(s.out.editCategory==framevr::skillcategories::All,"the other hand keeps its own filter (All)");
        reopen(s,1);for(int i:cold)s.in.snapshot.catalog[i].id=36;   // no Cold skills now
        press(s,0);Check(s.out.editor==2&&s.out.editCategory==framevr::skillcategories::All,"an empty tree falls back to All");
        for(int i:cold)s.in.snapshot.catalog[i].id=36+i;
        reopen(s,1);press(s,0);Check(s.out.editCategory==3,"the kept tree comes back when it has skills again");
        reopen(s,1);s.in.snapshot.skillClass=4;press(s,0);Check(s.out.editCategory==framevr::skillcategories::All,"another class: All (safety check)");
        s.in.snapshot.skillClass=1;join(s,12);reopen(s,1);press(s,0);Check(s.out.editCategory==framevr::skillcategories::All,"a new game: All");
    }
    for(int i=0;i<8;++i){float a=i*Pi/4+.012f;
        Check(WheelCell(.5f+std::sin(a)*.28f,.45f-std::cos(a)*.28f,(i+7)%8)==(i+7)%8,"segment boundary has selection hysteresis");}
    Check(PotionType(Code('h','p','2'))==Potion::Health&&PotionType(Code('m','p','4'))==Potion::Mana,"potion categories");
    {
        Sim s;s.in.snapshot.belt[1]=s.in.snapshot.belt[0];s.in.snapshot.belt[1].items[0].handle=99;
        s.in.hand[0].p=s.out.belt[1].p+Vec{-.01f,0,0};s.in.grip[0]=1;
        Check(s.Step().bottle==1&&s.out.bottleItem.handle==99,"overlapping reach spheres grab the closest visible bottle");
    }
    {
        Sim s;s.in.wheel=true;s.in.hover=10;s.in.trigger=1;
        Check(s.Step().settings&&s.out.block&&!s.out.wheel&&s.out.request.action==Action::None,"settings takes ownership without a native command");
        Check(!s.Step(4).settings&&!s.out.wheel&&s.out.block,"held settings selection cannot repeat or cast");
        s.in.active=false;s.Step();s.in.active=true;
        Check(!s.Step().settings&&s.out.block,"return from settings requires trigger release");
    }
    {
        Sim s;s.in.wheel=true;s.in.hover=3;s.in.trigger=1;
        Check(s.Step().select==3&&s.out.block&&!s.out.wheel,"select closes wheel and consumes trigger");
        Check(s.Step(4).select==-2&&!s.out.wheel&&s.out.block,"held Y cannot reopen or cast");
        s.in.trigger=0;Check(!s.Step().block,"trigger release rearms casting");
        s.in.wheel=false;s.Step();s.in.wheel=true;Check(s.Step().wheel,"Y release permits new wheel");
    }
    {
        // No EQUIPMENT page (2026-11-24): SPELLS on the spells page opens nothing, and a wedge after it is its skill,
        // never a weapon set (the shoulder swaps those), a stow or a potion.
        Sim s;s.in.wheel=true;s.in.hover=9;s.in.trigger=1;s.Step();
        Check(s.out.wheel&&Page(s.out)==MenuPage::Spells&&s.out.request.action==Action::None&&s.out.select==-2,"SPELLS on the spells page: no page, no request");
        for(int wedge:{1,3,4,7}) {
            Sim w;w.in.wheel=true;w.Step();w.in.hover=9;w.in.trigger=1;w.Step();w.in.trigger=0;w.Step();
            w.in.hover=wedge;w.in.trigger=1;w.Step();
            Check(w.out.select==wedge&&w.out.request.action==Action::None&&w.out.bottle<0,"a wedge selects its skill: no weapon set, stow or potion");
        }
    }
    // Optional trigger drinking uses the holding hand and the exact grabbed item.
    for(int hand=0;hand<2;++hand)for(bool enabled:{false,true}) {
        Sim s;s.in.clickToDrink=enabled;s.in.hand[hand].p=s.out.belt[0].p;s.Step();s.in.grip[hand]=1;
        Check(s.Step().bottle==0,"either hand grabs flask without consuming");
        s.in.bottleTrigger[1-hand]=1;
        Check(s.Step().request.action==Action::None,"other hand trigger cannot drink flask");
        s.in.bottleTrigger[hand]=1;auto o=s.Step();
        Check((o.request.action==Action::Potion)==enabled,"trigger drinking is opt-in");
        if(enabled) {
            const auto r=o.request;
            Check(r.item.handle==42&&r.index==0&&r.revision==4&&o.block&&!o.bottleEmpty,"click requests exact potion and waits for confirmation");
            s.in.reply={r.sequence,10,Result::Applied};s.Step();
            Check(s.out.bottleEmpty&&s.out.feedbackHand==hand,"confirmed click empties flask with feedback on holding hand");
            for(int i=0;i<30;++i)Check(s.Step().request.action==Action::None,"held trigger drinks once per grab");
            s.in.bottleTrigger[hand]=0;s.Step();s.in.bottleTrigger[hand]=1;
            Check(s.Step().request.action==Action::None,"second click cannot drink empty flask");
            s.in.grip[hand]=0;s.Step();s.Step();
            Check(s.out.block,"held drinking trigger stays blocked after dropping flask");
            s.in.bottleTrigger[0]=s.in.bottleTrigger[1]=0;s.Step();
            Check(!s.out.block,"release rearms combat after click drinking");
        }
    }
    for(int hand=0;hand<2;++hand) {
        Sim s;s.in.clickToDrink=true;s.in.bottleTrigger[hand]=1;s.Step();
        s.in.hand[hand].p=s.out.belt[0].p;s.Step();s.in.grip[hand]=1;s.Step();
        Check(s.Step(4).request.action==Action::None,"trigger held before grabbing cannot drink");
        s.in.bottleTrigger[hand]=0;s.Step();s.in.bottleTrigger[hand]=1;
        const auto r=s.Step().request;Check(r.action==Action::Potion,"fresh click after grab can drink");
        s.in.reply={r.sequence,10,Result::Refused};s.Step();
        s.in.bottleTrigger[hand]=0;s.Step();s.in.bottleTrigger[hand]=1;
        Check(s.Step().request.action==Action::None&&!s.out.bottleEmpty,"refused click never retries within the grab");
    }
    for(int change=0;change<4;++change) {
        Sim s;s.in.clickToDrink=true;s.in.hand[0].p=s.out.belt[0].p;s.Step();s.in.grip[0]=1;s.Step();
        if(change==0)++s.in.snapshot.belt[0].revision;
        if(change==1)s.in.snapshot.belt[0].items[0].handle++;
        if(change==2)s.in.tracked[0]=false;
        if(change==3)++s.in.session;
        s.in.bottleTrigger[0]=1;
        Check(s.Step().request.action==Action::None,"changed item/session or lost tracking cancels click drinking");
    }
    for(bool enabled:{false,true}) {
        Sim s;s.in.clickToDrink=enabled;s.in.hand[0].p=s.out.belt[0].p;s.Step();s.in.grip[0]=1;
        Check(s.Step().bottle==0&&s.out.request.action==Action::None,"physical bottle grab is non-consuming");
        s.in.hand[0].q=math::Multiply({0,0,-.70710678f,.70710678f},{.70710678f,0,0,.70710678f});
        // Neck touches the mouth with the right hand outside the face.
        s.in.hand[0].p={-.115f,1.6f,-.08f};
        int requests=0;Request request;
        for(int i=0;i<30;++i){auto o=s.Step();if(o.request.action==Action::Potion){++requests;request=o.request;}Check(o.block,"sip owns combat input");}
        Check(requests==1&&request.item.handle==42,"one drink of exact grabbed item");
        s.in.snapshot.belt[0].items[0]={43,2,Code('m','p','1')};s.in.snapshot.belt[0].items[1]={};++s.in.snapshot.belt[0].revision;
        s.in.reply={request.sequence,10,Result::Applied};
        Check(s.Step().bottleItem==request.item&&s.out.bottleEmpty,"confirmed consumption keeps grabbed identity across mixed-column refill");
        s.in.trigger=1;s.in.grip[0]=0;Check(s.Step().block,"held trigger after bottle drop stays blocked");
        auto snap=s.in.snapshot;snap.belt[0].items[0]={43,2,Code('m','p','1')};snap.belt[0].items[1]={};
        Check(PotionGone(snap,request),"authoritative removal can acknowledge native use");
        Check(!s.out.discard.active,"without a known world floor an emptied bottle vanishes as before");
    }
    {
        // An emptied bottle let go of falls into the world with the hand's motion.
        auto drink=[](Sim& s) {
            s.in.floorKnown=true;s.in.floor=.05f;
            s.in.stage={true,{0,1.7f,0},{100.f,3.f,-50.f},math::Yaw(.5f)};
            s.in.hand[0].p=s.out.belt[0].p;s.Step();s.in.grip[0]=1;s.Step();
            s.in.hand[0].q=math::Multiply({0,0,-.70710678f,.70710678f},{.70710678f,0,0,.70710678f});
            s.in.hand[0].p={-.115f,1.6f,-.08f};
            Request request;for(int i=0;i<30;++i){auto o=s.Step();if(o.request.action==Action::Potion)request=o.request;}
            Check(request.action==Action::Potion,"sip before letting go");
            s.in.snapshot.belt[0].items[0]={43,2,Code('m','p','1')};s.in.snapshot.belt[0].items[1]={};++s.in.snapshot.belt[0].revision;
            s.in.reply={request.sequence,10,Result::Applied};
            Check(s.Step().bottleEmpty&&!s.out.discard.active,"an emptied bottle stays in the hand while gripped");
        };
        Sim s;drink(s);
        // 2 m/s along room +x, turning 2 rad/s about room +y, still moving as the grip opens.
        auto swing=[](Sim& t){t.in.hand[0].p=t.in.hand[0].p+Vec{.04f,0,0};t.in.hand[0].q=math::Multiply(math::Yaw(.04f),t.in.hand[0].q);};
        for(int i=0;i<8;++i){swing(s);s.Step();}
        swing(s);s.in.grip[0]=0;const auto hand=s.in.hand[0];const auto o=s.Step();
        Check(o.discard.active&&o.discard.code==Code('h','p','1')&&o.bottle<0&&o.request.action==Action::None,
            "letting go of an emptied bottle discards it into the world, without a native request");
        const auto start=s.in.stage.World(framevr::potions::Center(hand.p,hand.q));
        Check(distance(o.discard.p,start)<1e-4f,"it starts where it was held, in world metres");
        const auto q=math::Multiply(s.in.stage.base,framevr::potions::HeldRotation(hand.q));
        Check(std::fabs(std::fabs(q.x*o.discard.q.x+q.y*o.discard.q.y+q.z*o.discard.q.z+q.w*o.discard.q.w)-1)<1e-4f,"with the held model's world orientation");
        Check(distance(o.discard.v,math::Rotate(s.in.stage.base,{2,0,0}))<.01f,"keeping the hand's speed, turned into the world");
        Check(distance(o.discard.w,math::Rotate(s.in.stage.base,{0,2,0}))<.05f,"and the hand's spin");
        Check(std::fabs(o.discard.floor-(3.f+.05f-1.7f))<1e-4f,"above the world floor under the player");
        Check(!s.Step().discard.active,"the discard is reported once");
        Sim still;drink(still);still.in.grip[0]=0;
        Check(still.Step().discard.active&&distance(still.out.discard.v,{})<.01f&&distance(still.out.discard.w,{})<.01f,
            "a still hand just lets it fall");
        Sim run;drink(run);run.in.carry={0,0,-3};run.in.grip[0]=0;
        Check(run.Step().discard.active&&distance(run.out.discard.v,{0,0,-3})<.01f,"let go of while running, it keeps the run's speed");
        Sim frameless;drink(frameless);frameless.in.stage.known=false;frameless.in.grip[0]=0;
        Check(!frameless.Step().discard.active,"no discard without the room-to-world frame");
        Sim full;full.in.floorKnown=true;full.in.hand[0].p=full.out.belt[0].p;full.Step();full.in.grip[0]=1;full.Step();
        full.in.grip[0]=0;Check(!full.Step().discard.active,"a full bottle let go of returns to the belt, never discarded");
        // Spin follows the shorter way round, in the poses' frame.
        Check(distance(Spin({0,0,0,1},math::Yaw(.1f),.05f),{0,2,0})<1e-3f,"turn rate from two poses");
        const auto flipped=math::Yaw(-.1f);
        Check(distance(Spin({0,0,0,1},{-flipped.x,-flipped.y,-flipped.z,-flipped.w},.05f),{0,-2,0})<1e-3f,"either quaternion sign");
        Check(distance(Spin({0,0,0,1},{0,0,0,1},.05f),{})<1e-6f&&distance(Spin({0,0,0,1},math::Yaw(1),0),{})<1e-6f,"no turn, or no time");
    }
    {
        Sim s;auto scene=framevr::potions::MakeScene(s.in,s.out);
        Check(scene.count==1&&scene.items[0].code==Code('h','p','1'),"3D belt shows the next exact native potion, no bottles in empty columns");
        s.in.hand[0].p=s.out.belt[0].p;s.in.hand[0].q={.70710678f,0,0,.70710678f};s.in.grip[0]=1;s.Step();
        scene=framevr::potions::MakeScene(s.in,s.out);
        Check(scene.count==1&&scene.items[0].pose.p.y>s.in.hand[0].p.y,"grab moves one bottle into the right grip, without a duplicate on the belt");
        Check(!scene.items[0].empty&&s.out.request.action==Action::None,"grabbing does not consume");
        // Hand at mouth is insufficient if the actual bottle opening misses.
        s.in.hand[0].p={-.10f,1.6f,-.08f};
        s.in.hand[0].q=math::Multiply({0,0,.70710678f,.70710678f},{.70710678f,0,0,.70710678f});
        for(int i=0;i<20;++i)Check(s.Step().request.action==Action::None,"neck, not controller center, must reach the mouth");
        s.in.hand[0].p={.115f,1.6f,-.08f};s.Step(6);
        s.in.hand[0].p.z-=.24f;s.Step();s.in.hand[0].p.z+=.24f;
        for(int i=0;i<10;++i)Check(s.Step().request.action==Action::None,"leaving mouth resets sip dwell");
        const auto before=s.in.snapshot;
        Request request;for(int i=0;i<5;++i){s.Step();if(s.out.request.action!=Action::None)request=s.out.request;}
        Check(request.action==Action::Potion,"sustained bottle-neck contact requests a native drink");
        s.in.reply={request.sequence,s.in.session,Result::Refused};s.Step();
        Check(!s.out.bottleEmpty,"refused drink retains full bottle");
        for(int i=0;i<30;++i)Check(s.Step().request.action==Action::None,"refused drink never auto-retries");
        s.in.grip[0]=0;s.Step();scene=framevr::potions::MakeScene(s.in,s.out);
        Check(s.out.bottle<0&&scene.count==1&&s.in.snapshot.belt==before.belt,"release returns unconsumed bottle");
        s.in.active=false;s.Step();Check(framevr::potions::MakeScene(s.in,s.out).count==0,"menus hide physical bottles");
    }
    for(int hand=0;hand<2;++hand)for(float yaw:{0.f,1.2f}) {
        Sim s;s.in.head.q=math::Yaw(yaw);s.Step();
        const auto mouth=s.in.head.p+math::Rotate(s.in.head.q,{0,-.10f,-.08f});
        s.in.hand[hand].p=s.out.belt[0].p;
        s.in.hand[hand].q=math::Multiply(math::Yaw(yaw),{.70710678f,0,0,.70710678f});
        s.in.grip[hand]=1;s.Step();
        auto scene=framevr::potions::MakeScene(s.in,s.out);
        const auto up=math::Rotate(scene.items[0].pose.q,{0,1,0});
        Check(s.out.bottleHand==hand&&scene.count==1&&up.y>.99999f&&
            std::fabs(scene.items[0].pose.p.y-s.in.hand[hand].p.y-.025f)<1e-5f,
            "either grip holds the bottle upright after the local pitch correction, including when turned");
        s.in.hand[hand].p=mouth-Vec{0,.115f,0};
        for(int i=0;i<20;++i)Check(s.Step().request.action==Action::None,
            "upright corrected bottle cannot drink even with its opening at the mouth");
        s.in.hand[hand].q=math::Yaw(yaw);
        s.in.hand[hand].p=mouth+math::Rotate(math::Yaw(yaw),{0,0,.115f});
        scene=framevr::potions::MakeScene(s.in,s.out);
        const auto opening=scene.items[0].pose.p+math::Rotate(scene.items[0].pose.q,{0,.09f,0});
        const auto delta=opening-mouth;
        Check(math::Dot(delta,delta)<1e-10f,"tipped rendered opening reaches the mouth in either hand");
        int requests=0;
        for(int i=0;i<30;++i)requests+=s.Step().request.action==Action::Potion;
        Check(requests==1,"corrected rendered opening and drink detection agree for either hand");
    }
    {
        Sim s;s.in.hand[0].p=s.out.belt[0].p;s.Step();s.in.grip[0]=1;s.Step();
        ++s.in.snapshot.belt[0].revision;s.in.hand[0].p={0,1.6f,-.08f};s.in.hand[0].q={0,0,1,0};
        for(int i=0;i<30;++i)Check(s.Step().request.action==Action::None&&s.out.bottle<0,"refill/reorder cancels captured bottle");
    }
    {
        Sim s;Config legacy;legacy.holsters=true;s.e.Configure(legacy);s.Step(3);s.in.hand[0].p=s.out.holster[1].p;s.Step();s.in.grip[0]=1;
        Check(s.Step().block&&s.out.request.action==Action::None,"holster requires deliberate pull");
        s.in.hand[0].p.z-=.15f;
        Check(s.Step().request.action==Action::Equip&&s.out.request.index==2,"holster pulls exact set");
        for(int i=0;i<10;++i)Check(s.Step().request.action==Action::None,"held holster does not spam toggles");
    }
    {
        Sim s;s.in.hand[0].p=s.out.belt[0].p;s.Step();s.in.grip[0]=1;s.Step();s.in.active=false;s.Step();
        s.in.active=true;s.in.hand[0].p={0,1.6f,-.08f};s.in.hand[0].q={0,0,1,0};
        for(int i=0;i<30;++i)Check(s.Step().request.action==Action::None,"tracking/menu return cannot consume held object");
    }
    {
        Sim s;s.in.clickToDrink=true;s.in.hand[0].p=s.out.belt[0].p;s.Step();s.in.grip[0]=1;s.Step();s.in.bottleTrigger[0]=1;
        Check(s.Step().request.action==Action::Potion,"native time and pose time can have unrelated epochs");
        ++s.in.epoch;Check(s.Step().cancelPending,"recenter invalidates queued native transaction");
        for(int i=0;i<12;++i)Check(s.Step().request.action==Action::None,"held selection cannot replay after recenter");
    }
    {
        Sim s;s.in.snapshot.vitalsKnown=true;s.in.snapshot.health=12;s.in.snapshot.maxHealth=100;
        s.in.criticalAlerts=true;
        Check(s.Step().critical&&s.out.feedbackHand==1,"critical health cue requests left-hand feedback");
        Check(!s.Step(90).critical,"critical cue is brief, not permanent HUD");
        s.in.snapshot.health=90;Check(!s.Step().critical,"healthy state removes cue");
    }
    {
        Sim s;s.in.hand[0].p=s.out.belt[0].p;s.Step();s.in.grip[0]=1;s.Step();
        s.in.hand[0].p.x=std::numeric_limits<float>::quiet_NaN();
        Check(s.Step().cancelPending&&s.out.bottle<0,"non-finite pose discards a held bottle and pending native work");
        s.in.hand[0].p={0,1.6f,-.08f};s.in.hand[0].q={0,0,1,0};
        for(int i=0;i<30;++i)Check(s.Step().request.action==Action::None,"tracking recovery with grip held cannot drink");
    }
    {
        // Thrown bottle: grab, swing away from the belt, release mid-swing.
        auto toss=[](Sim& s,Vec velocity,int frames=5) {
            s.in.floorKnown=true;s.in.floor=0;
            s.in.hand[0].p=s.out.belt[0].p;s.in.grip[0]=1;s.Step();
            for(int i=0;i<frames;++i){s.in.hand[0].p=s.in.hand[0].p+velocity*.02f;s.Step();}
            s.in.grip[0]=0;return s.Step();
        };
        auto land=[](Sim& s,int& requests,Request& request) {
            // Up to the 2 s flight cap, then a few frames to prove there is no
            // repeat, well inside the engine's 1.5 s reply window.
            for(int i=0,after=-1;i<110&&after<10;++i){auto o=s.Step();if(o.request.action==Action::FeedMerc){++requests;request=o.request;}if(requests)++after;}
        };
        {
            Sim s;s.in.snapshot.belt[0].suggested=true;
            const auto o=toss(s,{0,1.f,-3.f});
            Check(o.flying,"inventory-suggested potion can be thrown for the mercenary");
            int requests=0;Request request;land(s,requests,request);
            Check(requests==1&&request.action==Action::FeedMerc&&request.inventoryPotion&&request.item.handle==42,
                "suggested potion landing preserves inventory source and exact item, once");
        }
        {
            Sim s;const auto belt=s.out.belt[0].p;const auto o=toss(s,{0,1.f,-3.f});
            Check(o.flying&&o.bottle<0&&o.flightItem.handle==42&&o.flightColumn==0&&o.request.action==Action::None,
                "a fast release launches the exact bottle without a native request");
            const auto scene=framevr::potions::MakeScene(s.in,o);
            Check(scene.count==1&&scene.items[0].code==Code('h','p','1')&&scene.items[0].pose.p.y>1.f,
                "the flying bottle replaces its belt column instead of duplicating it");
            int requests=0;Request request;land(s,requests,request);
            Check(requests==1&&request.item.handle==42&&request.index==0&&request.revision==4,
                "landing requests the hireling feed once for the exact thrown item");
            Check(std::fabs(request.point.y)<1e-3f&&request.point.z<belt.z-1.f,"landing point lies on the floor ahead");
            Check(!s.out.flying&&s.in.snapshot.belt[0].count==2,"landing never edits the belt locally");
            s.in.reply={request.sequence,s.in.session,Result::Refused};
            Check(s.Step().feedback==3&&s.out.feedbackHand==0,"a miss or refusal is felt by the throwing hand");
            Check(framevr::potions::MakeScene(s.in,s.out).count==1,"refused bottle reappears on the belt");
            s.in.hand[0].p=s.out.belt[0].p;s.in.grip[0]=1;
            Check(s.Step().bottle==0,"the belt can be used again after a miss");
        }
        {
            Sim s;toss(s,{0,1.f,-3.f});int requests=0;Request request;land(s,requests,request);
            s.in.reply={request.sequence,s.in.session,Result::Applied};
            Check(s.Step().feedback==2,"confirmed hireling feed is a success pulse");
        }
        {
            // In the physics world: the release is handed over, the flight
            // follows the body, and it lands where the body first touched.
            Sim s;s.in.physicsThrows=true;const auto o=toss(s,{0,1.f,-3.f});
            Check(o.toss.active&&o.toss.id&&o.toss.code==Code('h','p','1')&&o.flying&&o.flightId==o.toss.id&&o.request.action==Action::None,
                "a physics throw hands the release to the world and flies it");
            Check(distance(o.toss.v,{0,1.f,-3.f})<.05f&&std::fabs(o.toss.floor)<1e-4f,"with the hand's speed and the floor under the player");
            Check(!s.Step().toss.active,"the release is handed over once");
            const auto id=o.toss.id;
            s.in.tossed={id,false,{.3f,1.1f,-2.5f},{0,0,0,1}};
            Check(s.Step().flying&&distance(s.out.flight.p,{.3f,1.1f,-2.5f})<1e-4f&&s.out.request.action==Action::None,
                "while the body flies the bottle is drawn there, and nothing is requested");
            for(int i=0;i<100;++i)Check(s.Step().request.action==Action::None,"no landing while the body is still in the air, past the arc's own landing time");
            s.in.tossed={id,true,{.5f,.8f,-3.1f},{0,0,0,1}};
            const auto l=s.Step();
            Check(l.request.action==Action::FeedMerc&&distance(l.request.world,{.5f,.8f,-3.1f})<1e-4f&&!l.flying,
                "it lands where the body first touched something: one feed request there");
            Check(s.Step().request.action==Action::None,"one request per throw");
        }
        {
            // Thrown while running: the throw carries the player's own speed;
            // whether it is a throw at all still depends on the hand.
            Sim s;s.in.physicsThrows=true;s.in.carry={3,0,0};const auto o=toss(s,{0,1.f,-3.f});
            Check(o.toss.active&&distance(o.toss.v,{3,1.f,-3.f})<.05f,"a throw while running carries the run");
            Sim arc;arc.in.carry={0,0,-4};toss(arc,{0,1.f,-3.f});
            const auto a=arc.out.flight.p;arc.Step();const auto b=arc.out.flight.p;
            Check(std::fabs((b.z-a.z)/.02f-(-7.f))<.1f,"the arc carries it too");
            Sim slow;slow.in.carry={0,0,-6};const auto r=toss(slow,{0,.2f,-.6f},20);
            Check(!r.flying,"running alone never turns a slow release into a throw");
        }
        {
            // The world never takes it: the arc, as without physics.
            Sim s;s.in.physicsThrows=true;const auto o=toss(s,{0,1.f,-3.f});
            Check(o.toss.active,"handed over");
            int requests=0;Request request;land(s,requests,request);
            Check(requests==1&&std::fabs(request.point.y)<1e-3f,"no body within the pickup time: it lands on the arc");
        }
        {
            // A body that never touches anything lands where it is after the flight limit.
            Sim s;s.in.physicsThrows=true;const auto o=toss(s,{0,1.f,-3.f});
            s.in.tossed={o.toss.id,false,{1,2,-6},{0,0,0,1}};
            int requests=0;Request request;
            for(int i=0;i<200&&!requests;++i)if(s.Step().request.action==Action::FeedMerc){++requests;request=s.out.request;}
            Check(requests==1&&distance(request.world,{1,2,-6})<1e-4f,"after the flight limit it lands where the body is");
        }
        {
            // Another body's report never lands this one.
            Sim s;s.in.physicsThrows=true;const auto o=toss(s,{0,1.f,-3.f});
            s.in.tossed={o.toss.id+7,true,{0,0,0},{0,0,0,1}};
            Check(s.Step().request.action==Action::None,"a stale body's landing is ignored");
        }
        {
            Sim s;const auto o=toss(s,{0,.2f,-.6f},20);int requests=0;Request request;land(s,requests,request);
            Check(!o.flying&&requests==0,"a slow release still returns the bottle to the belt");
        }
        for(const auto code:{Code('m','p','1'),Code('v','p','s')}) {
            Sim s;s.in.snapshot.belt[0].items[0].code=code;
            const auto o=toss(s,{0,1.f,-3.f});int requests=0;Request request;land(s,requests,request);
            Check(!o.flying&&requests==0,"mana and stamina bottles are not thrown");
        }
        for(const auto code:{Code('r','v','l'),Code('y','p','s'),Code('w','m','s')}) {
            Sim s;s.in.snapshot.belt[0].items[0].code=code;
            const auto o=toss(s,{0,1.f,-3.f});int requests=0;Request request;land(s,requests,request);
            Check(o.flying&&requests==1&&request.item.code==code,"rejuvenation, antidote and thawing bottles can be thrown");
        }
        {
            Sim s;s.in.hand[0].p=s.out.belt[0].p;s.in.grip[0]=1;s.Step();
            for(int i=0;i<5;++i){s.in.hand[0].p=s.in.hand[0].p+Vec{0,1.f,-3.f}*.02f;s.Step();}
            s.in.grip[0]=0;Check(!s.Step().flying,"no throw without a known world floor");
        }
        {
            // A fast flick that ends back at the belt is a re-holster, not a throw.
            Sim s;s.in.floorKnown=true;s.in.floor=0;
            s.in.hand[0].p=s.out.belt[0].p;s.in.grip[0]=1;s.Step();
            s.in.hand[0].p=s.in.hand[0].p+Vec{0,0,-.1f};s.Step();
            s.in.hand[0].p=s.in.hand[0].p+Vec{0,0,.06f};s.Step();
            s.in.grip[0]=0;Check(!s.Step().flying,"a release beside its belt slot is never a throw");
        }
        {
            Sim s;toss(s,{0,1.f,-3.f});s.Step(5);
            auto& b=s.in.snapshot.belt[0];b.items[0]=b.items[1];b.items[1]={};b.count=1;++b.revision;
            int requests=0;Request request;land(s,requests,request);
            Check(requests==0,"a bottle used elsewhere mid-flight cannot be fed on landing");
        }
        {
            Sim s;toss(s,{0,1.f,-3.f});s.Step(5);s.in.cancel=true;
            const auto o=s.Step();s.in.cancel=false;
            int requests=0;Request request;land(s,requests,request);
            Check(!o.flying&&requests==0,"cancel discards a bottle in flight");
        }
        {
            Sim s;toss(s,{0,1.f,-3.f});s.in.hand[1].p=s.out.belt[0].p;s.in.grip[1]=1;
            Check(s.Step().bottle<0,"the belt cannot be grabbed while a bottle is in the air");
        }
        // Launch speed follows the real hand: horizontal flight speed measured
        // from two flying frames (gravity only changes the vertical part).
        auto launched=[](Sim& s){
            const auto a=s.out.flight.p;s.Step();const auto b=s.out.flight.p;
            return std::hypot(b.x-a.x,b.z-a.z)/.02f;
        };
        {
            // A hard throw that slows before the grip opens keeps its peak.
            Sim s;s.in.floorKnown=true;s.in.floor=0;
            s.in.hand[0].p=s.out.belt[0].p;s.in.grip[0]=1;s.Step();
            for(int i=0;i<4;++i){s.in.hand[0].p=s.in.hand[0].p+Vec{0,0,-6.f}*.02f;s.Step();}
            for(int i=0;i<2;++i){s.in.hand[0].p=s.in.hand[0].p+Vec{0,0,-1.f}*.02f;s.Step();}
            s.in.grip[0]=0;Check(s.Step().flying,"decelerating release still throws");
            Check(std::fabs(launched(s)-6.f)<.05f,"launch uses the peak hand speed, not the slowing last frame");
        }
        {
            Sim s;s.in.floorKnown=true;s.in.floor=0;
            s.in.hand[0].p=s.out.belt[0].p;s.in.grip[0]=1;s.Step();
            for(int i=0;i<3;++i){s.in.hand[0].p=s.in.hand[0].p+Vec{0,.4f,-16.f}*.02f;s.Step();}
            s.in.grip[0]=0;Check(s.Step().flying,"a very hard throw is not discarded");
            Check(std::fabs(launched(s)-16.f)<.1f,"hand speeds above the old 12 m/s limit are kept 1:1");
        }
        {
            Sim s;s.in.floorKnown=true;s.in.floor=0;
            s.in.hand[0].p=s.out.belt[0].p;s.in.grip[0]=1;s.Step();
            for(int i=0;i<3;++i){s.in.hand[0].p=s.in.hand[0].p+Vec{0,0,-24.f}*.02f;s.Step();}
            s.in.grip[0]=0;s.Step();
            Check(std::fabs(launched(s)-ThrowMaxSpeed)<.1f,"implausible hand speed is capped, keeping its direction");
        }
        {
            // Once released, the bottle is in the world: walking or turning
            // moves the room under it, never the bottle's world path.
            auto landing=[&](bool walk,bool turn){
                Sim s;toss(s,{0,1.f,-3.f});
                const auto before=s.out.flight.p;
                if(walk)s.in.stage.anchor=s.in.stage.anchor+Vec{1.5f,0,-2.f};
                if(turn)s.in.stage.base=math::Yaw(.8f);
                s.Step();
                int requests=0;Request request;land(s,requests,request);
                Check(requests==1,"moving player still lands one request");
                return std::pair{before,request};
            };
            const auto still=landing(false,false),walked=landing(true,false),turned=landing(true,true);
            for(const auto* moved:{&walked,&turned})
                Check(std::hypot(moved->second.world.x-still.second.world.x,moved->second.world.z-still.second.world.z)<1e-4f&&
                      std::fabs(moved->second.world.y-still.second.world.y)<1e-4f,"walking or turning after release never moves the world landing point");
            Check(std::fabs(walked.second.point.x-(still.second.point.x-1.5f))<1e-3f&&std::fabs(walked.second.point.z-(still.second.point.z+2.f))<1e-3f,
                "the drawn bottle stays put in the world while the player walks away from it");
            // Releasing while already turned: room velocity is turned into the world.
            Sim s;s.in.stage.base=math::Yaw(1.5707963f);toss(s,{0,1.f,-3.f});
            int requests=0;Request request;land(s,requests,request);
            const auto expected=math::Rotate(math::Yaw(1.5707963f),still.second.world);
            Check(requests==1&&std::hypot(request.world.x-expected.x,request.world.z-expected.z)<1e-3f,
                "room throw direction is mapped by the frame at release");
        }
        {
            Sim s;s.in.stage.known=false;s.in.floorKnown=true;
            s.in.hand[0].p=s.out.belt[0].p;s.in.grip[0]=1;s.Step();
            for(int i=0;i<5;++i){s.in.hand[0].p=s.in.hand[0].p+Vec{0,1.f,-3.f}*.02f;s.Step();}
            s.in.grip[0]=0;Check(!s.Step().flying,"no throw without the room-to-world frame");
        }
        {
            // The runtime's reported controller velocity wins over pose noise.
            Sim s;s.in.floorKnown=true;s.in.floor=0;
            s.in.hand[0].p=s.out.belt[0].p;s.in.grip[0]=1;s.Step();
            s.in.velocityKnown[0]=true;s.in.handVelocity[0]={0,1.f,-8.f};
            for(int i=0;i<5;++i){s.in.hand[0].p=s.in.hand[0].p+Vec{0,0,-3.f}*.02f;s.Step();} // clear of the belt
            s.in.grip[0]=0;Check(s.Step().flying,"runtime-velocity throw launches");
            Check(std::fabs(launched(s)-8.f)<.05f,"runtime controller velocity drives the launch");
            Sim t;t.in.floorKnown=true;t.in.floor=0;
            t.in.hand[0].p=t.out.belt[0].p;t.in.grip[0]=1;t.Step();
            t.in.velocityKnown[0]=true;t.in.handVelocity[0]={0,0,-40.f};
            for(int i=0;i<5;++i){t.in.hand[0].p=t.in.hand[0].p+Vec{0,0,-.06f};t.Step();} // clear of the belt
            t.in.grip[0]=0;Check(!t.Step().flying,"a tracking glitch alone never launches a bottle");
        }
    }
    {
        // Merc low-life cue: only a known, living merc below 50% life.
        Mercenary m;m.known=true;m.maxHealth=400;
        m.health=199;Check(MercLow(m),"49.75% life is low");
        m.health=200;Check(!MercLow(m),"50% life is not low");
        m.health=0;Check(!MercLow(m),"a dead merc is not low");
        m.health=50;m.known=false;Check(!MercLow(m),"no cue without a sampled merc");
        // World points round-trip through the stage frame.
        Stage st{true,{.3f,1.6f,-.2f},{12.f,1.7f,-40.f},math::Yaw(2.1f)};
        const Vec world{15.f,.4f,-37.f};const auto back=st.World(st.Room(world));
        Check(std::fabs(back.x-world.x)<1e-4f&&std::fabs(back.y-world.y)<1e-4f&&std::fabs(back.z-world.z)<1e-4f,"stage room/world mapping is invertible");
    }
    for(bool mercPotionAutoaimEnabled:{false,true}) {
        Check(MercThrowAccepted(0,mercPotionAutoaimEnabled)&&MercThrowAccepted(1.5f,mercPotionAutoaimEnabled)&&MercThrowAccepted(4.f,mercPotionAutoaimEnabled),
              "landing within 4 m of the merc (it walks on while the bottle flies) feeds with either policy");
        Check(MercThrowAccepted(4.01f,mercPotionAutoaimEnabled)==mercPotionAutoaimEnabled&&MercThrowAccepted(100,mercPotionAutoaimEnabled)==mercPotionAutoaimEnabled,
              "ground, wall and distant misses feed only with assistance");
        Check(!MercThrowAccepted(-1,mercPotionAutoaimEnabled)&&!MercThrowAccepted(NAN,mercPotionAutoaimEnabled)&&!MercThrowAccepted(INFINITY,mercPotionAutoaimEnabled),
              "assistance cannot feed an absent, dead or invalid hireling");
    }
    {   // Left-handed play (hand_role.h): the engine's hands are roles, and the wrist HUD is the off hand's
        // (index 1) either way: the left wrist right-handed, the RIGHT wrist left-handed (Input::mirrored),
        // where everything is the mirror image - the watch face on the back of that wrist, the panel beside
        // it on the other side, the palm's face, the shoulder the menu is reached over.
        const auto mirrorP=[](Vec v){return Vec{-v.x,v.y,v.z};};
        const auto mirrorQ=[](Quat q){return Quat{q.x,-q.y,-q.z,q.w};};   // the same turn seen in the mirror x -> -x
        const math::Quat rolled{0,0,-.70710678f,.70710678f};
        Sim right;right.in.hand[1].p={-.18f,1.35f,-.24f};right.in.hand[1].q=rolled;
        Check(right.in.wristHand==1&&!right.in.mirrored&&right.Step().wrist,"right-handed: the left wrist, index 1, as before");
        Check(right.in.RightHand(0)&&!right.in.RightHand(1)&&right.in.Wrist().q.z==rolled.z&&right.in.Wrist().q.w==rolled.w,"right-handed: the wrist's pose as the controller gives it");
        Sim left;left.in.mirrored=true;   // index 0 the left controller (the main hand), index 1 the right
        left.in.hand[0].p={-.25f,1.3f,-.4f};left.in.hand[1].p=mirrorP(right.in.hand[1].p);left.in.hand[1].q=mirrorQ(rolled);
        Check(!left.in.RightHand(0)&&left.in.RightHand(1),"left-handed: index 1 is the right hand");
        Check(left.Step().wrist,"left-handed: the RIGHT wrist turned like a watch shows the HUD");
        left.in.tracked[0]=false;Check(left.Step().wrist,"the left hand's tracking does not matter to it");
        left.in.tracked[0]=true;left.in.tracked[1]=false;Check(!left.Step().wrist,"the right hand's does");
        left.in.tracked[1]=true;
        {   // the panels are the mirror image of the left wrist's: place, facing, and the text upright (never mirrored)
            const auto a=WristPanel(right.in.Wrist(),right.in.head),b=WristPanel(left.in.Wrist(),left.in.head);
            const auto near=[](Vec u,Vec v){return std::fabs(u.x-v.x)<1e-4f&&std::fabs(u.y-v.y)<1e-4f&&std::fabs(u.z-v.z)<1e-4f;};
            Check(near(b.p,mirrorP(a.p)),"the wrist panel sits where the left wrist's would in a mirror");
            Check(near(math::Rotate(b.q,{0,0,1}),mirrorP(math::Rotate(a.q,{0,0,1}))),"and faces the mirrored way: out of the back of the right wrist");
            Check(math::Dot(math::Rotate(b.q,{0,0,1}),math::Normalized(left.in.head.p-b.p))>.55f,"toward the eyes");
            const auto ax=math::Rotate(a.q,{1,0,0}),bx=math::Rotate(b.q,{1,0,0});
            Check(near(bx,Vec{ax.x,-ax.y,-ax.z}),"its text runs left to right for the reader, as on the left wrist (a picture is never mirrored)");
            const auto pa=PalmPanel(right.in.Wrist(),right.in.head),pb=PalmPanel(left.in.Wrist(),left.in.head);
            Check(near(pb.p,mirrorP(pa.p))&&near(math::Rotate(pb.q,{0,0,1}),mirrorP(math::Rotate(pa.q,{0,0,1}))),"the palm panel likewise: out of the right palm");
            for(const bool palm:{false,true})for(const bool vitals:{false,true}) {
                const auto ma=NavigationMapPanel(right.in.Wrist(),right.in.head,palm,vitals),mb=NavigationMapPanel(left.in.Wrist(),left.in.head,palm,vitals);
                const auto ca=NavigationCompassPanel(right.in.Wrist(),right.in.head,palm,vitals),cb=NavigationCompassPanel(left.in.Wrist(),left.in.head,palm,vitals);
                Check(near(mb.p,mirrorP(ma.p))&&near(cb.p,mirrorP(ca.p)),"the wrist map and the compass with it");
            }
        }
        {   // the right wrist as the LEFT one's code would read it shows the palm side: the mirror is needed
            Sim unmirrored;unmirrored.in.hand[1].p=mirrorP(right.in.hand[1].p);unmirrored.in.hand[1].q=mirrorQ(rolled);
            Check(!unmirrored.Step().wrist,"without the mirror a right hand turned like a watch is read as its palm side: nothing");
            Sim other;other.in.mirrored=true;other.in.hand[0].p={-.18f,1.35f,-.24f};other.in.hand[0].q=rolled;other.in.hand[1].p={.25f,1.3f,-.4f};
            Check(!other.Step().wrist,"left-handed the LEFT wrist turned like a watch shows nothing: the HUD is not on that wrist");
        }
        {   // the palm reveal: the right palm raised to the eyes is the left palm's mirror image
            Pose found{};bool have=false;
            for(int i=0;i<400&&!have;++i) {   // a left palm (+X) turned up toward the eyes, found by trying rolls and pitches
                const float roll=(i%20)*.157f,pitch=(i/20)*.157f-1.57f;
                const Quat q=math::Multiply(Quat{std::sin(pitch*.5f),0,0,std::cos(pitch*.5f)},Quat{0,0,std::sin(roll*.5f),std::cos(roll*.5f)});
                const Pose p{{-.12f,1.25f,-.30f},q};
                if(PalmPresented(p,right.in.head)){found=p;have=true;}
            }
            Check(have,"the fixture: a left palm raised toward the eyes");
            const Pose rightPalm{mirrorP(found.p),mirrorQ(found.q)};
            Check(!PalmPresented(rightPalm,right.in.head)&&PalmPresented(AsLeftGrip(rightPalm,true),right.in.head),"the right palm raised the same way is its mirror image, read through AsLeftGrip");
        }
        {   // the leather menu's reach: the right hand over the RIGHT shoulder; the left shoulder is no longer its
            Sim reach;Config c;c.dominant=0;reach.e.Configure(c);reach.in.mirrored=true;reach.in.leatherReach=true;reach.Step(4);
            reach.in.hand[1].p=reach.in.head.p+Vec{.23f,-.2f,.14f};reach.Step(10);reach.in.grip[1]=1;
            const auto o=reach.Step();
            Check(o.inventory&&o.block&&o.feedbackHand==1&&o.request.action==Action::None,"left-handed: the right hand over the right shoulder opens the menu");
            Sim wrongSide;wrongSide.e.Configure(c);wrongSide.in.mirrored=true;wrongSide.in.leatherReach=true;wrongSide.Step(4);
            wrongSide.in.hand[1].p=wrongSide.in.head.p+Vec{-.23f,-.2f,.14f};wrongSide.Step(10);wrongSide.in.grip[1]=1;
            Check(!wrongSide.Step().inventory,"and not over the left shoulder");
            Sim rightHanded;rightHanded.e.Configure(c);rightHanded.in.leatherReach=true;rightHanded.Step(4);
            rightHanded.in.hand[1].p=rightHanded.in.head.p+Vec{.23f,-.2f,.14f};rightHanded.Step(10);rightHanded.in.grip[1]=1;
            Check(!rightHanded.Step().inventory,"right-handed the left hand over the RIGHT shoulder opens nothing, as before");
        }
        // the weapon swap's hand is a role too: the left hand over a shoulder, the main hand left-handed
        Sim swap;Config c;c.dominant=0;swap.e.Configure(c);swap.Step(4);
        swap.in.hand[0].p=swap.in.head.p+Vec{-.23f,-.2f,.14f};swap.Step(10);swap.in.grip[0]=1;
        Check(swap.Step().request.action==Action::Equip&&swap.out.feedbackHand==0,"left-handed the main (left) hand's grip over the left shoulder swaps weapon sets");
    }
    {
        Snapshot previous{},current{};previous.session=current.session=42;
        previous.belt[0].preferred=Potion::Mana;
        current.beltKnown=current.quick.known=current.belt[0].known=true;
        current.quick.count=1;current.quick.items[0].item={123,7,Code('m','p','3')};
        current.quick.items[0].quantity=1;
        SuggestBelt(current,previous);
        Check(current.belt[0].suggested&&current.belt[0].Next().handle==123,"empty column suggests its previous potion type from inventory");
        Request drink{};drink.item=current.belt[0].Next();drink.session=42;drink.inventoryPotion=true;
        current.belt[0]={};
        Check(!PotionGone(current,drink),"inventory suggestion is not consumed just because the belt is empty");
        current.quick={};
        Check(!PotionGone(current,drink),"unknown inventory cannot confirm consumption");
        current.quick.known=true;
        Check(PotionGone(current,drink),"known inventory removal confirms the suggested potion");
        Check(framevr::potions::GrabDistance({0,.09f,0},{},{0,0,0,1})<.001f,"the neck is inside the bottle grab volume");
        Check(framevr::potions::GrabDistance({0,-.09f,0},{},{0,0,0,1})<.001f,"the base is inside the bottle grab volume");
        Check(framevr::potions::GrabDistance({.2f,0,0},{},{0,0,0,1})>.11f,"distant hands cannot grab the bottle");
    }
    std::puts("Interaction ownership, wheel, holster, item identity, confirmation and left-handed wrist / palm / menu reach / swap hand tests passed");
}

