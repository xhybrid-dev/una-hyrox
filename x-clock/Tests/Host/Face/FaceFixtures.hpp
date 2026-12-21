// Shared fixtures for Hybrid Clock's host tests: days, sessions, a clock, a plan file and Streak's figures.
#ifndef HYBRID_CLOCK_TEST_FIXTURES_HPP
#define HYBRID_CLOCK_TEST_FIXTURES_HPP

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "ActivityLink.hpp"
#include "EnergyNow.hpp"
#include "FaceBuilder.hpp"
#include "FaceClock.hpp"
#include "LoadHistory.hpp"
#include "StreakNow.hpp"
#include "TodayFile.hpp"
#include "TreeFileSystem.hpp"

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
    d.first = 20261130;
    d.last  = 20261213;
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

// ---- a pretend watch, in the real formats --------------------------------------------------------------

inline const char* kSandbox = "/Apps/HybridClock";
inline const char* kHx      = "/Apps/SharedData/HybridX/";

/// An activity summary, made by the link's own encoder.
inline std::string actText(const char* app, const std::vector<HybridXLink::Entry>& entries)
{
    HybridXLink::ActivityFile f;
    std::strncpy(f.app, app, sizeof(f.app) - 1);
    for (const auto& e : entries) {
        if (f.count < HybridXLink::kMaxEntries) {
            f.entries[f.count++] = e;
        }
    }
    char buf[HybridXLink::kMaxBytes + 64];
    const size_t n = HybridXLink::encode(f, buf, sizeof(buf));
    return std::string(buf, n);
}

/// Streak's summary for the week of @p weekStart: a goal of @p target, @p counted sessions so far, and (with
/// @p load) a training load window of fitness @p fit and fatigue @p fat that began @p history days ago.
inline std::string streakNowText(int32_t weekStart, uint8_t target, uint8_t counted, uint16_t streak, bool load = false,
                                 uint32_t fit = 4000, uint32_t fat = 4000, int32_t history = 40)
{
    HybridXLink::StreakNow s;
    s.day       = weekStart + 1;
    s.weekStart = weekStart;
    s.target    = target;
    s.minMinutes = 10;
    s.counted   = counted;
    s.streak    = streak;
    if (load) {
        s.hasLoad = true;
        s.at      = static_cast<uint32_t>(weekStart + 1) * 86400u;
        s.load.started     = true;
        s.load.firstDay    = weekStart + 1 - history;
        s.load.openStart   = weekStart - 13;
        s.load.fitnessX100 = fit;
        s.load.fatigueX100 = fat;
        s.load.seeded      = true;
    }
    char buf[HybridXLink::kStreakNowMaxBytes + 64];
    const size_t n = HybridXLink::encodeStreakNow(s, buf, sizeof(buf));
    return std::string(buf, n);
}

inline std::string planText(const XTraining::TodayData& d)
{
    char buf[XTraining::TodayFile::kMaxJsonBytes + 64];
    const size_t n = XTraining::TodayFile::write(d, buf, sizeof(buf));
    return std::string(buf, n);
}

inline const char* kVo2Json = "{\"v\":2,\"vo2maxX10\":523,\"runs\":4,\"utc\":1791000000,\"beforeX10\":519,"
                              "\"trend\":[505,512,519,523]}";

/// X Energy's file as it stands at @p utc on local @p day and @p minute (F5): awake, Energy @p e points, last night
/// the evening before (bed 23:10, wake at @p wakeMin, @p asleep minutes), readiness 74 for the morning, need @p need.
inline HybridXLink::EnergyNow energyNow(uint32_t utc, int32_t day, uint16_t minute, uint8_t e, uint16_t wakeMin = 7 * 60,
                                        uint16_t asleep = 392, uint16_t need = 480)
{
    HybridXLink::EnergyNow n;
    n.utc          = utc;
    n.day          = day;
    n.minute       = minute;
    n.energyX10    = static_cast<uint16_t>(e * 10u);
    n.state        = static_cast<uint8_t>(HybridXLink::EnergyState::Awake);
    n.learnNights  = 3;
    n.needMin      = need;
    n.hasNight     = true;
    n.nightDay     = day - 1;
    n.bedMinute    = 23 * 60 + 10;
    n.wakeMinute   = wakeMin;
    n.asleepMin    = asleep;
    n.wakeEnergyX10 = 840;
    n.nightSettled = true;
    n.hasReadiness = true;
    n.readinessDay = day;
    n.readiness    = 74;
    n.driver       = static_cast<uint8_t>(HybridXLink::EnergyDriver::ShortNight);
    return n;
}
inline std::string energyText(const HybridXLink::EnergyNow& e)
{
    char buf[HybridXLink::kEnergyNowMaxBytes];
    const size_t n = HybridXLink::encodeEnergyNow(e, buf, sizeof(buf));
    return std::string(buf, n);
}

} // namespace Fx

#endif
