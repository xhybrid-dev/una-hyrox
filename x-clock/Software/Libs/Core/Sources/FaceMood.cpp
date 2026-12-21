#include "FaceMood.hpp"

#include <cstdio>
#include <cstring>

#include "CivilDate.hpp"
#include "FaceClock.hpp"
#include "FaceText.hpp"
#include "LoadFormText.hpp"

namespace HybridClock
{

namespace
{

void setHead(MoodResult& r, const char* s)
{
    std::snprintf(r.head, sizeof(r.head), "%s", s);
}

void setLine(MoodResult& r, const char* s)
{
    std::snprintf(r.line, sizeof(r.line), "%s", s);
}

MoodResult speak(Mood m, Tone t, const char* head, const char* line)
{
    MoodResult r;
    r.mood = m;
    r.tone = t;
    setHead(r, head);
    setLine(r, line);
    return r;
}

/// The weekday (Monday 0) of a plan date, yyyymmdd.
uint8_t weekdayOfYmd(XTraining::Ymd d)
{
    const uint32_t y = d / 10000u, m = (d / 100u) % 100u, dd = d % 100u;
    return weekdayOfDay(daysFromCivil(static_cast<int32_t>(y), m, dd));
}

} // namespace

const char* moodName(Mood m)
{
    switch (m) {
        case Mood::Silent:     return "silent";
        case Mood::Charging:   return "charging";
        case Mood::LowBattery: return "low_battery";
        case Mood::RaceWindow: return "race";
        case Mood::EaseOff:    return "ease_off";
        case Mood::Engine:     return "engine";
        case Mood::WeekClosed: return "week_closed";
        case Mood::Done:       return "done";
        case Mood::PlanToday:  return "plan";
        case Mood::StillOn:    return "still_on";
        case Mood::RestUp:     return "rest_up";
        case Mood::ToGo:       return "to_go";
        case Mood::FreshLegs:  return "fresh_legs";
        case Mood::FirstX:     return "first_x";
        case Mood::Status:     return "status";
        case Mood::Rest:       return "rest";
    }
    return "?";
}

const char* kindHead(XTraining::Kind k)
{
    using K = XTraining::Kind;
    switch (k) {
        case K::Rest:         return "REST UP";
        case K::Easy:         return "EASY";
        case K::EasyStrides:  return "EASY STRIDES";
        case K::Long:         return "LONG RUN";
        case K::LongFinish:   return "LONG FINISH";
        case K::Tempo:        return "TEMPO";
        case K::Cruise:       return "CRUISE";
        case K::Intervals:    return "INTERVALS";
        case K::ThirtyThirty: return "30-30";
        case K::Hills:        return "HILLS";
        case K::Reps:         return "REPS";
        case K::Pace10k:      return "10K PACE";
        case K::PaceHalf:     return "HALF PACE";
        case K::TimeTrial5k:  return "5K TRIAL";
        case K::TimeTrial10k: return "10K TRIAL";
        case K::Shakeout:     return "SHAKEOUT";
        case K::Race:         return "RACE DAY";
    }
    return "TODAY";
}

const char* kindWord(XTraining::Kind k)
{
    using K = XTraining::Kind;
    switch (k) {
        case K::Rest:         return "Rest";
        case K::Easy:         return "Easy";
        case K::EasyStrides:  return "Strides";
        case K::Long:         return "Long run";
        case K::LongFinish:   return "Long finish";
        case K::Tempo:        return "Tempo";
        case K::Cruise:       return "Cruise";
        case K::Intervals:    return "Intervals";
        case K::ThirtyThirty: return "30-30";
        case K::Hills:        return "Hills";
        case K::Reps:         return "Reps";
        case K::Pace10k:      return "10K pace";
        case K::PaceHalf:     return "Half pace";
        case K::TimeTrial5k:  return "5K trial";
        case K::TimeTrial10k: return "10K trial";
        case K::Shakeout:     return "Shakeout";
        case K::Race:         return "Race";
    }
    return "Session";
}

void planLine(const XTraining::TodayDay& d, char* out, size_t cap)
{
    if (out == nullptr || cap == 0) {
        return;
    }
    // The session and its pace, if both fit the line (kPlanLineChars is what the audit measured to clear the disc
    // in Space Grotesk Medium 16); otherwise the session alone.
    const size_t limit = cap - 1 < kPlanLineChars ? cap - 1 : kPlanLineChars;
    const int both = d.pace[0] != '\0' ? std::snprintf(out, cap, "%s %s", d.what, d.pace) : std::snprintf(out, cap, "%s", d.what);
    if (both < 0 || static_cast<size_t>(both) > limit) {
        std::snprintf(out, cap, "%s", d.what);
    }
}

MoodResult decideMood(const MoodContext& c)
{
    char line[kLineChars];
    const bool planSession = c.planState == XTraining::TodayFile::State::Session && c.planToday != nullptr;

    // 1. The night: silent. Nothing here wakes the wearer's wrist with a word.
    if (c.clockValid && isNight(c.hour)) {
        return MoodResult();
    }

    // 2. Looking after the watch: on the charger, or nearly flat.
    if (c.charging) {
        if (c.battery <= 100) {
            std::snprintf(line, sizeof(line), "%u%%", static_cast<unsigned>(c.battery));
        } else {
            line[0] = '\0';
        }
        return speak(Mood::Charging, Tone::Green, "CHARGING", line);
    }
    if (c.battery <= kLowBattery) {
        std::snprintf(line, sizeof(line), "%u%%", static_cast<unsigned>(c.battery));
        return speak(Mood::LowBattery, Tone::Orange, "LOW BATTERY", line);
    }

    // Everything below is about a day and a week: without a date there is nothing to say.
    if (!c.clockValid) {
        return MoodResult();
    }

    // 3. A race (X Training's plan ends) within a week.
    if (c.raceDays >= 0 && c.raceDays <= kRaceWindowDays) {
        char head[kHeadChars];
        if (c.raceDays == 0) {
            std::snprintf(head, sizeof(head), "RACE DAY");
        } else {
            std::snprintf(head, sizeof(head), "%u DAY%s OUT", static_cast<unsigned>(c.raceDays), c.raceDays == 1 ? "" : "S");
        }
        if (planSession) {
            planLine(*c.planToday, line, sizeof(line));
        } else {
            std::snprintf(line, sizeof(line), "%s", c.raceDays == 0 ? "Go and enjoy it." : "Keep it easy.");
        }
        return speak(Mood::RaceWindow, Tone::Yellow, head, line);
    }

    // 4. A session due today in X Training's plan. It outranks everything below, even ease off: the plan has its own
    //    rules for fatigue, and the form band under it still shows where form stands.
    if (planSession) {
        planLine(*c.planToday, line, sizeof(line));
        if (c.hour >= kStillOnHour) {
            return speak(Mood::StillOn, Tone::Cyan, "STILL ON", line);
        }
        return speak(Mood::PlanToday, Tone::White, kindHead(c.planToday->kind), line);
    }

    // 4a. Looking after the body, today: X Energy says Energy is drained (under 20), and the wearer is awake.
    if (c.energy <= 100 && c.energy < kRestEnergy && !c.sleeping) {
        restLine(c.energy, line, sizeof(line));
        return speak(Mood::Rest, Tone::Orange, "TIME FOR REST", line);
    }

    // 5. Looking after the body: form well below fitness (and no plan session due to say otherwise).
    if (c.zone == FormZone::EaseOff) {
        return speak(Mood::EaseOff, Tone::Orange, "WORK IS DONE", "Focus on recovery");
    }

    // 6. The engine: X Run's VO2max rose in the last day.
    if (c.engineRose && c.engineDelta10 > 0) {
        char head[kHeadChars];
        const uint8_t d = static_cast<uint8_t>(c.engineDelta10 > 99 ? 99 : c.engineDelta10);   // "+9.9" at the most
        std::snprintf(head, sizeof(head), "ENGINE +%u.%u", static_cast<unsigned>(d / 10), static_cast<unsigned>(d % 10));
        return speak(Mood::Engine, Tone::Red, head, "VO2max, from X Run");
    }

    // 7. The week's target is met.
    if (c.streak.show && c.streak.target > 0 && c.streak.done >= c.streak.target) {
        char l1[kLineChars], l2[kLineChars];
        l1[0] = l2[0] = '\0';
        HybridXLink::formatStreakLine(c.streak, l1, sizeof(l1), l2, sizeof(l2));
        return speak(Mood::WeekClosed, Tone::Yellow, "WEEK COMPLETE", l2[0] != '\0' ? l2 : l1);
    }

    // 8. A session counted today.
    if (c.trainedToday) {
        char l1[kLineChars], l2[kLineChars];
        l1[0] = l2[0] = '\0';
        if (c.streak.show) {
            HybridXLink::formatStreakLine(c.streak, l1, sizeof(l1), l2, sizeof(l2));
        }
        return speak(Mood::Done, Tone::Yellow, "DONE", l1[0] != '\0' ? l1 : "Session logged.");
    }

    // 9. A rest day in the plan: say what is next.
    if (c.planState == XTraining::TodayFile::State::Rest) {
        if (c.planNext != nullptr) {
            std::snprintf(line, sizeof(line), "Next: %s %s", weekdayShort(weekdayOfYmd(c.planNext->date)), kindWord(c.planNext->kind));
        } else {
            std::snprintf(line, sizeof(line), "Rest is training.");
        }
        return speak(Mood::RestUp, Tone::Grey, "REST UP", line);
    }

    // 10. No plan, and the sessions left need almost every day left (a week that cannot be met gets no word).
    if (c.streak.show && c.streak.target > 0 && c.streak.done < c.streak.target) {
        const uint8_t  need8    = static_cast<uint8_t>(c.streak.target - c.streak.done);
        const unsigned need     = need8;
        const unsigned daysLeft = static_cast<unsigned>(7u - (c.wday % 7u));   // today included
        if (need <= daysLeft && need + 1u >= daysLeft) {
            char head[kHeadChars];
            std::snprintf(head, sizeof(head), "%u TO GO", need);
            std::snprintf(line, sizeof(line), "%u day%s left this week", daysLeft, daysLeft == 1 ? "" : "s");
            return speak(Mood::ToGo, Tone::White, head, line);
        }
    }

    // 11. Good news: form well above fitness.
    if (c.zone == FormZone::Fresh) {
        char n[8];
        std::snprintf(n, sizeof(n), "%s%d", c.form > 0 ? "+" : "", static_cast<int>(c.form));
        std::snprintf(line, sizeof(line), "Form %s", n);
        return speak(Mood::FreshLegs, Tone::Cyan, "FRESH LEGS", line);
    }

    // 12. A new watch with nothing yet.
    if (!c.anySessions && !(c.streak.show && c.streak.done > 0)) {
        return speak(Mood::FirstX, Tone::White, "FIRST X", "");
    }

    // 13. A status from whatever data there is, so the face has something to say without a plan: the week's count
    //     (Streak's, else the sessions in the apps' own files) and, underneath, where form stands.
    {
        char head[kHeadChars];
        head[0] = '\0';
        if (c.streak.show && c.streak.target > 0) {
            std::snprintf(head, sizeof(head), "%u OF %u", static_cast<unsigned>(c.streak.done), static_cast<unsigned>(c.streak.target));
        } else if (c.streak.show) {
            std::snprintf(head, sizeof(head), "%u THIS WEEK", static_cast<unsigned>(c.streak.done));
        } else if (c.weekSessions > 0) {
            std::snprintf(head, sizeof(head), "%u SESSION%s", static_cast<unsigned>(c.weekSessions), c.weekSessions == 1 ? "" : "S");
        }
        if (head[0] != '\0') {
            line[0] = '\0';
            if (c.hasForm) {
                Streak::formatFormLine(line, sizeof(line), c.form, c.formWord, c.historyDays);
            } else {
                std::snprintf(line, sizeof(line), "this week");
            }
            return speak(Mood::Status, Tone::White, head, line);
        }
    }

    return MoodResult();
}

} // namespace HybridClock
