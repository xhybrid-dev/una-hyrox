/**
 ******************************************************************************
 * @file    FaceClock.hpp
 * @brief   The GUI's own clock. The service pushes the local time (with seconds); the GUI advances it
 *          by the kernel's millisecond tick and re-syncs at every push and resume.
 *
 * Why: the probe's service was dead for an hour or more after some apps ran, and a face whose time stops
 * then would be unacceptable. Nothing about the time depends on the service being alive: this runs in the
 * GUI process from the last reading, rolls the day over itself and recomputes the date. It drifts only by
 * the tick's error (parts per million) between re-syncs. Unsigned arithmetic throughout, so the tick's
 * wrap at about 49 days is harmless. Header-only: the GUI links no library source.
 ******************************************************************************
 */

#ifndef HYBRID_CLOCK_FACE_CLOCK_HPP
#define HYBRID_CLOCK_FACE_CLOCK_HPP

#include <cstdint>

#include "CivilDate.hpp"
#include "FaceView.hpp"

namespace HybridClock
{

/// The night: the voice is silent and every colour drops a level from 22:00 until 06:00. The GUI judges it
/// from its own clock, so a service that has died cannot leave the face in daylight at midnight.
inline constexpr uint8_t kNightFrom = 22;
inline constexpr uint8_t kNightTo   = 6;
inline constexpr bool isNight(uint8_t hour) { return hour >= kNightFrom || hour < kNightTo; }

/// Monday 0 .. Sunday 6 for a local day number (1970-01-01 was a Thursday).
inline uint8_t weekdayOfDay(int32_t day)
{
    int32_t w = (day + 3) % 7;
    return static_cast<uint8_t>(w < 0 ? w + 7 : w);
}

class FaceClock
{
public:
    /// A reading: @p base is the local time at the kernel tick @p tickMs.
    void set(const ClockData& base, uint32_t tickMs)
    {
        mBase = base;
        mTick = tickMs;
    }

    bool valid() const { return mBase.valid != 0; }

    /// The local time at tick @p tickMs. valid == 0 until a reading has arrived.
    ClockData now(uint32_t tickMs) const
    {
        if (!valid()) {
            return ClockData();
        }
        const uint32_t elapsed = static_cast<uint32_t>(tickMs - mTick) / 1000u;
        const uint32_t secs    = static_cast<uint32_t>(mBase.hour) * 3600u + static_cast<uint32_t>(mBase.minute) * 60u +
                                 mBase.second + elapsed;
        const uint32_t days = secs / 86400u;
        const uint32_t rem  = secs % 86400u;
        ClockData c = mBase;
        c.day    = mBase.day + static_cast<int32_t>(days);
        c.hour   = static_cast<uint8_t>(rem / 3600u);
        c.minute = static_cast<uint8_t>((rem % 3600u) / 60u);
        c.second = static_cast<uint8_t>(rem % 60u);
        c.wday   = weekdayOfDay(c.day);
        const CivilDate d = civilFromDays(c.day);
        c.month  = d.month;
        c.mday   = d.day;
        return c;
    }

private:
    ClockData mBase {};
    uint32_t  mTick = 0;
};

} // namespace HybridClock

#endif // HYBRID_CLOCK_FACE_CLOCK_HPP
