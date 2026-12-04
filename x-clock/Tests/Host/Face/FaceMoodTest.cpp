#include <gtest/gtest.h>

#include <cstring>

#include "FaceFixtures.hpp"
#include "FaceMood.hpp"

using namespace HybridClock;
using XTraining::Kind;
using XTraining::TodayFile::State;
using XTraining::TodayStatus;

namespace
{
// A quiet Wednesday morning with a session already behind the week, so no rule fires until a test sets one up.
MoodContext quiet()
{
    MoodContext c;
    c.clockValid   = true;
    c.hour         = 10;
    c.wday         = 2;
    c.anySessions  = true;
    c.streak       = Fx::streakLine(1, 4);
    c.zone         = FormZone::Steady;
    return c;
}

XTraining::TodayDay row(Kind k, const char* what, const char* pace, XTraining::Ymd date = 20261202)
{
    XTraining::TodayDay d;
    d.date = date;
    d.kind = k;
    std::snprintf(d.what, sizeof(d.what), "%s", what);
    std::snprintf(d.pace, sizeof(d.pace), "%s", pace);
    return d;
}
} // namespace

TEST(FaceMood, AStatusWhenNothingElseFires)
{
    // Jon, 2 December: without a plan the face still says something from the data there is.
    MoodResult r = decideMood(quiet());
    EXPECT_EQ(r.mood, Mood::Status);
    EXPECT_STREQ(r.head, "1 OF 4");
    EXPECT_STREQ(r.line, "this week");   // Streak has saved no load window: no form to say
    EXPECT_EQ(r.tone, Tone::White);

    MoodContext c = quiet();
    c.hasForm      = true;
    c.formWord     = Streak::FormWord::Steady;
    c.form         = 3;
    c.historyDays  = 40;
    r = decideMood(c);
    EXPECT_STREQ(r.head, "1 OF 4");
    EXPECT_STREQ(r.line, "Form +3 steady");
    c.formWord = Streak::FormWord::Building;
    c.form     = -18;
    c.zone     = FormZone::Building;
    EXPECT_STREQ(decideMood(c).line, "Form -18 building");
    c.formWord    = Streak::FormWord::Learning;
    c.zone        = FormZone::Unknown;
    c.historyDays = 5;
    EXPECT_STREQ(decideMood(c).line, "Learning: day 5 of 14");
}

TEST(FaceMood, TheStatusWithAGoalChangePendingOrNoStreak)
{
    MoodContext c = quiet();
    c.streak = Fx::streakLine(2, 0);   // a goal change waits: no target to count against
    EXPECT_STREQ(decideMood(c).head, "2 THIS WEEK");

    c = quiet();
    c.streak.show  = false;            // Streak not installed: the apps' own files count
    c.weekSessions = 3;
    MoodResult r = decideMood(c);
    EXPECT_EQ(r.mood, Mood::Status);
    EXPECT_STREQ(r.head, "3 SESSIONS");
    EXPECT_STREQ(r.line, "this week");
    c.weekSessions = 1;
    EXPECT_STREQ(decideMood(c).head, "1 SESSION");
    c.weekSessions = 0;                // nothing this week and nothing to count with: nothing to say
    EXPECT_EQ(decideMood(c).mood, Mood::Silent);
}

TEST(FaceMood, TheNightIsSilentWhateverElseIsTrue)
{
    for (uint8_t hour : {22, 23, 0, 3, 5}) {
        MoodContext c = quiet();
        c.hour         = hour;
        c.charging     = true;
        c.battery      = 5;
        c.trainedToday = true;
        c.zone         = FormZone::EaseOff;
        c.raceDays     = 2;
        EXPECT_EQ(decideMood(c).mood, Mood::Silent) << int(hour);
    }
    MoodContext day = quiet();
    day.charging = true;
    for (uint8_t hour : {6, 12, 21}) {
        day.hour = hour;
        EXPECT_NE(decideMood(day).mood, Mood::Silent) << int(hour);
    }
}

TEST(FaceMood, ChargingAndALowBattery)
{
    MoodContext c = quiet();
    c.charging = true;
    c.battery  = 78;
    MoodResult r = decideMood(c);
    EXPECT_EQ(r.mood, Mood::Charging);
    EXPECT_STREQ(r.head, "CHARGING");
    EXPECT_STREQ(r.line, "78%");
    EXPECT_EQ(r.tone, Tone::Green);

    c.battery = 255;   // not known: still charging, no number
    r = decideMood(c);
    EXPECT_EQ(r.mood, Mood::Charging);
    EXPECT_STREQ(r.line, "");

    c = quiet();
    c.battery = 15;
    r = decideMood(c);
    EXPECT_EQ(r.mood, Mood::LowBattery);
    EXPECT_STREQ(r.head, "LOW BATTERY");
    EXPECT_STREQ(r.line, "15%");
    c.battery = 16;
    EXPECT_EQ(decideMood(c).mood, Mood::Status);
    c.battery = 255;
    EXPECT_EQ(decideMood(c).mood, Mood::Status);
}

