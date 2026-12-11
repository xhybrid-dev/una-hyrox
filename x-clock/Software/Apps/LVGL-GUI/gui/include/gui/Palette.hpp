/**
 ******************************************************************************
 * @file    Palette.hpp
 * @brief   Hybrid Clock's colours, every one on the watch's grid: the panel keeps two bits a
 *          channel, so a channel is 0x00, 0x40, 0x80 or 0xC0 here and shows as 0, 85, 170 or 255.
 *          The HybridX yellow #FADB5C lands exactly on (255, 255, 85) = 0xC0C040.
 ******************************************************************************
 */

#ifndef HYBRID_CLOCK_PALETTE_HPP
#define HYBRID_CLOCK_PALETTE_HPP

#include <cstdint>

#include "FaceView.hpp"

namespace Palette {

constexpr uint32_t kBlack  = 0x000000;
constexpr uint32_t kWhite  = 0xC0C0C0;   // 255 255 255
constexpr uint32_t kSilver = 0x808080;   // 170 170 170
constexpr uint32_t kSlate  = 0x404040;   //  85  85  85
constexpr uint32_t kYellow = 0xC0C040;   // the HybridX yellow
constexpr uint32_t kOlive  = 0x808000;   // 170 170   0: a low day
constexpr uint32_t kOliveD = 0x404000;   //  85  85   0
constexpr uint32_t kOrange = 0xC04000;   // 255  85   0: ease off
constexpr uint32_t kRed    = 0xC04040;   // 255  85  85: the Engine's heart red
constexpr uint32_t kGreen  = 0x40C040;   //  85 255  85
constexpr uint32_t kTeal   = 0x008080;   //   0 170 170: all-day movement
constexpr uint32_t kTealD  = 0x004040;

/// One level down on every channel (a channel of 0x00 stays): the night's colours.
constexpr uint32_t dim(uint32_t c)
{
    auto d = [](uint32_t ch) { return ch >= 0x40 ? ch - 0x40 : 0u; };
    return (d((c >> 16) & 0xFF) << 16) | (d((c >> 8) & 0xFF) << 8) | d(c & 0xFF);
}

inline uint32_t tone(uint8_t t, bool night)
{
    uint32_t c = kWhite;
    switch (static_cast<HybridClock::Tone>(t)) {
        case HybridClock::Tone::Yellow: c = kYellow; break;
        case HybridClock::Tone::Orange: c = kOrange; break;
        case HybridClock::Tone::Red:    c = kRed;    break;
        case HybridClock::Tone::Green:  c = kGreen;  break;
        case HybridClock::Tone::Cyan:   c = kTeal;   break;
        case HybridClock::Tone::Grey:   c = kSilver; break;
        default:                        c = kWhite;  break;
    }
    return night ? dim(c) : c;
}

} // namespace Palette

#endif // HYBRID_CLOCK_PALETTE_HPP
