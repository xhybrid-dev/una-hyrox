/**
 ******************************************************************************
 * @file    NowFile.hpp
 * @brief   When X Energy rewrites energy_now.json, the family's file
 *          (hybridx-link EnergyNow.hpp; NOTES "SL3").
 *
 * The file is flash, so it is written when a reader would see something new,
 * not every minute:
 *   - at once, when the state, charging, the normals, last night or readiness
 *     change (a reader acting on them must not wait);
 *   - when Energy changes, at most every five minutes (asleep, it climbs a point
 *     every two or three);
 *   - at least every kEnergyNowRefreshSec with no change, so a reader can tell a
 *     running X Energy (always fresh) from one that has stopped;
 *   - and at once if the clock has gone back past the last write.
 * Header-only and pure: the struct is the link's; no file I/O.
 ******************************************************************************
 */

#ifndef XENERGY_NOW_FILE_HPP
#define XENERGY_NOW_FILE_HPP

#include <cstdint>

#include "EnergyNow.hpp"

namespace XEnergy
{

inline constexpr uint32_t kNowFileEnergyEverySec = 5u * 60u;

/// Anything but the clock and Energy differs.
inline bool nowFileShapeDiffers(const HybridXLink::EnergyNow& a, const HybridXLink::EnergyNow& b)
{
    if (a.state != b.state || a.charging != b.charging || a.learnNights != b.learnNights ||
        a.hasNight != b.hasNight || a.hasReadiness != b.hasReadiness) {
        return true;
    }
    if (a.hasNight && (a.nightDay != b.nightDay || a.bedMinute != b.bedMinute || a.wakeMinute != b.wakeMinute ||
                       a.asleepMin != b.asleepMin || a.wakeEnergyX10 != b.wakeEnergyX10 ||
                       a.nightSettled != b.nightSettled)) {
        return true;
    }
    return a.hasReadiness && (a.readinessDay != b.readinessDay || a.readiness != b.readiness ||
                              a.driver != b.driver || a.soFar != b.soFar);
}

/// Write @p next now? @p last is what was last written (at @p lastUtc), if @p haveLast.
inline bool nowFileDue(bool haveLast, const HybridXLink::EnergyNow& last, uint32_t lastUtc,
                       const HybridXLink::EnergyNow& next)
{
    if (!haveLast || next.utc < lastUtc) {
        return true;
    }
    const uint32_t since = next.utc - lastUtc;
    if (since >= HybridXLink::kEnergyNowRefreshSec) {
        return true;
    }
    if (nowFileShapeDiffers(last, next)) {
        return true;
    }
    return next.energyX10 != last.energyX10 && since >= kNowFileEnergyEverySec;
}

} // namespace XEnergy

#endif // XENERGY_NOW_FILE_HPP