TEST(FaceMood, ARaceInTheWeek)
{
    MoodContext c = quiet();
    c.raceDays = 5;
    MoodResult r = decideMood(c);
    EXPECT_EQ(r.mood, Mood::RaceWindow);
    EXPECT_STREQ(r.head, "5 DAYS OUT");
    EXPECT_STREQ(r.line, "Keep it easy.");
    c.raceDays = 1;
    EXPECT_STREQ(decideMood(c).head, "1 DAY OUT");
    c.raceDays = 0;
    r = decideMood(c);
    EXPECT_STREQ(r.head, "RACE DAY");
    EXPECT_STREQ(r.line, "Go and enjoy it.");
    c.raceDays = 8;
    EXPECT_EQ(decideMood(c).mood, Mood::Status);
    c.raceDays = -1;
    EXPECT_EQ(decideMood(c).mood, Mood::Status);
}

TEST(FaceMood, ARaceWeekShowsTheSessionDue)
{
    MoodContext c = quiet();
    c.raceDays = 3;
    const XTraining::TodayDay d = row(Kind::Easy, "20 min", "5:30/km");
    c.planState = State::Session;
    c.planToday = &d;
    EXPECT_STREQ(decideMood(c).line, "20 min 5:30/km");
}

TEST(FaceMood, EaseOffLooksAfterTheBody)
{
    MoodContext c = quiet();
    c.zone = FormZone::EaseOff;
    const MoodResult r = decideMood(c);
    EXPECT_EQ(r.mood, Mood::EaseOff);
    EXPECT_STREQ(r.head, "WORK IS DONE");
    EXPECT_STREQ(r.line, "Focus on recovery");
    EXPECT_EQ(r.tone, Tone::Orange);
}

TEST(FaceMood, TheEngineRose)
{
    MoodContext c = quiet();
    c.engineRose = true;
    c.engineDelta10 = 10;
    MoodResult r = decideMood(c);
    EXPECT_EQ(r.mood, Mood::Engine);
    EXPECT_STREQ(r.head, "ENGINE +1.0");
    EXPECT_STREQ(r.line, "VO2max, from X Run");
    c.engineDelta10 = 7;
    EXPECT_STREQ(decideMood(c).head, "ENGINE +0.7");
    c.engineDelta10 = 400;   // a ridiculous figure is held to two digits
    EXPECT_STREQ(decideMood(c).head, "ENGINE +9.9");
    c.engineDelta10 = 0;
    EXPECT_EQ(decideMood(c).mood, Mood::Status);
}

TEST(FaceMood, TheWeekClosed)
{
    MoodContext c = quiet();
    c.streak = Fx::streakLine(4, 4, true, 5);
    MoodResult r = decideMood(c);
    EXPECT_EQ(r.mood, Mood::WeekClosed);
    EXPECT_STREQ(r.head, "WEEK COMPLETE");
    EXPECT_STREQ(r.line, "5-week streak");
    c.streak = Fx::streakLine(5, 4);   // beyond the target, no streak yet
    EXPECT_STREQ(decideMood(c).line, "5 of 4 this week");
    c.streak = Fx::streakLine(3, 4);
    EXPECT_NE(decideMood(c).mood, Mood::WeekClosed);
    c.streak = Fx::streakLine(2, 0);   // a goal change waits: no target to close
    EXPECT_NE(decideMood(c).mood, Mood::WeekClosed);
}

TEST(FaceMood, DoneToday)
{
    MoodContext c = quiet();
    c.trainedToday = true;
    c.streak = Fx::streakLine(3, 4, true, 8);
    const MoodResult r = decideMood(c);
    EXPECT_EQ(r.mood, Mood::Done);
    EXPECT_STREQ(r.head, "DONE");
    EXPECT_STREQ(r.line, "3 of 4 this week");
    EXPECT_EQ(r.tone, Tone::Yellow);
    c.streak.show = false;   // Streak not installed
    EXPECT_STREQ(decideMood(c).line, "Session logged.");
}

