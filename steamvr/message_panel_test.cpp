#include "message_panel.h"
#include "layer_slots.h"
#include "message_lines.h"
#include "wrist_chat.h"
#include <cassert>
#include <cmath>
#include <cstdio>
using namespace framevr;
int main() {
    using namespace messagepanel;
    // The game's list where its layout puts it on a square 1536 eye canvas; nothing else on the layer.
    assert(wristchat::StockList(16,364,496,672,1536,1536,1.f));
    assert(!wristchat::StockList(0,0,1536,1536,1536,1536,1.f)&&!wristchat::StockList(0,53,640,452,1536,1536,1.f));
    assert(!HasLines(0)&&!HasLines(4)&&!HasLines(6)&&HasLines(8)&&HasLines(12));
    // Out of the middle: every corner of the whole panel clear of the 8 degrees round straight ahead, in front of the head.
    const auto at=Place();
    for(float x:{-.5f,.5f})for(float y:{-.5f,.5f}) {
        const auto p=at.position+math::Rotate(at.orientation,{x*PanelWidth,y*PanelHeight,0});
        assert(p.z<0);
        assert(std::atan2(-p.y,-p.z)*57.29578f>8.f);
    }
    assert(at.position.x<0&&at.position.y<0);
    assert(layerslots::ClassFor(Width,Height)==layerslots::Kind::C);

    Panel panel;uint64_t now=100000;
    const auto run=[&](uint64_t ms,uint64_t player,bool drawn,uint64_t changed) {
        static uint64_t last=0;float alpha=0;
        for(uint64_t end=now+ms;now<end;now+=10){if(drawn)last=now;alpha=panel.Step(player,last,changed,now);}
        return alpha;
    };
    assert(run(500,0,false,0)==0);                       // no game
    assert(run(500,7,false,0)==0&&!panel.Repaint(now));  // a game, no message yet
    uint64_t message=now;
    assert(run(100,7,true,message)>0&&panel.alpha<1);    // fades in
    assert(run(400,7,true,message)==1);
    panel.Painted(now);assert(!panel.Repaint(now+RefreshMs-1)&&panel.Repaint(now+RefreshMs));
    panel.Lost();assert(panel.Repaint(now));
    assert(run(2000,7,false,message)==1);                // the game took it away early: held
    run(HoldMs-(now-message)+100,7,false,message);
    assert(panel.alpha<1&&panel.alpha>0&&panel.Repaint(now));   // fades out
    assert(run(1000,7,false,message)==0&&!panel.Repaint(now));
    message=now;run(HoldMs*2,7,true,message);assert(panel.alpha==1);   // as long as the game shows it
    assert(run(100,8,false,message)==0);                 // another character: the old lines are not theirs
    message=now;assert(run(1000,8,true,message)==1);
    assert(run(10,0,true,message)==0);                   // switched off (or out of the game): gone at once

    {   // Which lines show: told apart in any language, by the game's own texts
        using namespace messagelines;
        assert(Hidden(false,false,false,false)==0);   // the panel off: the game's list is the game's
        assert(Hidden(true,true,true,false)==(Bit(Kind::Refusal)|Bit(Kind::Quote)));   // as it comes
        assert(Hidden(true,true,true,true)==Bit(Kind::Refusal));                       // a refusal never shows
        assert(Hidden(true,false,false,true)==(Bit(Kind::Refusal)|Bit(Kind::Chat)|Bit(Kind::Game)));
        Lines l;
        for(const char* t:{"I can't.","Not in town.","Nie w mie\xC5\x9B" "cie.","","Not in town."})l.Refusal(t);
        for(const char* t:{"Rest now, Blood Raven.","","This cave has been purged of evil."})l.Quote(t);
        assert(l.refusals.size()==3&&l.quotes.size()==2);   // some languages leave a line empty
        l.ChatForm("\xC3\xBF" "c0You whispered to \xC3\xBF" "c1%s\xC3\xBF" "c0: %s");l.ChatForm("From %s: %s");
        l.ChatWord(" whispers: ");l.ChatWord(" murmure\xC2\xA0: ");l.GameForm("Online: %s");l.GameForm("%s");
        assert(l.chat.size()==2&&l.chatWords.size()==2&&l.game.size()==1);
        assert(l.Of("Not in town.")==Kind::Refusal&&l.Of("\xC3\xBF" "c1I can't. ")==Kind::Refusal&&l.Of("Nie w mie\xC5\x9B" "cie.")==Kind::Refusal);
        assert(l.Of("Rest now,\nBlood Raven.")==Kind::Quote&&l.Of("Sorceress says: This cave has been purged of evil.")==Kind::Quote);
        for(const char* t:{"Hero: Not in town.","[Game] Hero: hi","\xC3\xBF" "c4Hero\xC3\xBF" "c0: hi","<Hero>: hi","Hero#1234: hi","|Hplayer|hHero|h: hi",
            "Hero whispers: hi","Hero murmure\xC2\xA0: hi","You whispered to Hero: hi","From Hero: hi","Zo\xC3\xAB : hi","\xE8\x8B\xB1\xE9\x9B\x84\xEF\xBC\x9A" "hi"})
            assert(l.Of(t)==Kind::Chat);
        for(const char* t:{"","Diablo has invaded Sanctuary!","Corrupted tremors strike Tristram!","Hero joined our world. Diablo's minions grow stronger.",
            "Online: Tristram","You have joined channel: Trade","Not in town","Hero:","12: 30","A Herald is hunting you!"})
            assert(l.Of(t)==Kind::Game);   // nothing claims it: game information
        // As the game sends them: the speaker first, in the language's own form.
        assert(l.Of("Sorceress says: Not in town.")!=Kind::Refusal);
        for(const auto& [form,said]:{std::pair{"%s says: %s","Sorceress says: Not in town."},std::pair{"%s dit\xC2\xA0: %s","\xC3\xBF" "c0Sorci\xC3\xA8re dit\xC2\xA0: Not in town."},
            std::pair{"%s: %s","Czarodziejka: Not in town."},std::pair{"%s\xE8\xAF\xB4: %s","\xE6\xB3\x95\xE5\xB8\x88\xE8\xAF\xB4: Not in town."}}) {
            Lines in=l;in.SpeakerForm(form);
            assert(in.speaker.size()==1&&in.Of(said)==Kind::Refusal&&in.Of("Not in town.")==Kind::Refusal);
            assert(in.Of("Hero: hi")==Kind::Chat&&in.Of("Diablo has invaded Sanctuary!")==Kind::Game);
        }
        Lines english=l;english.SpeakerForm("%s says: %s");
        assert(english.Of("Sorceress says: Rest now, Blood Raven.")==Kind::Quote&&english.Of("Hero: Not in town.")==Kind::Chat&&
               english.Of("Sorceress says: Not in town. Really.")==Kind::Game);
        {   // The mercenary's voice: the line that comes with it gets its name, the hero's own lines keep theirs
            MercenaryVoice v;
            assert(v.Instead(english,"Sorceress says: Follow me.",1000).empty());                   // no voice was played
            v.Speaks("Paige",2000);
            assert(v.Instead(english,"Sorceress says: Follow me.",2001).empty());                   // there before it
            assert(v.Instead(english,"Sorceress says: Rest now, Blood Raven.",2002).empty());       // the hero's quote
            assert(v.Instead(english,"Diablo has invaded Sanctuary!",2003).empty());                // nobody speaks
            assert(v.Instead(english,"Sorceress says: Help!",2050)=="Paige says: Help!");
            assert(v.Instead(english,"Sorceress says: Help!",90000)=="Paige says: Help!");          // drawn again
            assert(v.Instead(english,"Sorceress says: Thanks.",2060).empty());                      // one line a voice
            v.Speaks("Paige",100000);
            assert(v.Instead(english,"Sorceress says: Die!",100000+MercenaryVoice::WaitMs).empty());   // too late
            v.Speaks("Paige",200000);
            assert(v.Instead(english,"\xC3\xBF" "c4Hero\xC3\xBF" "c0: Help me!",200010)=="Paige: Help me!");   // the hero's name
            v.Speaks("Paige",250000);v.Speaks("Paige",250100);                                     // two at once: both lines
            assert(v.Instead(english,"Sorceress says: Goodbye.",250110)=="Paige says: Goodbye.");
            assert(v.Instead(english,"Sorceress says: Time to die!",250120)=="Paige says: Time to die!");
            assert(v.Instead(english,"Sorceress says: Follow me!",250130).empty());
            v.Speaks("Emilio",300000);
            assert(v.Instead(english,"Al: Time to die!",300010)=="Time to die!");                   // never longer than the game's
        }
        std::unordered_set<std::string> keys;size_t count=0;
        for(const char* key:RefusalKeys){keys.insert(key);++count;}
        assert(count==100);
        EachQuoteKey([&](const std::string& key){keys.insert(key);++count;});
        assert(count==100+385&&keys.size()==count);
    }
    std::puts("message panel: list found, out of the middle, fades, held, per character, kinds of lines told apart passed");
}
