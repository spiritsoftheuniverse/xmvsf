#include "../../recomp/games/xmvsf/src/tournament.h"
#include <cassert>
#include <array>
#include <type_traits>
int main(){
    using namespace cps2recomp::xmvsf_tournament;
    static_assert(std::is_trivially_copyable_v<Rules>);
    std::array<uint8_t,65536> ram{};
    setWord(ram.data(),0x4052,0x20);
    assert(ram[0x4052]==0 && ram[0x4053]==0x20);
    assert(wordAt(ram.data(),0x4052)==0x20);
    setFixed(ram.data(),0x4014,0x12345678);
    assert(ram[0x4014]==0x12 && rawFixed(ram.data(),0x4014)==0x12345678);
    Rules rules; auto original=ram;
    rules.Frame(ram.data(),4,32,false,true);
    assert(ram==original && !rules.active);
    rules.Frame(ram.data(),4,32,true,false);
    assert(ram==original && !rules.active);
    assert(charlieNativeAirHP(0x20,0x28,0x1804));
    assert(confirmedHeavyNormal(0x1A04,32,true,true,false));
    assert(!confirmedHeavyNormal(0x1A04,16,true,true,false));
    assert(!confirmedHeavyNormal(0x1A04,32,false,true,false));
    applyStormFlyingScreen(ram.data(),0x4000,reference::flightVX(),reference::flightVY());
    assert(rawFixed(ram.data(),0x401C)==0xB000);
    applyCyclopsSevereFlight(ram.data(),0x4000,TARGET_RIGHT);
    assert(rawFixed(ram.data(),0x401C)==TARGET_DOWN);

    // Only an actual native substate-0 -> 2 flight may authorize FS.
    assert(!settledNativeFlight(0x1c18,0x230,12,0,2,12,0x00130000,0x0000b000));
    assert(!settledNativeFlight(0x1c18,0x230,12,2,0,12,0x00130000,0xfff50000));
    assert(!settledNativeFlight(0x1c18,0x230,12,2,2,12,0x00130000,0x0000b000));
    assert(settledNativeFlight(0x1c18,0x230,12,2,0,12,0x0010aa00,0x0000b000));
    assert(settledNativeFlight(0x1c18,0x230,12,2,0,12,TARGET_RIGHT,TARGET_DOWN));
    assert(!confirmedHeavyNormal(0x1004,32,true,false,true));
    assert(!confirmedHeavyNormal(0x1204,4,true,false,true));
    assert(confirmedHeavyNormal(0x1004,4,true,false,true));
    assert(confirmedHeavyNormal(0x1204,32,true,false,true));
    assert(!confirmedHeavyNormal(0x1204,4,true,false,true));
    assert(confirmedHeavyNormal(0x1204,32,true,false,true));
    assert(nativeVerticalRelaunch(0x1c18,0x230,12,2,0,0,0xfff8b000));
    assert(!nativeVerticalRelaunch(0x1c18,0x230,12,2,0,TARGET_RIGHT,TARGET_DOWN));
    // Grounded HK within real FS: retain legitimate severe conversion.
    const auto init=[&](){
        ram.fill(0);
        auto* r=ram.data();
        setWord(r,0x4000,1);setWord(r,0x4400,1);
        setWord(r,0x4052,20);setWord(r,0x4452,14);
        setWord(r,0x4010,390);setWord(r,0x4410,472);
        setWord(r,0x4254,472);setWord(r,0x4654,472);
        setWord(r,0x4006,12);setWord(r,0x4008,2);
        setWord(r,0x4060,0x1c18);setWord(r,0x40e0,0x230);
        setWord(r,0x4460,0x0000);setWord(r,0x4440,0x24);
        setFixed(r,0x4014,0x0010aa00);setFixed(r,0x401c,0xb000);
    };
    {
        init();Actor a;auto* r=ram.data();
        a.evaluate(r,0x4000,0x4400,true,true,0);
        a.postFlightNeedsNativeLanding=true;
        setWord(r,0x4460,0x1204);
        a.evaluate(r,0x4000,0x4400,true,true,32);
        setWord(r,0x4008,0);
        auto d=a.evaluate(r,0x4000,0x4400,true,true,0);
        assert(d.hitConfirmed&&a.fsConditionalPending);
        setWord(r,0x4008,2);
        d=a.evaluate(r,0x4000,0x4400,true,true,0);
        assert(d.velocityWritten&&rawFixed(r,0x401c)==TARGET_DOWN);
    }
    // Even if an old FS authorization is active, native standing HK
    // first-hit vertical relaunch must survive both writers unchanged.
    {
        init();Actor a;auto* r=ram.data();
        a.evaluate(r,0x4000,0x4400,true,true,0);
        a.postFlightNeedsNativeLanding=true;
        a.stormFlightUsedUntilLanding=true;
        setWord(r,0x4460,0x1204);
        a.evaluate(r,0x4000,0x4400,true,true,32);
        setWord(r,0x4008,0);
        a.evaluate(r,0x4000,0x4400,true,true,0);
        assert(a.fsConditionalPending);
        setWord(r,0x4008,2);setFixed(r,0x4014,0);setFixed(r,0x401c,0xfff8b000);
        auto d=a.evaluate(r,0x4000,0x4400,true,true,0);
        assert(!d.velocityWritten&&rawFixed(r,0x401c)==0xfff8b000);
        assert(!a.postFlightNeedsNativeLanding&&!a.fsConditionalPending);
        assert(a.stormFlightUsedUntilLanding);
        // The same HK animation's second hit retains its native diagonal
        // launch rather than inheriting the first hit's conversion.
        setWord(r,0x4008,0);
        a.evaluate(r,0x4000,0x4400,true,true,0);
        setWord(r,0x4008,2);setFixed(r,0x4014,0x00066200);setFixed(r,0x401c,0xffee3600);
        d=a.evaluate(r,0x4000,0x4400,true,true,0);
        assert(!d.velocityWritten&&rawFixed(r,0x401c)==0xffee3600);
    }
    // A heavy button buffered into a running light must never grant
    // the next native impact a heavy conversion.
    {
        init();Actor a;auto* r=ram.data();
        a.evaluate(r,0x4000,0x4400,true,true,0);
        a.postFlightNeedsNativeLanding=true;
        setWord(r,0x4460,0x1000);
        a.evaluate(r,0x4000,0x4400,true,true,1);
        a.evaluate(r,0x4000,0x4400,true,true,0);
        a.evaluate(r,0x4000,0x4400,true,true,32);
        setWord(r,0x4008,0);
        a.evaluate(r,0x4000,0x4400,true,true,32);
        setWord(r,0x4008,2);
        const auto d=a.evaluate(r,0x4000,0x4400,true,true,0);
        assert(!d.velocityWritten&&rawFixed(r,0x401c)==0xb000);
    }
    // Bank change between a real hit and resolution cancels its writer.
    {
        init();Actor a;auto* r=ram.data();
        a.evaluate(r,0x4000,0x4400,true,true,0);
        a.postFlightNeedsNativeLanding=true;
        setWord(r,0x4460,0x1204);
        a.evaluate(r,0x4000,0x4400,true,true,32);
        setWord(r,0x4008,0);
        a.evaluate(r,0x4000,0x4400,true,true,0);
        assert(a.fsConditionalPending);
        setWord(r,0x4440,0x25);setWord(r,0x4008,2);
        const auto d=a.evaluate(r,0x4000,0x4400,true,true,0);
        assert(!d.velocityWritten&&rawFixed(r,0x401c)==0xb000);
    }
    // F9 20261205-165856, frames 17044..17080: Cyclops regular jump
    // has 00AA=0004, not the super-jump high-byte flag. LP -> MP -> HP
    // connects with a native launch and resolves HP to a soft 1C16/0220.
    // A fresh HP press during the original hitstop must not cancel it.
    {
        init();Actor a;auto* r=ram.data();
        setWord(r,0x4452,2);setWord(r,0x4440,0x21);
        setWord(r,0x4410,375);setWord(r,0x44aa,0x0004);
        setWord(r,0x4006,0);setWord(r,0x4008,4);
        setWord(r,0x4060,0x1c3c);setWord(r,0x40e0,0x220);
        a.evaluate(r,0x4000,0x4400,true,true,0);
        setWord(r,0x4460,0x1800);
        a.evaluate(r,0x4000,0x4400,true,true,1);
        setWord(r,0x4006,12);setWord(r,0x4008,0);
        setWord(r,0x4060,0x1c14);setWord(r,0x40e0,0x210);
        auto d=a.evaluate(r,0x4000,0x4400,true,true,0);
        assert(d.hitConfirmed&&d.nativeLaunched&&a.connectedAirHits==1);
        setWord(r,0x4008,2);setFixed(r,0x4014,0);setFixed(r,0x401c,0xfffb1700);
        a.evaluate(r,0x4000,0x4400,true,true,0);
        setWord(r,0x4460,0x1802);
        a.evaluate(r,0x4000,0x4400,true,true,2);
        setWord(r,0x4008,0);setWord(r,0x4060,0x1c16);setWord(r,0x40e0,0x220);
        d=a.evaluate(r,0x4000,0x4400,true,true,0);
        assert(d.hitConfirmed&&a.connectedAirHits==2&&!d.velocityWritten);
        setWord(r,0x4008,2);
        a.evaluate(r,0x4000,0x4400,true,true,0);
        setWord(r,0x4460,0x1804);
        a.evaluate(r,0x4000,0x4400,true,true,4);
        setWord(r,0x4008,0);
        d=a.evaluate(r,0x4000,0x4400,true,true,0);
        assert(d.hitConfirmed&&a.pendingSevere&&d.taggedButton==4);
        const auto serial=a.attackSerial;
        d=a.evaluate(r,0x4000,0x4400,true,true,4);
        assert(a.pendingSevere&&a.attackSerial==serial&&!d.velocityWritten);
        setWord(r,0x4008,2);setFixed(r,0x4014,0x000f6600);setFixed(r,0x401c,0xfff90800);
        d=a.evaluate(r,0x4000,0x4400,true,true,0);
        assert(d.velocityWritten&&rawFixed(r,0x401c)==reference::flightVY());
        assert(wordAt(r,0x4060)==SEVERE_ACTION&&!a.pendingSevere);
        // Native landing expires FS. A standing HP afterwards has no
        // authorization even if the previous HP generated a knockdown.
        setWord(r,0x4010,472);setWord(r,0x40aa,4);
        setWord(r,0x4410,472);setWord(r,0x4460,0);
        setWord(r,0x4006,0);setWord(r,0x4008,0);
        a.evaluate(r,0x4000,0x4400,true,true,0);
        assert(!a.postFlightNeedsNativeLanding&&!a.pendingSevere);
        setWord(r,0x4460,0x1004);
        a.evaluate(r,0x4000,0x4400,true,true,4);
        setWord(r,0x4006,12);setWord(r,0x4008,0);setWord(r,0x4010,400);
        setWord(r,0x4060,0x1c16);setWord(r,0x40e0,0x220);
        d=a.evaluate(r,0x4000,0x4400,true,true,0);
        assert(d.hitConfirmed&&!a.pendingSevere&&!a.fsConditionalPending&&a.connectedAirHits==0);
        setWord(r,0x4008,2);setFixed(r,0x4014,0x00066200);setFixed(r,0x401c,0xffee3600);
        d=a.evaluate(r,0x4000,0x4400,true,true,0);
        assert(!d.velocityWritten&&rawFixed(r,0x401c)==0xffee3600);
    }
    // F9 20261205-172604: Gambit stays above native floor 472 for
    // all 591 frames 10247..10837. First flight is 1C18/0230;
    // eight regular-jump HPs subsequently settle to 1C16/0220,
    // VY=FFF90800 (last FFF9B800). Native LP relaunch must not
    // erase airborne FS eligibility or grant it to grounded heavies.
    {
        init();Actor a;auto* r=ram.data();
        setWord(r,0x4452,2);setWord(r,0x4440,0x21);
        setWord(r,0x4410,242);setWord(r,0x44aa,0x0204);
        setWord(r,0x4460,0x1804);
        setWord(r,0x4010,178);setWord(r,0x40aa,4);
        setWord(r,0x4008,0);
        a.evaluate(r,0x4000,0x4400,true,true,0);
        setWord(r,0x4008,2);
        a.evaluate(r,0x4000,0x4400,true,true,0);
        assert(a.postFlightNeedsNativeLanding&&a.airFlightHistoryUntilLanding);
        for(unsigned i=0;i<8;++i){
            // Fresh jumping LP (capture 10269/10279 and later loops).
            setWord(r,0x4410,436);setWord(r,0x44aa,4);
            setWord(r,0x4460,0x1800);setWord(r,0x4010,420);
            a.evaluate(r,0x4000,0x4400,true,true,1);
            setWord(r,0x4008,0);
            setWord(r,0x4060,0x1c14);setWord(r,0x40e0,0x210);
            auto d=a.evaluate(r,0x4000,0x4400,true,true,0);
            assert(d.hitConfirmed&&!a.fsConditionalPending);
            setWord(r,0x4008,2);setFixed(r,0x4014,0);
            setFixed(r,0x401c,0xfffbc700);
            d=a.evaluate(r,0x4000,0x4400,true,true,0);
            assert(!d.velocityWritten&&!a.postFlightNeedsNativeLanding);
            assert(a.airFlightHistoryUntilLanding);
            // Attacker landing does not erase the still-airborne victim's
            // history. A grounded HP after the relaunch remains native.
            setWord(r,0x4410,472);setWord(r,0x4460,0);
            a.evaluate(r,0x4000,0x4400,true,true,0);
            if(i==0){
                setWord(r,0x4460,0x1004);
                a.evaluate(r,0x4000,0x4400,true,true,4);
                setWord(r,0x4008,0);setWord(r,0x4060,0x1c16);
                setWord(r,0x40e0,0x220);
                d=a.evaluate(r,0x4000,0x4400,true,true,0);
                assert(d.hitConfirmed&&!a.fsConditionalPending&&!a.pendingSevere);
                setWord(r,0x4008,2);
                setFixed(r,0x4014,0x00066200);setFixed(r,0x401c,0xffee3600);
                d=a.evaluate(r,0x4000,0x4400,true,true,0);
                assert(!d.velocityWritten&&rawFixed(r,0x401c)==0xffee3600);
                setWord(r,0x4460,0);
                a.evaluate(r,0x4000,0x4400,true,true,0);
            }
            // MP is native and cannot consume historical FS authorization.
            setWord(r,0x4410,395);setWord(r,0x4460,0x1802);
            a.evaluate(r,0x4000,0x4400,true,true,2);
            setWord(r,0x4010,387);setWord(r,0x4008,0);
            setWord(r,0x4060,0x1c16);setWord(r,0x40e0,0x220);
            d=a.evaluate(r,0x4000,0x4400,true,true,0);
            assert(d.hitConfirmed&&!a.fsConditionalPending);
            setWord(r,0x4008,2);setFixed(r,0x4014,0);
            setFixed(r,0x401c,0xfff97d00);
            d=a.evaluate(r,0x4000,0x4400,true,true,0);
            assert(!d.velocityWritten&&a.airFlightHistoryUntilLanding);
            // Actual regular-jump HP at 10327 -> 10337 (and repeats).
            setWord(r,0x4410,377);setWord(r,0x4460,0x1804);
            a.evaluate(r,0x4000,0x4400,true,true,4);
            setWord(r,0x4010,362);setWord(r,0x4008,0);
            d=a.evaluate(r,0x4000,0x4400,true,true,0);
            assert(d.hitConfirmed&&a.fsConditionalPending&&!a.fsPendingOriginGrounded);
            setWord(r,0x4008,2);setWord(r,0x4010,355);
            setFixed(r,0x4014,0x000f6600);setFixed(r,0x401c,0xfff90800);
            d=a.evaluate(r,0x4000,0x4400,true,true,0);
            assert(d.velocityWritten&&rawFixed(r,0x401c)==reference::flightVY());
            assert(a.postFlightNeedsNativeLanding&&a.airFlightHistoryUntilLanding);
        }
        // Actual victim landing clears BOTH authorities and every pending
        // conversion. Neither a later standing heavy nor a first unrelated
        // jump heavy can reuse the preceding combo's FS authorization.
        setWord(r,0x4010,472);setWord(r,0x40aa,4);
        setWord(r,0x4006,0);setWord(r,0x4008,0);
        setWord(r,0x4410,472);setWord(r,0x4460,0);
        a.evaluate(r,0x4000,0x4400,true,true,0);
        assert(!a.airFlightHistoryUntilLanding&&!a.postFlightNeedsNativeLanding);
        assert(!a.fsConditionalPending&&!a.pendingSevere);
    }
    // Source parity and actual match sequences need local replay testing.
}