TEST(FaceMood, ThePlanForToday)
{
    MoodContext c = quiet();
    const XTraining::TodayDay d = row(Kind::Tempo, "20 min", "4:16/km");
    c.planState = State::Session;
    c.planToday = &d;
    MoodResult r = decideMood(c);
    EXPECT_EQ(r.mood, Mood::PlanToday);
    EXPECT_STREQ(r.head, "TEMPO");
    EXPECT_STREQ(r.line, "20 min 4:16/km");
    EXPECT_EQ(r.tone, Tone::White);

    c.hour = 18;
    EXPECT_EQ(decideMood(c).mood, Mood::PlanToday);
    c.hour = 19;   // still not done at seven in the evening
    r = decideMood(c);
    EXPECT_EQ(r.mood, Mood::StillOn);
    EXPECT_STREQ(r.head, "STILL ON");
    EXPECT_STREQ(r.line, "20 min 4:16/km");
}

TEST(FaceMood, ADonePlanSpeaksNoMore)
{
    for (State s : {State::Done, State::Skipped, State::Paused, State::Complete, State::NoPlan, State::Stale,
                    State::NoFile, State::BeforeStart, State::ClockUnset}) {
        MoodContext c = quiet();
        c.planState = s;
        EXPECT_EQ(decideMood(c).mood, Mood::Status) << int(s);
    }
}

TEST(FaceMood, ARestDayNamesTheNextSession)
{
    MoodContext c = quiet();
    const XTraining::TodayDay next = row(Kind::Tempo, "20 min", "4:16/km", 20261203);   // Thursday
    c.planState = State::Rest;
    c.planNext  = &next;
    MoodResult r = decideMood(c);
    EXPECT_EQ(r.mood, Mood::RestUp);
    EXPECT_STREQ(r.head, "REST UP");
    EXPECT_STREQ(r.line, "Next: Thu Tempo");
    EXPECT_EQ(r.tone, Tone::Grey);
    c.planNext = nullptr;
    EXPECT_STREQ(decideMood(c).line, "Rest is training.");
}

TEST(FaceMood, SessionsToGoWhenTheyNeedAlmostEveryDayLeft)
{
    MoodContext c = quiet();   // Wednesday: five days left, today included
    c.streak = Fx::streakLine(0, 4);
    MoodResult r = decideMood(c);
    EXPECT_EQ(r.mood, Mood::ToGo);
    EXPECT_STREQ(r.head, "4 TO GO");
    EXPECT_STREQ(r.line, "5 days left this week");
    c.streak = Fx::streakLine(1, 4);   // three to go in five days: comfortable
    EXPECT_EQ(decideMood(c).mood, Mood::Status);
    c.streak = Fx::streakLine(0, 5);   // every day left
    EXPECT_STREQ(decideMood(c).head, "5 TO GO");
    c.streak = Fx::streakLine(0, 6);   // cannot be met: a miss never gets a word
    EXPECT_EQ(decideMood(c).mood, Mood::Status);
}

TEST(FaceMood, TheLastDayOfTheWeek)
{
    MoodContext c = quiet();
    c.wday   = 6;
    c.streak = Fx::streakLine(3, 4);
    MoodResult r = decideMood(c);
    EXPECT_EQ(r.mood, Mood::ToGo);
    EXPECT_STREQ(r.head, "1 TO GO");
    EXPECT_STREQ(r.line, "1 day left this week");
    c.streak = Fx::streakLine(1, 4);   // two needed, one day left: missed, no word
    EXPECT_EQ(decideMood(c).mood, Mood::Status);
}

TEST(FaceMood, APlanOutranksSessionsToGo)
{
    MoodContext c = quiet();
    c.streak = Fx::streakLine(0, 4);
    const XTraining::TodayDay d = row(Kind::Easy, "30 min", "5:30/km");
    c.planState = State::Session;
    c.planToday = &d;
    EXPECT_EQ(decideMood(c).mood, Mood::PlanToday);
}

TEST(FaceMood, FreshLegs)
{
    MoodContext c = quiet();
    c.zone = FormZone::Fresh;
    c.form = 12;
    MoodResult r = decideMood(c);
    EXPECT_EQ(r.mood, Mood::FreshLegs);
    EXPECT_STREQ(r.head, "FRESH LEGS");
    EXPECT_STREQ(r.line, "Form +12");
}

