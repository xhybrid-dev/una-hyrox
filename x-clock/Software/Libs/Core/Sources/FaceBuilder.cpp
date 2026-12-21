#include "FaceBuilder.hpp"

#include <cstring>

#include "ActivityScore.hpp"
#include "CivilDate.hpp"
#include "FaceClock.hpp"
#include "FormBand.hpp"
#include "WeekGrades.hpp"

namespace HybridClock
{

namespace
{

/// A session counts for today's X as Streak would count it: long enough, and of the goal's kind.
bool countsToday(const HybridXLink::Entry* e, size_t n, int32_t today, uint8_t minMinutes, uint8_t scope)
{
    for (size_t i = 0; i < n; ++i) {
        if (localDay(e[i]) != today) {
            continue;
        }
        if (e[i].durationSec < static_cast<uint32_t>(minMinutes) * 60u) {
            continue;
        }
        if (scope != HybridXLink::kScopeAny && HybridXLink::kindCode(e[i].sport) != scope) {
            continue;
        }
        return true;
    }
    return false;
}

void trendFrom(FaceView& v, const RunVo2::Glance::View& g)
{
    v.trendCount = 0;
    const uint8_t n = g.count < kTrendMax ? g.count : kTrendMax;
    if (n == 0) {
        return;
    }
    const uint8_t first = static_cast<uint8_t>(g.count - n);
    uint16_t lo = 0xFFFF, hi = 0;
    for (uint8_t i = 0; i < n; ++i) {
        const uint16_t p = g.trend[first + i];
        lo = p < lo ? p : lo;
        hi = p > hi ? p : hi;
    }
    for (uint8_t i = 0; i < n; ++i) {
        const uint16_t p = g.trend[first + i];
        v.trend[i] = (hi == lo) ? 11 : static_cast<uint8_t>(2u + (static_cast<uint32_t>(p - lo) * 18u) / (hi - lo));
    }
    v.trendCount = n;
}

} // namespace

uint16_t morningEnd(uint16_t wakeMinute, uint8_t morningHour)
{
    uint32_t end = static_cast<uint32_t>(morningHour) * 60u;
    const uint32_t afterWake = static_cast<uint32_t>(wakeMinute) + kMorningAfterWakeMin;
    if (afterWake > end) {
        end = afterWake;
    }
    const uint32_t last = static_cast<uint32_t>(kMorningLastHour) * 60u;
    return static_cast<uint16_t>(end > last ? last : end);
}

namespace
{

/// X Energy's figures (F5): the gauge, the morning row and what the voice needs. Nothing from a file that is absent
/// or no longer fresh, so a watch without X Energy (or with X Energy stopped) shows the face as before.
void energyFrom(FaceView& v, MoodContext& m, const FaceInputs& in, int32_t today)
{
    if (in.energy == nullptr || !HybridXLink::energyFresh(*in.energy, in.nowUtc)) {
        return;
    }
    const HybridXLink::EnergyNow& e = *in.energy;
    const uint16_t nowMin = static_cast<uint16_t>(in.clock.hour * 60u + in.clock.minute);

    const uint8_t points = HybridXLink::energyPoints(e.energyX10);
    const bool    shown  = HybridXLink::energyLevelShown(e.state, e.charging);
    v.energy      = points;
    v.energyShown = shown ? 1 : 0;
    // How long the file stays fresh, so the GUI can drop the gauge by its own clock if the service dies.
    const uint32_t age  = e.utc > in.nowUtc ? 0u : in.nowUtc - e.utc;
    const uint32_t left = age >= HybridXLink::kEnergyNowMaxAgeSec ? 0u : (HybridXLink::kEnergyNowMaxAgeSec - age) / 60u;
    const uint32_t until = static_cast<uint32_t>(nowMin) + left;
    v.energyUntil = static_cast<uint16_t>(until > 1440u ? 1440u : until);

    m.energy   = shown ? points : kNoByte;
    m.sleeping = e.state == static_cast<uint8_t>(HybridXLink::EnergyState::Asleep) ||
                 e.state == static_cast<uint8_t>(HybridXLink::EnergyState::AwakeInNight) ||
                 e.state == static_cast<uint8_t>(HybridXLink::EnergyState::Nap);

    // The morning row: last night (the evening before today), from waking to its end, while awake.
    if (!e.hasNight || e.nightDay != today - 1 || e.asleepMin == 0 || m.sleeping) {
        return;
    }
    const uint16_t end = morningEnd(e.wakeMinute, in.cfg.morningHour);
    if (nowMin < e.wakeMinute || nowMin >= end) {
        return;
    }
    v.bottom       = static_cast<uint8_t>(BottomRow::Morning);
    v.morningUntil = end;
    v.asleepMin    = e.asleepMin;
    if (e.hasReadiness && e.readinessDay == today && e.readiness <= 100) {
        v.readiness = e.readiness;
    }
    if (e.needMin != 0) {
        v.shortMin = static_cast<int16_t>(static_cast<int32_t>(e.needMin) - static_cast<int32_t>(e.asleepMin));
    }
}

} // namespace

FaceView buildFace(const FaceInputs& in)
{
    FaceView v;
    v.battery  = in.battery;
    v.charging = in.charging ? 1 : 0;

    MoodContext m;
    m.clockValid = in.clock.valid != 0;
    m.charging   = in.charging;
    m.battery    = in.battery;
    m.streak     = in.streak;

    // Form and fitness.
    const FormBand fb = formBandFor(in.hasFigures, in.figures);
    v.formZone   = static_cast<int8_t>(fb.zone);
    v.formMarker = fb.marker;
    m.zone       = fb.zone;
    m.form       = fb.form;
    m.hasForm    = in.hasFigures;
    m.formWord   = in.figures.word;
    m.historyDays = in.figures.historyDays;

    // VO2max.
    if (in.vo2Ok && in.vo2.hasData) {
        v.vo2x10 = static_cast<int16_t>(in.vo2.vo2x10);
        if (in.vo2.beforeX10 != 0) {
            v.vo2delta10 = static_cast<int16_t>(static_cast<int32_t>(in.vo2.vo2x10) - static_cast<int32_t>(in.vo2.beforeX10));
        }
        trendFrom(v, in.vo2);
        if (v.vo2delta10 > 0 && in.vo2AgeSec <= kEngineWindowSec) {
            m.engineRose    = true;
            m.engineDelta10 = v.vo2delta10;
        }
    }

    m.anySessions = in.entryCount > 0;

    if (!in.clock.valid) {
        // No date yet: no week, only the voice that needs none (the charger and the battery).
        v.today = -1;
        const MoodResult r = decideMood(m);
        v.mood = static_cast<uint8_t>(r.mood);
        v.tone = static_cast<uint8_t>(r.tone);
        std::memcpy(v.head, r.head, sizeof(v.head));
        std::memcpy(v.line, r.line, sizeof(v.line));
        return v;
    }

    const int32_t today = in.clock.day;
    m.hour = in.clock.hour;
    m.wday = in.clock.wday;
    v.today = static_cast<int8_t>(in.clock.wday);
    v.night = isNight(in.clock.hour) ? 1 : 0;

    const Thresholds t = thresholds(in.hasFigures ? in.figures.fitnessX100 : 0, in.cfg);
    static const DayHistory kEmpty;
    gradeWeek(v, today, in.entries, in.entryCount, in.cfg, t, in.history != nullptr ? *in.history : kEmpty, in.plan);

    v.trained = countsToday(in.entries, in.entryCount, today, in.minMinutes, in.scope) ? 1 : 0;
    m.trainedToday = v.trained != 0;
    {
        // Sessions so far this week, for the status when Streak is not there to count them.
        const int32_t monday = today - weekdayOfDay(today);
        unsigned n = 0;
        for (size_t i = 0; i < in.entryCount; ++i) {
            const int32_t d = localDay(in.entries[i]);
            n += (d >= monday && d <= today) ? 1u : 0u;
        }
        m.weekSessions = static_cast<uint8_t>(n > 255u ? 255u : n);
    }

    // The plan.
    XTraining::TodayFile::Pick pick;
    if (in.plan != nullptr) {
        pick = XTraining::TodayFile::pick(in.plan, yyyymmdd(today));
        if (in.plan->plan != 0 && in.plan->pausedFrom == 0 && XTraining::Date::valid(in.plan->end)) {
            const int32_t endDay = daysFromCivil(XTraining::Date::year(in.plan->end),
                                                 static_cast<uint32_t>(XTraining::Date::month(in.plan->end)),
                                                 static_cast<uint32_t>(XTraining::Date::day(in.plan->end)));
            const int32_t days = endDay - today;
            if (days >= 0 && days <= kRaceWindowDays) {
                m.raceDays = static_cast<int16_t>(days);
            }
        }
    }
    m.planState = pick.state;
    m.planToday = pick.today;
    m.planNext  = pick.next;

    energyFrom(v, m, in, today);

    const MoodResult r = decideMood(m);
    v.mood = static_cast<uint8_t>(r.mood);
    v.tone = static_cast<uint8_t>(r.tone);
    std::memcpy(v.head, r.head, sizeof(v.head));
    std::memcpy(v.line, r.line, sizeof(v.line));
    return v;
}

bool vo2RunUtc(const char* text, size_t len, uint32_t& utc)
{
    utc = 0;
    static const char kKey[] = "\"utc\":";
    const size_t kn = sizeof(kKey) - 1;
    if (text == nullptr || len < kn + 1) {
        return false;
    }
    for (size_t i = 0; i + kn < len; ++i) {
        if (std::memcmp(text + i, kKey, kn) != 0) {
            continue;
        }
        size_t k = i + kn;
        uint64_t v = 0;
        bool any = false;
        for (; k < len && text[k] >= '0' && text[k] <= '9'; ++k) {
            v = v * 10u + static_cast<uint64_t>(text[k] - '0');
            any = true;
            if (v > 0xFFFFFFFFull) {
                return false;
            }
        }
        if (!any) {
            return false;
        }
        utc = static_cast<uint32_t>(v);
        return true;
    }
    return false;
}

uint32_t ageSeconds(uint32_t nowUtc, uint32_t thenUtc)
{
    if (nowUtc == 0 || thenUtc == 0 || thenUtc > nowUtc) {
        return kNever;
    }
    return nowUtc - thenUtc;
}

} // namespace HybridClock
