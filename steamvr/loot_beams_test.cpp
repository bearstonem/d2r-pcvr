#include <cassert>
#include "loot_runewords.h"
#include "loot_beams.h"
#include <cassert>
#include "loot_runewords.h"
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <limits>
#include <vector>

using namespace framevr::lootbeams;

constexpr uint32_t Code(const char* s) {
    return uint32_t(uint8_t(s[0]))|uint32_t(uint8_t(s[1]))<<8|uint32_t(uint8_t(s[2]))<<16|uint32_t(uint8_t(s[3]))<<24;
}

int main() {
    {
        using namespace framevr::lootbeams;
        std::vector<TypeParents> parents(6);parents[2]={1,0};parents[3]={2,0};parents[4]={1,5};parents[5]={4,0};
        RuneRecipe recipe;recipe.include[0]=1;recipe.exclude[0]=4;recipe.sockets=4;
        const std::array recipes{recipe};
        assert(RunewordSockets(3,parents,recipes)==16); // inherited sword/weapon family
        assert(RunewordSockets(4,parents,recipes)==0); // excluded type, cyclic parents bounded
        assert(RunewordSockets(0,parents,recipes)==0);
        std::array<uint8_t,232> row{};row[68]=1;row[74]=1;
        for(int i=0;i<6;++i){int32_t r=i<3?600+i:-1;std::memcpy(row.data()+92+i*4,&r,4);}
        RuneRecipe decoded;assert(ReadRecipe(row,6,decoded)&&decoded.sockets==3);
        row[68]=0;assert(!ReadRecipe(row,6,decoded));row[68]=1;row[74]=6;assert(!ReadRecipe(row,6,decoded));
        Wanted w;w.bases=15;w.runewordOnly=true;Equipment e{Tier::Elite};
        assert(EquipmentBeam(2,w,Kind::Shield,true,false,e,false,false)==Beam::None);
        assert(EquipmentBeam(2,w,Kind::Shield,true,false,e,false,true)==Beam::Base);
        w.tiers=0;w.bases=0;assert(EquipmentBeam(2,w,Kind::Shield,true,false,e,false,true)==Beam::None);
        for(int selected=1;selected<=3;++selected)for(int tier=1;tier<=3;++tier)
            for(int type=0;type<4;++type)for(int actual=0;actual<4;++actual){
                w.tiers=1u<<(selected-1);w.bases=1u<<type;e.tier=Tier(tier);
                assert(EquipmentBeam(2,w,Kind(unsigned(Kind::Armor)+actual),true,false,e,false,true)==
                    (selected==tier&&type==actual?Beam::Base:Beam::None));
            }
        w.tiers=0;w.bases=0;
        assert(EquipmentBeam(2,w,Kind::Shield,true,false,e,false,false)==Beam::None);
        w.runewordOnly=false;assert(EquipmentBeam(2,w,Kind::Shield,true,false,e,false,true)==Beam::None);
    }

    {
        std::array<std::array<uint32_t,3>,2> codes{{{1,2,3},{4,5,6}}};
        auto word=[&](int f,int t,size_t o)->uint32_t {
            if(o==0)return codes[f][t];
            if(o==4||o==16)return codes[f][0]; // duplicated normal graphics code
            if(o==8)return codes[f][1];if(o==12)return codes[f][2];return 0;
        };
        auto columns=framevr::lootbeams::FindEquipmentColumns(24,word,codes);
        assert(columns.code==0&&columns.tiers[0]==4&&columns.tiers[1]==8&&columns.tiers[2]==12);
        auto missing=framevr::lootbeams::FindEquipmentColumns(8,word,codes);
        assert(missing.tiers[0]==-1);
    }
    {
        using namespace framevr::lootbeams;
        Wanted w;w.bases=15;Equipment item{Tier::Elite,true,false,2};
        auto beam=[&](unsigned q,bool sockets=false,bool word=false,bool res=false){return EquipmentBeam(q,w,Kind::Weapon,sockets,word,item,res);};
        assert(beam(2,true)==Beam::Base);
        w.tiers=3;assert(beam(2,true)==Beam::None);w.tiers=4;
        assert(beam(4,true)==Beam::None&&beam(2,true,true)==Beam::None);
        assert(beam(2)==Beam::None);w.popular=true;assert(beam(2)==Beam::Base&&beam(3)==Beam::Base&&beam(1)==Beam::None);
        item.popular=false;item.paladinShield=true;assert(beam(2)==Beam::None&&beam(2,false,false,true)==Beam::Base);
        for(int selected=0;selected<=7;++selected)for(int tier=1;tier<=3;++tier){
            w.popularTiers=selected;item.tier=Tier(tier);
            assert(beam(2,false,false,true)==((selected&(1u<<(tier-1)))?Beam::Base:Beam::None));
        }
        w.popularTiers=7;item.tier=Tier::Elite;
        w.popular=false;w.classGear=true;w.classes=(1u<<2)|(1u<<5);w.heroClass=0;
        assert(beam(2)==Beam::Base&&beam(4)==Beam::Magic&&beam(4,false,true)==Beam::None);
        item.classId=5;assert(beam(2)==Beam::Base&&beam(4)==Beam::Magic);
        item.classId=1;assert(beam(2)==Beam::None&&beam(4)==Beam::None);
        for(int cls=0;cls<8;++cls)for(int other=0;other<8;++other){w.classes=1u<<cls;item.classId=other;assert(beam(4)==(cls==other?Beam::Magic:Beam::None));}
        w.classGear=false;w.tiers=0;assert(beam(2,true)==Beam::None);
        w.tiers=7;item.tier=Tier::Unknown;assert(beam(2,true)==Beam::None);
        for(int selected=1;selected<=3;++selected)for(int tier=1;tier<=3;++tier){
            w.tiers=1u<<(selected-1);item.tier=Tier(tier);
            assert(beam(2,true)==(selected==tier?Beam::Base:Beam::None));
        }
        w.tiers=7;w.bases=0;assert(beam(2,true)==Beam::None);
    }

    Wanted extra{};
    for(auto k:{Kind::Jewel,Kind::SmallCharm,Kind::LargeCharm,Kind::GrandCharm})assert(Classify(4,0,extra,k)==Beam::None);
    for(int i=0;i<4;++i){
        extra.magic=1u<<i;extra.bases=1u<<i;
        for(int j=0;j<4;++j){
            const auto magic=Kind(unsigned(Kind::Jewel)+j),base=Kind(unsigned(Kind::Armor)+j);
            assert(Classify(4,0,extra,magic)==(i==j?Beam::Magic:Beam::None));
            for(unsigned q:{1u,2u,3u})assert(Classify(q,0,extra,base,true)==(i==j?Beam::Base:Beam::None));
            assert(Classify(2,0,extra,base,false)==Beam::None);
            assert(Classify(2,0,extra,base,true,true)==Beam::None);
            assert(Classify(4,0,extra,base,true)==Beam::None);
            assert(Classify(7,0,extra,magic)==Beam::Unique);
        }
    }
    assert(Colour(Beam::Magic).b>Colour(Beam::Magic).r);
    assert(Colour(Beam::Base).r==Colour(Beam::Base).g&&Colour(Beam::Base).g==Colour(Beam::Base).b);

    // The game's label colours.
    assert(Colour(Beam::Unique).r==199&&Colour(Beam::Unique).g==179&&Colour(Beam::Unique).b==119);
    assert(Colour(Beam::Set).r==0&&Colour(Beam::Set).g==252&&Colour(Beam::Set).b==0);
    assert(Colour(Beam::Rare).r==255&&Colour(Beam::Rare).g==255&&Colour(Beam::Rare).b==100);
    assert(Colour(Beam::Rune).r==255&&Colour(Beam::Rune).g==168&&Colour(Beam::Rune).b==0);
    assert(Colour(Beam::None).r==0&&Colour(Beam::None).g==0&&Colour(Beam::None).b==0);
    assert(!std::strcmp(Name(Beam::Set),"set")&&!std::strcmp(Name(Beam::None),"none"));

    // Floor modes only.
    assert(OnFloor(3)&&OnFloor(5));
    for(uint32_t m:{0u,1u,2u,4u,6u})assert(!OnFloor(m));

    // Rune codes, space or NUL padded.
    assert(RuneNumber(Code("r01 "))==1);
    assert(RuneNumber(Code("r26 "))==26);
    assert(RuneNumber(Code("r33 "))==33);
    assert(RuneNumber(Code("r20\0"))==20);
    assert(RuneNumber(Code("r00 "))==0&&RuneNumber(Code("r34 "))==0);
    assert(RuneNumber(Code("rin "))==0&&RuneNumber(Code("hp1 "))==0&&RuneNumber(Code("r1x "))==0);
    assert(RuneNumber(Code("r01x"))==0);

    // Rarity -> beam.
    const Wanted all{};
    assert(Classify(QualityUnique,0,all)==Beam::Unique);
    assert(Classify(QualitySet,0,all)==Beam::Set);
    assert(Classify(QualityRare,0,all)==Beam::Rare);
    for(uint32_t q:{0u,1u,2u,3u,QualityMagic,QualityCrafted,9u})assert(Classify(q,0,all)==Beam::None);
    // Rare can be switched off; the others stay.
    Wanted noRare{};noRare.rare=false;
    assert(Classify(QualityRare,0,noRare)==Beam::None&&Classify(QualityUnique,0,noRare)==Beam::Unique);
    // High runes: from the threshold up, whatever their (normal) quality.
    assert(Classify(2,25,all)==Beam::None&&Classify(2,26,all)==Beam::Rune&&Classify(2,33,all)==Beam::Rune);
    Wanted lem{};lem.highRune=20;
    assert(Classify(2,20,lem)==Beam::Rune&&Classify(2,19,lem)==Beam::None);
    Wanted mode{};
    RuneMode(mode,2);for(int rune=1;rune<=33;++rune)assert(Classify(2,rune,mode)==Beam::Rune);
    RuneMode(mode,1);assert(Classify(2,25,mode)==Beam::None&&Classify(2,26,mode)==Beam::Rune&&Classify(2,33,mode)==Beam::Rune);
    RuneMode(mode,0);assert(Classify(2,33,mode)==Beam::None);
    RuneMode(mode,1,30);assert(Classify(2,29,mode)==Beam::None&&Classify(2,30,mode)==Beam::Rune);
    RuneMode(mode,2,30);assert(Classify(2,1,mode)==Beam::Rune);
    RuneMode(mode,1,1);assert(Classify(2,1,mode)==Beam::Rune);
    RuneMode(mode,1,33);assert(Classify(2,32,mode)==Beam::None&&Classify(2,33,mode)==Beam::Rune);
    Wanted noRunes{};noRunes.runes=false;
    assert(Classify(2,33,noRunes)==Beam::None);

    // The beams to draw: nearest first, none past the range, at most MaxBeams.
    {
        std::vector<Lying> items;
        items.push_back({1,100,100,Beam::Unique});      // on the hero
        items.push_back({2,130,100,Beam::Rare});        // 30 away
        items.push_back({3,110,100,Beam::None});        // magic: never
        items.push_back({4,100+RangeCells+1,100,Beam::Set});   // just out of range
        items.push_back({5,100,90,Beam::Rune});         // 10 away
        items.push_back({6,100+RangeCells,100,Beam::Set});     // exactly at the range
        items.push_back({7,143,143,Beam::Set});         // 43,43: inside the square, outside the circle
        size_t count=9;
        auto picked=Select(items.data(),items.size(),100,100,count);
        assert(count==4);
        assert(picked[0].id==1&&picked[1].id==5&&picked[2].id==2&&picked[3].id==6);
        // More than MaxBeams: the nearest MaxBeams, in order.
        items.clear();
        for(uint32_t i=0;i<20;++i)items.push_back({100+i,100+int(19-i),100,Beam::Rare});   // ids 100.. farthest first
        picked=Select(items.data(),items.size(),100,100,count);
        assert(count==MaxBeams);
        for(size_t k=0;k<MaxBeams;++k)assert(picked[k].id==119-k);
        // Equal distances keep the scan's order; nothing at all gives none.
        items={{1,105,100,Beam::Rare},{2,95,100,Beam::Set},{3,100,105,Beam::Unique}};
        picked=Select(items.data(),items.size(),100,100,count);
        assert(count==3&&picked[0].id==1&&picked[1].id==2&&picked[2].id==3);
        picked=Select(nullptr,0,100,100,count);
        assert(count==0);
        static_assert(ServerItemTable==0x5c6*8);
        static_assert(InRange(100+RangeCells,100,100,100)&&!InRange(100+RangeCells+1,100,100,100));
        static_assert(InRange(142,142,100,100)&&!InRange(143,143,100,100));   // a circle, not a square
        // The brightness slider: 100% the beam as tuned, 10% the faintest; never 0.
        static_assert(Strength(100)==1.0f&&Strength(70)==0.7f&&Strength(10)==0.1f);
        static_assert(Strength(0)==0.1f&&Strength(-5)==0.1f&&Strength(250)==1.0f);
        const float nan=std::numeric_limits<float>::quiet_NaN();
        assert(Strength(nan)==1.0f);
    }

    std::puts("loot beams: ok");
    return 0;
}