TEST(FaceMood, TheFirstXOfANewWatch)
{
    MoodContext c = quiet();
    c.anySessions = false;
    c.streak = Fx::streakLine(0, 0);
    const MoodResult r = decideMood(c);
    EXPECT_EQ(r.mood, Mood::FirstX);
    EXPECT_STREQ(r.head, "FIRST X");
    c.streak.show = false;
    EXPECT_EQ(decideMood(c).mood, Mood::FirstX);
    c.anySessions = true;                 // sessions from earlier weeks, Streak absent, none this week: nothing to say
    EXPECT_EQ(decideMood(c).mood, Mood::Silent);
    c.streak = Fx::streakLine(1, 4);      // Streak is there: its count is the status
    EXPECT_EQ(decideMood(c).mood, Mood::Status);
    EXPECT_STREQ(decideMood(c).head, "1 OF 4");
}

TEST(FaceMood, WithoutADateOnlyTheWatchSpeaks)
{
    MoodContext c = quiet();
    c.clockValid = false;
    EXPECT_EQ(decideMood(c).mood, Mood::Silent);
    c.charging = true;
    c.battery  = 50;
    EXPECT_EQ(decideMood(c).mood, Mood::Charging);
    c.charging = false;
    c.battery  = 10;
    EXPECT_EQ(decideMood(c).mood, Mood::LowBattery);
}

TEST(FaceMood, TheOrderIsTheDecision)
{
    // Every rule on at once, then each taken away in turn: the next one speaks.
    const XTraining::TodayDay d = row(Kind::Tempo, "20 min", "4:16/km");
    MoodContext c = quiet();
    c.charging = true;  c.battery = 40;
    c.raceDays = 4;
    c.zone = FormZone::EaseOff;
    c.engineRose = true; c.engineDelta10 = 10;
    c.streak = Fx::streakLine(4, 4, true, 3);
    c.trainedToday = true;
    c.planState = State::Session; c.planToday = &d;

    EXPECT_EQ(decideMood(c).mood, Mood::Charging);
    c.charging = false;      EXPECT_EQ(decideMood(c).mood, Mood::RaceWindow);
    c.raceDays = -1;         EXPECT_EQ(decideMood(c).mood, Mood::PlanToday);   // what X Training has due beats everything below
    c.planState = State::NoFile; c.planToday = nullptr;
                             EXPECT_EQ(decideMood(c).mood, Mood::EaseOff);
    c.zone = FormZone::Steady; EXPECT_EQ(decideMood(c).mood, Mood::Engine);
    c.engineRose = false;    EXPECT_EQ(decideMood(c).mood, Mood::WeekClosed);
    c.streak = Fx::streakLine(3, 4);   EXPECT_EQ(decideMood(c).mood, Mood::Done);
    c.trainedToday = false;  EXPECT_EQ(decideMood(c).mood, Mood::Status);
}

TEST(FaceMood, ThePlanDueTodayOutranksEaseOff)
{
    // Jon, 2 December: the plan said a threshold run and the face said EASE OFF (now WORK IS DONE). The plan wins; the form band still
    // shows the fatigue, and without a plan session due, the ease-off word speaks.
    MoodContext c = quiet();
    c.zone = FormZone::EaseOff;
    const XTraining::TodayDay d = row(Kind::Tempo, "20 min", "4:16/km");
    c.planState = State::Session;
    c.planToday = &d;
    MoodResult r = decideMood(c);
    EXPECT_EQ(r.mood, Mood::PlanToday);
    EXPECT_STREQ(r.head, "TEMPO");
    EXPECT_STREQ(r.line, "20 min 4:16/km");

    c.planState = State::Done;           // done: the plan has nothing due
    c.planToday = &d;
    EXPECT_EQ(decideMood(c).mood, Mood::EaseOff);
    c.planState = State::Rest;
    c.planToday = nullptr;
    EXPECT_EQ(decideMood(c).mood, Mood::EaseOff);   // even a rest day: fatigue is the more useful word
    c.planState = State::NoFile;                    // X Training not installed
    EXPECT_EQ(decideMood(c).mood, Mood::EaseOff);
}

TEST(FaceMood, ThePlanDueTodayOutranksTheWeeksGoodNews)
{
    const XTraining::TodayDay d = row(Kind::Intervals, "4 x 4 min", "4:18/km");
    MoodContext c = quiet();
    c.planState = State::Session;
    c.planToday = &d;
    c.streak = Fx::streakLine(4, 4, true, 3);   // the week is closed
    c.trainedToday = true;                      // and a gym session counted
    c.engineRose = true;
    c.engineDelta10 = 10;
    EXPECT_EQ(decideMood(c).mood, Mood::PlanToday);
    EXPECT_STREQ(decideMood(c).head, "INTERVALS");
}

