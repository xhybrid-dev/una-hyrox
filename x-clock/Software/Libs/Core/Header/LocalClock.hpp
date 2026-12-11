/**
 ******************************************************************************
 * @file    LocalClock.hpp
 * @brief   The watch's own clock as a ClockData: time() and localtime_r(), read by the service every
 *          minute and by the GUI itself when it starts and resumes, as the SDK's own faces read it
 *          (una-sdk Examples/Apps/ClockfacePeak, Model::now(); Docs/writing-a-clockface.md: "There is no
 *          SDK time interface: the clock is time() and localtime_r()").
 *
 * Why the GUI reads it too: a face drew "--:--" until the service's first FACE_CLOCK, and on a cold start
 * the service read the family's files (twice) and saved its history before sending it; Jon saw the face
 * take about half a second to load (11 December 2026; NOTES "Loading faster"). The 12-hour setting and
 * the date order are the kernel's, which only the service can ask for: the GUI keeps the last ones the
 * service sent (24 hours, day first, until then). Header-only: the GUI links no library source.
 ******************************************************************************
 */

#ifndef HYBRID_CLOCK_LOCAL_CLOCK_HPP
#define HYBRID_CLOCK_LOCAL_CLOCK_HPP

#include <cstdint>
#include <ctime>

#include "CivilDate.hpp"
#include "FaceClock.hpp"
#include "FaceView.hpp"

namespace HybridClock
{

/// 2020-01-01: a clock before this has never been set.
inline constexpr uint32_t kSaneUtc = 1577836800u;

/// The local time at UTC second @p utc, from its local breakdown @p tm (localtime_r's), or UTC alone
/// when @p tm is null. valid only for a set clock.
inline ClockData clockFrom(uint32_t utc, const std::tm* tm, bool is12h, bool monthFirst)
{
    ClockData c;
    c.valid      = utc >= kSaneUtc ? 1 : 0;
    c.is12h      = is12h ? 1 : 0;
    c.monthFirst = monthFirst ? 1 : 0;
    if (tm != nullptr) {
        c.day    = daysFromCivil(tm->tm_year + 1900, static_cast<uint32_t>(tm->tm_mon + 1),
                                 static_cast<uint32_t>(tm->tm_mday));
        c.hour   = static_cast<uint8_t>(tm->tm_hour % 24);
        c.minute = static_cast<uint8_t>(tm->tm_min % 60);
        c.second = static_cast<uint8_t>(tm->tm_sec % 60);
    } else {
        c.day    = static_cast<int32_t>(utc / 86400u);
        c.hour   = static_cast<uint8_t>((utc / 3600u) % 24u);
        c.minute = static_cast<uint8_t>((utc / 60u) % 60u);
        c.second = static_cast<uint8_t>(utc % 60u);
    }
    const CivilDate d = civilFromDays(c.day);
    c.wday  = weekdayOfDay(c.day);
    c.mday  = d.day;
    c.month = d.month;
    return c;
}

/// The watch's clock now. @p utcOut, if given, receives the UTC second it was read at.
inline ClockData readLocalClock(bool is12h, bool monthFirst, uint32_t* utcOut = nullptr)
{
    const uint32_t utc = static_cast<uint32_t>(std::time(nullptr));
    if (utcOut != nullptr) {
        *utcOut = utc;
    }
    const std::time_t t = static_cast<std::time_t>(utc);
    std::tm           tm {};
    return clockFrom(utc, localtime_r(&t, &tm) != nullptr ? &tm : nullptr, is12h, monthFirst);
}

} // namespace HybridClock

#endif // HYBRID_CLOCK_LOCAL_CLOCK_HPP
