#pragma once
#include <cstdint>

namespace cps2recomp::xmvsf_bison_air_dash {
// Native Bison flight poses from 1,030 CRC-verified XMR states (2026-12-05).
// The animation frame addresses are observed ROM frame records, NOT entry
// pointers to write into a fighter or a replacement for native action dispatch.
constexpr unsigned kBison = 0x1c, kMagneto = 0x0e;
constexpr unsigned kFlightMode = 0x38, kDonorDashMode = 0x3c;
constexpr unsigned kRight = 1, kLeft = 2, kDown = 4, kUp = 8;
struct Pose { uint16_t action; uint32_t observedFrameRecord; };
// Returns no pose for neutral or contradictory directions. The donor command
// recognizer must own neutral defaults, activation and once-per-jump rules.
constexpr Pose pose(unsigned direction, bool facingRight) {
    direction &= 0x0f;
    if (!direction || (direction & 3) == 3 || (direction & 12) == 12)
        return {};
    if (!facingRight)
        direction = (direction & 12) | ((direction & 1) << 1) | ((direction & 2) >> 1);
    switch (direction) {
        case kUp:            return {0x3604, 0x0e72e8};
        case kUp | kLeft:    return {0x3606, 0x0e730c};
        case kLeft:          return {0x3608, 0x0e7248};
        case kDown | kLeft:  return {0x360a, 0x0e7378};
        case kDown:          return {0x360c, 0x0e7354};
        case kDown | kRight: return {0x360e, 0x0e7330};
        case kRight:         return {0x3610, 0x0e7214};
        case kUp | kRight:   return {0x3612, 0x0e72c4};
        default:             return {};
    }
}
} // namespace cps2recomp::xmvsf_bison_air_dash
