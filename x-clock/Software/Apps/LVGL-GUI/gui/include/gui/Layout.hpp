/**
 ******************************************************************************
 * @file    Layout.hpp
 * @brief   Hybrid Clock's geometry on the 240 px disc, in one place so the screen and the text-fit audit
 *          (Audit.cpp, simulator only) read the same numbers. y values are the top of each label's box; the
 *          time font's box starts at its digits' top, Anton 32's capitals start about 4 px below its box top.
 ******************************************************************************
 */

#ifndef HYBRID_CLOCK_LAYOUT_HPP
#define HYBRID_CLOCK_LAYOUT_HPP

#include <cstdint>

namespace Layout {

// ---- the rim: the week, Monday at twelve o'clock ---------------------------------------------------
constexpr int32_t kOuter   = 114;   ///< the outer edge of the bars and the track (the disc is 120)
constexpr int32_t kBarMax  = 10;    ///< a high day's bar
constexpr int32_t kBarLow  = 5;     ///< a low day's
constexpr int32_t kTrackW  = 2;     ///< the hairline under every day
constexpr int32_t kMoveOut = 102;   ///< the watch's own movement, a hairline inside
constexpr int32_t kMoveW   = 2;
constexpr int32_t kTodayR  = 117;   ///< today's white mark, outside the rim
constexpr int32_t kTodayW  = 3;
constexpr int32_t kGap     = 3;     ///< degrees either side of a day
constexpr int32_t dayStart(int32_t i) { return (i * 360) / 7 + kGap; }
constexpr int32_t dayEnd(int32_t i) { return ((i + 1) * 360) / 7 - kGap; }

// ---- the middle ------------------------------------------------------------------------------------
// Heights are the top of each label's box. The time font's box starts at its digits' top, so the digits
// run kTimeY to about kTimeY + 39; the headline font's capitals start at its box top.
constexpr int32_t kDateY   = 40;    ///< the weekday and date (Space Grotesk Medium 14, tracked)
constexpr int32_t kTimeY   = 66;    ///< the time (Space Grotesk Bold, assets/gen_assets.py TIME_PX)
constexpr int32_t kHourRightColon = 105;   ///< with a colon: the hours end here, the minutes start at kMinLeftColon
constexpr int32_t kMinLeftColon   = 135;
constexpr int32_t kHourRightX     = 103;   ///< with the X (35 px wide) between them
constexpr int32_t kMinLeftX       = 137;
constexpr int32_t kXTop    = 74;    ///< the X image is 26 tall: centred on the digits
constexpr int32_t kXWidth  = 35;
constexpr int32_t kXHeight = 26;
constexpr int32_t kTimeLetterSpace = -2;   ///< the big digits sit two pixels closer, so the time clears the rim with the X between them
constexpr int32_t kHeadY   = 118;   ///< the headline (Anton, gen_assets.py HEAD_PX): 13 px under the digits, 7 above the line
constexpr int32_t kLineY   = 144;   ///< the line under it (Space Grotesk Medium 16)

// ---- the bottom ------------------------------------------------------------------------------------
constexpr int32_t kBandY   = 170;
constexpr int32_t kBandW   = 26;    ///< four zones of kBandW, a gap of kBandGap between: 113 px, centred
constexpr int32_t kBandGap = 3;
constexpr int32_t kBandX   = (240 - (4 * kBandW + 3 * kBandGap)) / 2;
constexpr int32_t kBandH   = 3;
constexpr int32_t kVo2Y    = 178;   ///< the VO2max row: its figure, then its trend, centred together
constexpr int32_t kBarW    = 3;
constexpr int32_t kBarStep = 4;
constexpr int32_t kBarMaxH = 12;
constexpr int32_t kVo2Gap  = 6;     ///< between the figure and the bars

// ---- X Energy (F5): the gauge at six o'clock, inside the movement hairline (its inner edge is 100) and clear of the
// bottom row. TouchGFX angles: 0 at twelve o'clock, clockwise, so six o'clock is 180. It fills from the left (the
// higher angle) towards the right, as a gauge reads.
constexpr int32_t kGaugeR    = 93;    ///< centre-line radius: the arc runs 91 to 95
constexpr int32_t kGaugeW    = 4;
constexpr int32_t kGaugeHalf = 30;    ///< degrees either side of six o'clock
constexpr int32_t kGaugeLeft  = 180 + kGaugeHalf;
constexpr int32_t kGaugeRight = 180 - kGaugeHalf;

// The label boxes the text sits in (x, width), for the screen and the audit.
constexpr int32_t kDateX    = 40;
constexpr int32_t kDateW    = 160;
constexpr int32_t kHeadX    = 26;    ///< wide enough for the widest headline, and a box that cannot be cut outside the disc
constexpr int32_t kHeadW    = 188;
constexpr int32_t kLineX    = 32;
constexpr int32_t kLineW    = 176;
constexpr int32_t kAmPmY    = 104;   ///< 12 hour time: AM/PM sits under the colon, in the gap above the headline
constexpr int32_t kAmPmX    = 80;
constexpr int32_t kAmPmW    = 80;

/// Text stays inside this radius of the disc's centre: the movement hairline's inner edge is 100 (the bars' 104), and two
/// pixels are kept clear of it.
constexpr int32_t kSafeRadius = 98;

} // namespace Layout

#endif // HYBRID_CLOCK_LAYOUT_HPP
