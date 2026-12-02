#include <gtest/gtest.h>

#include "FaceFixtures.hpp"
#include "WeekGrades.hpp"

using namespace HybridClock;
using HybridXLink::Sport;
using XTraining::Kind;
using XTraining::TodayStatus;

namespace
{
// Fitness 30.00: high 90 points, low 8.
const Thresholds kT = thresholds(3000, FaceConfig());

FaceView grade(int32_t today, const HybridXLink::Entry* e, size_t n, const DayHistory& h = DayHistory(),
               const XTraining::TodayData* plan = nullptr)
{
    FaceView v;
    gradeWeek(v, today, e, n, FaceConfig(), kT, h, plan);
    return v;
}
} // namespace

TEST(WeekGrades, ThresholdsAreWhatTheseTestsAssume)
{
    EXPECT_EQ(kT.high, 90u);
    EXPECT_EQ(kT.low, 8u);
}

TEST(WeekGrades, GradesTheDaysSoFar)
{
    HybridXLink::Entry e[] = {
        Fx::session(Fx::kMon, Sport::Strength, 60, 40),   // the gym floor makes it 90: high
        Fx::session(Fx::kTue, Sport::Run, 40, 30),        // 30 of 90: low, a third
        Fx::session(Fx::kWed, Sport::Run, 10, 5),         // below low: none
    };
    const FaceView v = grade(Fx::kWed, e, 3);
    EXPECT_EQ(v.level[0], static_cast<uint8_t>(Level::High));
    EXPECT_EQ(v.fill[0], 100);
    EXPECT_EQ(v.level[1], static_cast<uint8_t>(Level::Low));
    EXPECT_EQ(v.fill[1], 33);
    EXPECT_EQ(v.level[2], static_cast<uint8_t>(Level::None));
    EXPECT_EQ(v.fill[2], 0);
}

TEST(WeekGrades, TodayCountsAsFarAsItHasGone)
{
    HybridXLink::Entry e[] = {Fx::session(Fx::kWed, Sport::Run, 50, 95)};
    const FaceView v = grade(Fx::kWed, e, 1);
    EXPECT_EQ(v.level[2], static_cast<uint8_t>(Level::High));
}

TEST(WeekGrades, TheFutureIsBlankWhateverTheFilesSay)
{
    HybridXLink::Entry e[] = {Fx::session(Fx::kFri, Sport::Run, 50, 95)};   // a clock that was set wrongly
    const FaceView v = grade(Fx::kWed, e, 1);
    for (int i = 3; i < 7; ++i) {
        EXPECT_EQ(v.level[i], 0) << i;
        EXPECT_EQ(v.fill[i], 0) << i;
        EXPECT_EQ(v.move[i], 0) << i;
    }
}

TEST(WeekGrades, OnlyThisWeekIsGraded)
{
    HybridXLink::Entry e[] = {Fx::session(Fx::kMon - 1, Sport::Run, 50, 95),     // last Sunday
                              Fx::session(Fx::kMon + 7, Sport::Run, 50, 95)};    // next Monday
    const FaceView v = grade(Fx::kSun, e, 2);
    for (int i = 0; i < 7; ++i) {
        EXPECT_EQ(v.level[i], 0) << i;
    }
}

TEST(WeekGrades, SundayLooksBackSixDays)
{
    HybridXLink::Entry e[] = {Fx::session(Fx::kMon, Sport::Run, 50, 95)};
    const FaceView v = grade(Fx::kSun, e, 1);
    EXPECT_EQ(v.level[0], static_cast<uint8_t>(Level::High));
}

TEST(WeekGrades, TheMovementHairlineFollowsTheWatchsOwnDays)
{
    DayHistory h;
    h.onSensors(Fx::kMon, 0, 30);
    h.onSensors(Fx::kTue, 0, 60);
    h.onSensors(Fx::kWed, 0, 15);
    const FaceView v = grade(Fx::kWed, nullptr, 0, h);
    EXPECT_EQ(v.move[0], 50);
    EXPECT_EQ(v.move[1], 100);
    EXPECT_EQ(v.move[2], 25);
    EXPECT_EQ(v.move[3], 0);
}

TEST(WeekGrades, AFutureSessionInThePlanIsMarked)
{
    XTraining::TodayData p = Fx::planFile();
    Fx::addDay(p, Fx::kTue, Kind::Easy, TodayStatus::Done, "30 min", "5:30/km");
    Fx::addDay(p, Fx::kWed, Kind::Tempo, TodayStatus::ToCome, "20 min", "4:16/km");   // today, still to come
    Fx::addDay(p, Fx::kThu, Kind::Rest, TodayStatus::ToCome);
    Fx::addDay(p, Fx::kFri, Kind::Easy, TodayStatus::ToCome, "30 min", "5:30/km");
    Fx::addDay(p, Fx::kSat, Kind::Easy, TodayStatus::Skipped, "30 min", "5:30/km");
    Fx::addDay(p, Fx::kSun, Kind::Long, TodayStatus::ToCome, "70 min", "5:40/km");
    const FaceView v = grade(Fx::kWed, nullptr, 0, DayHistory(), &p);
    EXPECT_EQ(v.planned, (1u << 2) | (1u << 4) | (1u << 6));   // Wednesday, Friday, Sunday
}

TEST(WeekGrades, ADoneSessionTodayIsNotStillPlanned)
{
    XTraining::TodayData p = Fx::planFile();
    Fx::addDay(p, Fx::kWed, Kind::Tempo, TodayStatus::Done, "20 min", "4:16/km");
    EXPECT_EQ(grade(Fx::kWed, nullptr, 0, DayHistory(), &p).planned, 0);
}

TEST(WeekGrades, APausedPlanPlansNothingFromThePause)
{
    XTraining::TodayData p = Fx::planFile();
    Fx::addDay(p, Fx::kWed, Kind::Tempo, TodayStatus::ToCome, "20 min", "4:16/km");
    Fx::addDay(p, Fx::kFri, Kind::Easy, TodayStatus::ToCome, "30 min", "5:30/km");
    p.pausedFrom = XTraining::Ymd(HybridClock::yyyymmdd(Fx::kFri));
    EXPECT_EQ(grade(Fx::kWed, nullptr, 0, DayHistory(), &p).planned, 1u << 2);
}

TEST(WeekGrades, NoPlanPlansNothing)
{
    EXPECT_EQ(grade(Fx::kWed, nullptr, 0).planned, 0);
    XTraining::TodayData none = Fx::planFile(0);   // the file says there is no plan
    Fx::addDay(none, Fx::kFri, Kind::Easy, TodayStatus::ToCome, "30 min", "5:30/km");
    EXPECT_EQ(grade(Fx::kWed, nullptr, 0, DayHistory(), &none).planned, 0);
}

TEST(WeekGrades, GradedDaysAlwaysHaveALength)
{
    // the same contract the demo's tests hold: none has no bar, anything else has one
    for (uint16_t load = 0; load <= 200; load += 3) {
        HybridXLink::Entry e[] = {Fx::session(Fx::kMon, Sport::Run, 40, load)};
        const FaceView v = grade(Fx::kTue, e, 1);
        EXPECT_EQ(v.level[0] == 0, v.fill[0] == 0) << load;
        EXPECT_LE(v.fill[0], 100) << load;
    }
}
