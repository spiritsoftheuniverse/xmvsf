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
    // Source parity and actual match sequences need local replay testing.
}
