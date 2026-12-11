/**
 ******************************************************************************
 * @file    FaceText.hpp
 * @brief   The face's words and numbers that the GUI draws: the date, the time's pieces and the VO2max.
 *          Header-only (the GUI links no library source), integers only (no %f on the watch), British
 *          English. The host tests measure every one against the disc.
 ******************************************************************************
 */

#ifndef HYBRID_CLOCK_FACE_TEXT_HPP
#define HYBRID_CLOCK_FACE_TEXT_HPP

#include <cstddef>
#include <cstdint>
#include <cstdio>

#include "FaceView.hpp"

namespace HybridClock
{

inline const char* weekdayCaps(uint8_t wday)
{
    static const char* const k[7] = {"MON", "TUE", "WED", "THU", "FRI", "SAT", "SUN"};
    return k[wday % 7];
}

inline const char* weekdayShort(uint8_t wday)
{
    static const char* const k[7] = {"Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"};
    return k[wday % 7];
}

inline const char* monthCaps(uint8_t month)
{
    static const char* const k[12] = {"JAN", "FEB", "MAR", "APR", "MAY", "JUN", "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"};
    return month >= 1 && month <= 12 ? k[month - 1] : "";
}

/// "WED 2 DEC", or "WED DEC 2" when the watch says month first; empty while the clock is unset.
inline void dateText(const ClockData& c, char* out, size_t cap)
{
    if (out == nullptr || cap == 0) {
        return;
    }
    if (!c.valid) {
        out[0] = '\0';
        return;
    }
    if (c.monthFirst) {
        std::snprintf(out, cap, "%s %s %u", weekdayCaps(c.wday), monthCaps(c.month), static_cast<unsigned>(c.mday));
    } else {
        std::snprintf(out, cap, "%s %u %s", weekdayCaps(c.wday), static_cast<unsigned>(c.mday), monthCaps(c.month));
    }
}

/// The time's pieces: the hours ("18", or "6" in 12 hour time), the minutes ("42") and "AM"/"PM" ("" in 24 hour).
inline void timeText(const ClockData& c, char* hh, size_t hhCap, char* mm, size_t mmCap, const char** ampm)
{
    static const char* const kNone = "";
    if (ampm != nullptr) {
        *ampm = kNone;
    }
    if (!c.valid) {
        std::snprintf(hh, hhCap, "--");
        std::snprintf(mm, mmCap, "--");
        return;
    }
    if (c.is12h) {
        const unsigned h12 = c.hour % 12u == 0 ? 12u : c.hour % 12u;
        std::snprintf(hh, hhCap, "%u", h12);
        if (ampm != nullptr) {
            *ampm = c.hour >= 12 ? "PM" : "AM";
        }
    } else {
        std::snprintf(hh, hhCap, "%02u", static_cast<unsigned>(c.hour));
    }
    std::snprintf(mm, mmCap, "%02u", static_cast<unsigned>(c.minute));
}

/// "VO2 50.7".
inline void vo2Text(uint16_t vo2x10, char* out, size_t cap)
{
    std::snprintf(out, cap, "VO2 %u.%u", static_cast<unsigned>(vo2x10 / 10u), static_cast<unsigned>(vo2x10 % 10u));
}

} // namespace HybridClock

#endif // HYBRID_CLOCK_FACE_TEXT_HPP
