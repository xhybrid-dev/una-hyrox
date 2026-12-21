/**
 ******************************************************************************
 * @file    ViewAge.hpp
 * @brief   What the GUI draws when its own clock has moved on from the view the service built.
 *
 * The service is sometimes dead for an hour or more after another app has run, but the GUI keeps
 * its own clock (FaceClock.hpp). So the time is always right, and this makes the rest of the face
 * honest about what it can no longer vouch for:
 *   - the night is judged from the GUI's own hour, and a night face says nothing;
 *   - today's mark follows the GUI's own weekday;
 *   - on a later day, "today's" facts are dropped: the headline, the line and the X (a session
 *     that counted yesterday does not count today), and a plan notch for a day that has passed;
 *   - in a later week, the whole rim is cleared, because it was last week's;
 *   - X Energy's figures (F5) end when they would have: the gauge (and TIME FOR REST) once the file it came
 *     from would no longer be fresh, the morning row at its end; both on a later day.
 * Header-only (the GUI uses it) and pure, so the host tests run it.
 ******************************************************************************
 */

#ifndef HYBRID_CLOCK_VIEW_AGE_HPP
#define HYBRID_CLOCK_VIEW_AGE_HPP

#include <cstdint>
#include <cstring>

#include "FaceClock.hpp"
#include "FaceView.hpp"

namespace HybridClock
{

/// @p viewDay is the local day the view was built for (the GUI's clock when it arrived), or any value
/// when @p now is not valid (nothing can be judged without a clock, so the view is returned as it is).
inline FaceView ageView(const FaceView& v, int32_t viewDay, const ClockData& now)
{
    FaceView r = v;
    if (!now.valid) {
        return r;
    }
    const bool laterDay  = now.day > viewDay;
    const int32_t weekOf = viewDay - weekdayOfDay(viewDay);
    const bool laterWeek = now.day - weekdayOfDay(now.day) > weekOf;

    r.today = static_cast<int8_t>(now.wday);
    r.night = isNight(now.hour) ? 1 : 0;

    if (laterWeek) {
        for (uint8_t i = 0; i < kDays; ++i) {
            r.level[i] = 0;
            r.fill[i]  = 0;
            r.move[i]  = 0;
        }
        r.planned = 0;
    } else if (laterDay) {
        // A plan notch for a day that has now passed is no longer to come.
        r.planned = static_cast<uint8_t>(r.planned & ~((1u << now.wday) - 1u));
    }
    if (laterDay) {
        r.trained = 0;
        r.mood    = static_cast<uint8_t>(Mood::Silent);
        std::memset(r.head, 0, sizeof(r.head));
        std::memset(r.line, 0, sizeof(r.line));
    }
    const uint16_t nowMin = static_cast<uint16_t>(now.hour * 60u + now.minute);
    if (laterDay || nowMin >= r.morningUntil) {
        r.bottom = static_cast<uint8_t>(BottomRow::Vo2);
    }
    if (r.energy != kNoByte && (laterDay || nowMin >= r.energyUntil)) {
        r.energy      = kNoByte;
        r.energyShown = 0;
        if (r.mood == static_cast<uint8_t>(Mood::Rest)) {
            r.mood = static_cast<uint8_t>(Mood::Silent);
            std::memset(r.head, 0, sizeof(r.head));
            std::memset(r.line, 0, sizeof(r.line));
        }
    }
    if (r.night) {
        // The night is silent whatever the service last said.
        r.mood = static_cast<uint8_t>(Mood::Silent);
        std::memset(r.head, 0, sizeof(r.head));
        std::memset(r.line, 0, sizeof(r.line));
    }
    return r;
}

} // namespace HybridClock

#endif // HYBRID_CLOCK_VIEW_AGE_HPP
