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
    // Source parity and actual match sequences need local replay testing.
}