TEST(FaceMood, AMissedDayNeverGetsAWord)
{
    // Monday evening, nothing done yet, a session planned for yesterday that was missed: the plan's file says
    // nothing about it today, and there is no rule that would.
    MoodContext c = quiet();
    c.wday   = 0;
    c.hour   = 20;
    c.streak = Fx::streakLine(0, 4);
    c.planState = State::Skipped;
    const MoodResult r = decideMood(c);
    EXPECT_NE(r.mood, Mood::StillOn);
    EXPECT_NE(r.mood, Mood::ToGo);   // four needed in seven days: comfortable
}

TEST(FaceMood, EveryHeadlineAndLineFitsItsBox)
{
    // The widest plan row the file can hold, with every kind of session.
    for (uint8_t k = 0; k < XTraining::kKindCount; ++k) {
        const Kind kind = static_cast<Kind>(k);
        EXPECT_LT(std::strlen(kindHead(kind)), static_cast<size_t>(kHeadChars)) << int(k);
        EXPECT_LE(std::strlen(kindHead(kind)), 13u) << int(k);
        const XTraining::TodayDay d = row(kind, "60 min, 15 fast", "5:30/km");
        MoodContext c = quiet();
        c.planState = State::Session;
        c.planToday = &d;
        const MoodResult r = decideMood(c);
        EXPECT_LT(std::strlen(r.head), static_cast<size_t>(kHeadChars)) << int(k);
        EXPECT_LT(std::strlen(r.line), static_cast<size_t>(kLineChars)) << int(k);

        const XTraining::TodayDay next = row(kind, "x", "", 20261207);
        MoodContext rest = quiet();
        rest.planState = State::Rest;
        rest.planNext  = &next;
        EXPECT_LT(std::strlen(decideMood(rest).line), static_cast<size_t>(kLineChars)) << int(k);
        EXPECT_LT(std::strlen(kindWord(kind)), 13u) << int(k);
    }
}

TEST(FaceMood, ALongPlanRowFallsBackToTheSessionAlone)
{
    char b[kLineChars];
    XTraining::TodayDay d = row(Kind::LongFinish, "60 min, 15 fast", "5:30/km");
    planLine(d, b, sizeof(b));
    EXPECT_STREQ(b, "60 min, 15 fast");             // 22 characters with its pace: over the line, the session alone
    d = row(Kind::Tempo, "20 min", "4:16/km");
    planLine(d, b, sizeof(b));
    EXPECT_STREQ(b, "20 min 4:16/km");
    d = row(Kind::Intervals, "10 x 400 m", "1:25/400");   // exactly 19
    planLine(d, b, sizeof(b));
    EXPECT_STREQ(b, "10 x 400 m 1:25/400");
    d = row(Kind::Intervals, "12 x 400 m rep", "1:25/400");  // 24
    planLine(d, b, sizeof(b));
    EXPECT_STREQ(b, "12 x 400 m rep");
    d = row(Kind::LongFinish, "100 min, 20 fast", "12:34/mi");
    planLine(d, b, sizeof(b));
    EXPECT_STREQ(b, "100 min, 20 fast");

    std::snprintf(d.what, sizeof(d.what), "%s", "1234567890123456789");
    std::snprintf(d.pace, sizeof(d.pace), "%s", "12345678901");
    planLine(d, b, sizeof(b));
    EXPECT_STREQ(b, "1234567890123456789");          // the pace does not fit: the session alone

    std::snprintf(d.pace, sizeof(d.pace), "%s", "");
    planLine(d, b, sizeof(b));
    EXPECT_STREQ(b, "1234567890123456789");
    planLine(d, nullptr, 0);                          // and no crash
}

TEST(FaceMood, WorstCaseTextOfEveryRule)
{
    MoodContext c = quiet();
    c.charging = true;
    c.battery  = 100;
    EXPECT_LT(std::strlen(decideMood(c).line), static_cast<size_t>(kLineChars));
    c = quiet();
    c.raceDays = 7;
    EXPECT_LT(std::strlen(decideMood(c).head), static_cast<size_t>(kHeadChars));
    c = quiet();
    c.streak = Fx::streakLine(255, 255, true, 65535);
    c.trainedToday = true;
    EXPECT_LT(std::strlen(decideMood(c).line), static_cast<size_t>(kLineChars));
    c = quiet();
    c.streak = Fx::streakLine(0, 7);
    c.wday = 0;
    const MoodResult r = decideMood(c);
    EXPECT_LT(std::strlen(r.head), static_cast<size_t>(kHeadChars));
    EXPECT_LT(std::strlen(r.line), static_cast<size_t>(kLineChars));
}
