/**
 ******************************************************************************
 * @file    Demo.hpp
 * @brief   Made-up faces, for designing the screen and for the captures: the simulator's
 *          HYBRIDCLOCK_DEMO=n draws demoView(n) at demoClock(n) and ignores the service.
 *          Header-only, no SDK. The host tests also run every scenario through the text-fit
 *          checks, so a demo never shows something the real face could not.
 ******************************************************************************
 */

#ifndef HYBRID_CLOCK_DEMO_HPP
#define HYBRID_CLOCK_DEMO_HPP

#include <cstdint>
#include <cstdio>
#include <cstring>

#include "FaceView.hpp"

namespace HybridClock
{

inline constexpr int kDemoCount = 14;

inline void demoSet(char* dst, size_t cap, const char* src)
{
    std::snprintf(dst, cap, "%s", src);
}

inline ClockData demoClock(int n)
{
    ClockData c;
    c.valid      = 1;
    c.is12h      = 0;
    c.monthFirst = 0;
    c.month      = 12;
    c.second     = 0;
    c.day        = 20788;   // Tuesday 1 December 2026
    switch (n) {
        case 0:  c.hour = 18; c.minute = 42; c.wday = 2; c.mday = 2;  c.day = 20789; break;   // Wednesday evening
        case 1:  c.hour = 23; c.minute = 14; c.wday = 4; c.mday = 4;  c.day = 20791; break;   // Friday night
        case 2:  c.hour = 8;  c.minute = 5;  c.wday = 3; c.mday = 3;  c.day = 20790; break;
        case 3:  c.hour = 7;  c.minute = 30; c.wday = 1; c.mday = 1;  break;
        case 4:  c.hour = 12; c.minute = 6;  c.wday = 5; c.mday = 5;  c.day = 20792; break;   // Saturday
        case 5:  c.hour = 9;  c.minute = 15; c.wday = 0; c.mday = 7;  c.day = 20794; break;
        case 6:  c.hour = 21; c.minute = 58; c.wday = 5; c.mday = 5;  c.day = 20792; break;
        case 8:  c.hour = 18; c.minute = 42; c.wday = 2; c.mday = 2;  c.day = 20789; c.is12h = 1; c.monthFirst = 1; break;
        case 9:  c.hour = 11; c.minute = 20; c.wday = 3; c.mday = 3;  c.day = 20790; break;   // Thursday morning
        case 10: c.hour = 7;  c.minute = 40; c.wday = 3; c.mday = 3;  c.day = 20790; break;   // Thursday morning, X Energy
        case 11: c.hour = 16; c.minute = 20; c.wday = 3; c.mday = 3;  c.day = 20790; break;   // a drained afternoon
        case 12: c.hour = 19; c.minute = 5;  c.wday = 2; c.mday = 2;  c.day = 20789; break;   // an evening with Energy
        case 13: c.hour = 8;  c.minute = 12; c.wday = 5; c.mday = 5;  c.day = 20792; break;   // a long night, Saturday
        default: c.hour = 17; c.minute = 3;  c.wday = 6; c.mday = 6;  c.day = 20793; break;
    }
    return c;
}

/// Scenario n: 0 done (a busy week, a run today), 1 night, 2 ease off, 3 the plan today, 4 an engine
/// gain, 5 a first week with nothing yet, 6 charging, 7 week closed, 8 scenario 0 on a watch set to 12 hour time
/// and month before day, 9 the status with no plan (Streak's count and form, nothing due from X Training);
/// with X Energy (F5): 10 a morning (the gauge, and the night in the VO2max row's place) with the plan's session,
/// 11 a drained afternoon (TIME FOR REST), 12 an evening (the gauge with the VO2max row back), 13 a night over the need.
inline FaceView demoView(int n)
{
    FaceView v;
    auto week = [&](const uint8_t (&lv)[kDays], const uint8_t (&fl)[kDays], const uint8_t (&mv)[kDays]) {
        for (uint8_t i = 0; i < kDays; ++i) {
            v.level[i] = lv[i];
            v.fill[i]  = fl[i];
            v.move[i]  = mv[i];
        }
    };
    v.vo2x10     = 507;
    v.vo2delta10 = 0;
    v.trendCount = 5;
    const uint8_t tr[5] = {2, 8, 11, 15, 19};
    std::memcpy(v.trend, tr, sizeof(tr));
    v.formZone   = static_cast<int8_t>(FormZone::Steady);
    v.formMarker = 52;
    v.battery    = 71;
    v.today      = static_cast<int8_t>(demoClock(n).wday);

    if (n == 8) {
        n = 0;   // the same face; only the clock differs (demoClock)
    }
    switch (n) {
        case 0: {   // Wednesday evening: Monday's gym (high), Tuesday a run (low), today a run
            week({2, 1, 1, 0, 0, 0, 0}, {100, 70, 55, 0, 0, 0, 0}, {60, 45, 80, 0, 0, 0, 0});
            v.planned = 0x50;   // Friday and Sunday
            v.trained = 1;
            v.mood = static_cast<uint8_t>(Mood::Done);
            v.tone = static_cast<uint8_t>(Tone::Yellow);
            demoSet(v.head, sizeof(v.head), "DONE");
            demoSet(v.line, sizeof(v.line), "3 of 4 this week");
            break;
        }
        case 1: {   // Friday night: the week so far, no voice
            week({2, 1, 1, 2, 2, 0, 0}, {100, 70, 55, 100, 90, 0, 0}, {60, 45, 80, 30, 70, 0, 0});
            v.night = 1;
            v.trained = 1;
            demoSet(v.line, sizeof(v.line), "");
            break;
        }
        case 2: {   // form below -30%
            week({2, 2, 2, 1, 0, 0, 0}, {100, 100, 100, 60, 0, 0, 0}, {70, 60, 90, 20, 0, 0, 0});
            v.mood = static_cast<uint8_t>(Mood::EaseOff);
            v.tone = static_cast<uint8_t>(Tone::Orange);
            v.formZone = static_cast<int8_t>(FormZone::EaseOff);
            v.formMarker = 12;
            demoSet(v.head, sizeof(v.head), "WORK IS DONE");
            demoSet(v.line, sizeof(v.line), "Focus on recovery");
            break;
        }
        case 3: {   // the plan today (X Training)
            week({2, 0, 0, 0, 0, 0, 0}, {100, 0, 0, 0, 0, 0, 0}, {55, 0, 0, 0, 0, 0, 0});
            v.planned = 0x6A;
            v.mood = static_cast<uint8_t>(Mood::PlanToday);
            v.tone = static_cast<uint8_t>(Tone::White);
            demoSet(v.head, sizeof(v.head), "TEMPO");
            demoSet(v.line, sizeof(v.line), "20 min 4:16/km");
            break;
        }
        case 4: {   // X Run's VO2max rose
            week({1, 1, 2, 1, 0, 2, 0}, {50, 65, 100, 40, 0, 100, 0}, {40, 60, 90, 30, 10, 85, 0});
            v.trained = 1;
            v.vo2delta10 = 10;
            v.mood = static_cast<uint8_t>(Mood::Engine);
            v.tone = static_cast<uint8_t>(Tone::Red);
            demoSet(v.head, sizeof(v.head), "ENGINE +1.0");
            demoSet(v.line, sizeof(v.line), "VO2max, from X Run");
            break;
        }
        case 5: {   // a first week
            v.trendCount = 0;
            v.vo2x10 = 0;
            v.formZone = -1;
            v.mood = static_cast<uint8_t>(Mood::FirstX);
            v.tone = static_cast<uint8_t>(Tone::White);
            demoSet(v.head, sizeof(v.head), "FIRST X");
            break;
        }
        case 6: {   // on the charger
            week({2, 1, 2, 1, 2, 1, 0}, {100, 60, 100, 50, 100, 70, 0}, {60, 45, 80, 30, 70, 20, 0});
            v.charging = 1;
            v.battery = 78;
            v.mood = static_cast<uint8_t>(Mood::Charging);
            v.tone = static_cast<uint8_t>(Tone::Green);
            demoSet(v.head, sizeof(v.head), "CHARGING");
            demoSet(v.line, sizeof(v.line), "78%");
            break;
        }
        case 9: {   // no X Training: the week's count and where form stands
            week({2, 1, 0, 0, 0, 0, 0}, {100, 60, 0, 0, 0, 0, 0}, {50, 40, 70, 0, 0, 0, 0});
            v.formMarker = 62;
            v.mood = static_cast<uint8_t>(Mood::Status);
            v.tone = static_cast<uint8_t>(Tone::White);
            demoSet(v.head, sizeof(v.head), "2 OF 4");
            demoSet(v.line, sizeof(v.line), "Form +4 steady");
            break;
        }
        case 10: {  // a morning with X Energy: the plan's session, the gauge nearly full, last night in the bottom row
            week({2, 1, 0, 0, 0, 0, 0}, {100, 60, 0, 0, 0, 0, 0}, {50, 40, 10, 0, 0, 0, 0});
            v.planned = 0x58;
            v.mood = static_cast<uint8_t>(Mood::PlanToday);
            v.tone = static_cast<uint8_t>(Tone::White);
            demoSet(v.head, sizeof(v.head), "TEMPO");
            demoSet(v.line, sizeof(v.line), "20 min 4:16/km");
            v.energy = 84;
            v.energyShown = 1;
            v.energyUntil = 1440;
            v.bottom = static_cast<uint8_t>(BottomRow::Morning);
            v.morningUntil = 11 * 60;
            v.readiness = 74;
            v.asleepMin = 392;   // 6h32
            v.shortMin = 88;     // an 8 hour need: 1h28 short
            break;
        }
        case 11: {  // a drained afternoon: TIME FOR REST, the VO2max row as usual
            week({2, 1, 2, 2, 0, 0, 0}, {100, 60, 100, 100, 0, 0, 0}, {50, 40, 90, 95, 0, 0, 0});
            v.trained = 1;
            v.mood = static_cast<uint8_t>(Mood::Rest);
            v.tone = static_cast<uint8_t>(Tone::Orange);
            demoSet(v.head, sizeof(v.head), "TIME FOR REST");
            demoSet(v.line, sizeof(v.line), "Energy 14, drained");
            v.formZone = static_cast<int8_t>(FormZone::Building);
            v.formMarker = 30;
            v.energy = 14;
            v.energyShown = 1;
            v.energyUntil = 1440;
            break;
        }
        case 12: {  // an evening: DONE, the gauge Balanced, the VO2max row back
            week({2, 1, 1, 0, 0, 0, 0}, {100, 70, 55, 0, 0, 0, 0}, {60, 45, 80, 0, 0, 0, 0});
            v.planned = 0x50;
            v.trained = 1;
            v.mood = static_cast<uint8_t>(Mood::Done);
            v.tone = static_cast<uint8_t>(Tone::Yellow);
            demoSet(v.head, sizeof(v.head), "DONE");
            demoSet(v.line, sizeof(v.line), "3 of 4 this week");
            v.energy = 46;
            v.energyShown = 1;
            v.energyUntil = 1440;
            break;
        }
        case 13: {  // a long Friday night: over the need, the status headline
            week({2, 1, 2, 1, 2, 0, 0}, {100, 60, 100, 50, 100, 0, 0}, {60, 45, 80, 30, 70, 5, 0});
            v.mood = static_cast<uint8_t>(Mood::Status);
            v.tone = static_cast<uint8_t>(Tone::White);
            demoSet(v.head, sizeof(v.head), "4 OF 4");
            demoSet(v.line, sizeof(v.line), "Form +4 steady");
            v.energy = 97;
            v.energyShown = 1;
            v.energyUntil = 1440;
            v.bottom = static_cast<uint8_t>(BottomRow::Morning);
            v.morningUntil = 11 * 60;
            v.readiness = 88;
            v.asleepMin = 500;   // 8h20
            v.shortMin = -20;    // 20 minutes over an 8 hour need
            break;
        }
        default: {  // the week closed
            week({2, 1, 2, 1, 2, 1, 1}, {100, 60, 100, 50, 100, 70, 55}, {60, 45, 80, 30, 70, 20, 40});
            v.trained = 1;
            v.mood = static_cast<uint8_t>(Mood::WeekClosed);
            v.tone = static_cast<uint8_t>(Tone::Yellow);
            demoSet(v.head, sizeof(v.head), "WEEK COMPLETE");
            demoSet(v.line, sizeof(v.line), "5-week streak");
            break;
        }
    }
    return v;
}

} // namespace HybridClock

#endif // HYBRID_CLOCK_DEMO_HPP
