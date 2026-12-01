// Shared fixtures for Hybrid Clock's host tests: days, sessions, a clock, a plan file and Streak's figures.
#ifndef HYBRID_CLOCK_TEST_FIXTURES_HPP
#define HYBRID_CLOCK_TEST_FIXTURES_HPP

#include <cstdio>
#include <cstring>

#include "ActivityLink.hpp"
#include "FaceBuilder.hpp"
#include "FaceClock.hpp"
#include "LoadHistory.hpp"
#include "TodayFile.hpp"

namespace Fx
{

// Monday 30 November 2026 (days since 1970-01-01), so Tuesday is 20788 and Sunday 6 December is 20793.
constexpr int32_t kMon = 20787;
constexpr int32_t kTue = kMon + 1;
constexpr int32_t kWed = kMon + 2;
constexpr int32_t kThu = kMon + 3;
constexpr int32_t kFri = kMon + 4;
constexpr int32_t kSat = kMon + 5;
constexpr int32_t kSun = kMon + 6;

inline HybridXLink::Entry session(int32_t day, HybridXLink::Sport sp, uint32_t minutes, uint16_t load,
                                  uint32_t secOfDay = 10 * 3600)
{
    HybridXLink::Entry e;
    e.startUtc    = static_cast<uint32_t>(day) * 86400u + secOfDay;
    e.tzOffsetMin = 0;
    e.durationSec = minutes * 60u;
    e.avgHr       = 140;
    e.maxHr       = 170;
    e.sport       = sp;
    e.load        = load;
    return e;
}

inline HybridClock::ClockData clockAt(int32_t day, uint8_t hour, uint8_t minute = 0, uint8_t second = 0)
{
    HybridClock::ClockData base;
    base.valid  = 1;
    base.day    = day;
    base.hour   = hour;
    base.minute = minute;
    base.second = second;
    HybridClock::FaceClock c;
    c.set(base, 0);
    return c.now(0);   // fills the weekday and the date from the day number
}

/// A plan file whose window covers the whole of December 2026.
inline XTraining::TodayData planFile(uint8_t planId = 1)
{
    XTraining::TodayData d;
    d.plan  = planId;
    d.weeks = 10;
    d.start = 20261001;
    d.end   = 20261220;
    d.first = 20261123;
    d.last  = 20261220;
    d.count = 0;
    return d;
}

inline void addDay(XTraining::TodayData& d, int32_t day, XTraining::Kind k, XTraining::TodayStatus st,
                   const char* what = "", const char* pace = "")
{
    XTraining::TodayDay& r = d.day[d.count++];
    r.date    = HybridClock::yyyymmdd(day);
    r.kind    = k;
    r.status  = st;
    r.runWeek = 6;
    std::snprintf(r.what, sizeof(r.what), "%s", what);
    std::snprintf(r.pace, sizeof(r.pace), "%s", pace);
}

/// Streak's figures from numbers, the word worked out as Streak does it.
inline Streak::LoadFigures figures(uint32_t fit, uint32_t fat, uint16_t historyDays = 40)
{
    Streak::LoadFigures f;
    f.fitnessX100 = fit;
    f.fatigueX100 = fat;
    f.formX100    = static_cast<int32_t>(fit) - static_cast<int32_t>(fat);
    f.historyDays = historyDays;
    f.word        = Streak::LoadMath::wordFor(fit, fat, historyDays);
    return f;
}

inline HybridXLink::StreakLine streakLine(uint8_t done, uint8_t target, bool hasStreak = false, uint16_t weeks = 0)
{
    HybridXLink::StreakLine l;
    l.show      = true;
    l.done      = done;
    l.target    = target;
    l.hasStreak = hasStreak;
    l.streak    = weeks;
    return l;
}

} // namespace Fx

#endif
