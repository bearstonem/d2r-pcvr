#include "message_panel.h"
#include "layer_slots.h"
#include "refusal_lines.h"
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

    {   // The character's refusals are left out, everything else stays
        using refusals::Match;
        refusals::Lines lines;
        for(const char* t:{"I can't.","Not in town.","Nie w mie\xC5\x9B" "cie.","","Not in town."})lines.Add(t);
        assert(lines.texts.size()==3);   // an empty one never matches an empty label, a repeat is one line
        assert(lines.Find("Not in town.")==Match::Line&&lines.Find("\xC3\xBF" "c1I can't. ")==Match::Line);
        assert(lines.Find("Nie w mie\xC5\x9B" "cie.")==Match::Line);
        assert(lines.Find("")==Match::No&&lines.Find("Diablo Invades Sanctuary")==Match::No&&lines.Find("Not in town")==Match::No);
        assert(lines.Find("Player: Not in town.")==Match::Ending);   // a player's own words
        assert(lines.Find(std::string(refusals::Longest,'x')+"I can't.")==Match::No);
        for(size_t i=0;i<refusals::Keys.size();++i)for(size_t j=0;j<i;++j)assert(std::string_view(refusals::Keys[i])!=refusals::Keys[j]);
    }
    std::puts("message panel: list found, out of the middle, fades, held, per character, refusals left out passed");
}
