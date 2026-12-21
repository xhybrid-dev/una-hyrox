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

/// "6h32": minutes as hours and minutes (at most "99h59": a night is never longer).
inline void hoursText(uint16_t minutes, char* out, size_t cap)
{
    const unsigned m = minutes > 99u * 60u + 59u ? 99u * 60u + 59u : minutes;
    std::snprintf(out, cap, "%uh%02u", (m / 60u) % 100u, m % 60u);
}

/// The morning row (F5), in two parts so the GUI can colour readiness by its level: @p ready is readiness ("74"), and
/// @p rest the night: "  6h32  -1h28" (time asleep, then the shortfall against the sleep need, "+0h20" when over it),
/// with the two-space gap in front when readiness is there. Either can be empty. The words "Ready" and "Slept" do not
/// fit beside all three figures at the bottom of the disc (the audit: 151 px where 140 fit), so readiness is the
/// coloured number, as X Energy colours it.
inline void morningParts(const FaceView& v, char* ready, size_t readyCap, char* rest, size_t restCap)
{
    if (ready == nullptr || readyCap == 0 || rest == nullptr || restCap == 0) {
        return;
    }
    ready[0] = '\0';
    rest[0]  = '\0';
    if (v.readiness <= 100) {
        std::snprintf(ready, readyCap, "%u", static_cast<unsigned>(v.readiness));
    }
    if (v.asleepMin == 0) {
        return;
    }
    char slept[8];
    hoursText(v.asleepMin, slept, sizeof(slept));
    const char* gap = ready[0] != '\0' ? "  " : "";
    if (v.shortMin == kNoShort) {
        std::snprintf(rest, restCap, "%s%s", gap, slept);
        return;
    }
    const int s = v.shortMin;
    char by[8];
    hoursText(static_cast<uint16_t>(s > 0 ? s : -s), by, sizeof(by));
    std::snprintf(rest, restCap, "%s%s  %c%s", gap, slept, s > 0 ? '-' : '+', by);
}

/// The whole morning row as one string (the audit measures this).
inline void morningText(const FaceView& v, char* out, size_t cap)
{
    char a[8], b[24];
    morningParts(v, a, sizeof(a), b, sizeof(b));
    std::snprintf(out, cap, "%s%s", a, b);
}

/// The headline's line when Energy is drained (F5): "Energy 14 - Drained" (ASCII: the face's fonts carry no other).
inline void restLine(uint8_t energy, char* out, size_t cap)
{
    std::snprintf(out, cap, "Energy %u, drained", static_cast<unsigned>(energy));
}

} // namespace HybridClock

#endif // HYBRID_CLOCK_FACE_TEXT_HPP
