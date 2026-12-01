#include <gtest/gtest.h>

#include "ActivityScore.hpp"
#include "FaceFixtures.hpp"

using namespace HybridClock;
using HybridXLink::Sport;

TEST(ActivityScore, ARunScoresItsHeartRateLoad)
{
    const FaceConfig cfg;
    EXPECT_EQ(sessionScore(Fx::session(Fx::kMon, Sport::Run, 45, 62), cfg), 62u);
    // a run with no load (no heart rate) scores nothing: the floor is for the gym only
    EXPECT_EQ(sessionScore(Fx::session(Fx::kMon, Sport::Run, 45, 0), cfg), 0u);
    EXPECT_EQ(sessionScore(Fx::session(Fx::kMon, Sport::Ride, 120, 0), cfg), 0u);
}

TEST(ActivityScore, TheGymFloorLiftsAnUnderstatedSession)
{
    const FaceConfig cfg;   // 1.5 a minute
    // Jon's Saturday: 97 minutes at an average of 91 bpm, load 58. The legs and back said otherwise.
    EXPECT_EQ(sessionScore(Fx::session(Fx::kSat, Sport::Strength, 97, 58), cfg), 146u);
    // a hard circuit whose heart-rate load is already higher keeps it
    EXPECT_EQ(sessionScore(Fx::session(Fx::kSat, Sport::Hybrid, 30, 120), cfg), 120u);
    EXPECT_EQ(sessionScore(Fx::session(Fx::kSat, Sport::Workout, 40, 10), cfg), 60u);
    EXPECT_TRUE(isGymSport(Sport::Strength));
    EXPECT_TRUE(isGymSport(Sport::Workout));
    EXPECT_TRUE(isGymSport(Sport::Hybrid));
    EXPECT_FALSE(isGymSport(Sport::Run));
    EXPECT_FALSE(isGymSport(Sport::Row));
}

TEST(ActivityScore, TheFloorIsAdjustable)
{
    FaceConfig cfg;
    cfg.floorX10 = 0;   // off
    EXPECT_EQ(sessionScore(Fx::session(Fx::kSat, Sport::Strength, 97, 58), cfg), 58u);
    cfg.floorX10 = 30;  // 3 a minute
    EXPECT_EQ(sessionScore(Fx::session(Fx::kSat, Sport::Strength, 60, 58), cfg), 180u);
}

TEST(ActivityScore, ADayIsTheSumOfItsSessionsAndNothingElse)
{
    const FaceConfig cfg;
    HybridXLink::Entry e[4] = {
        Fx::session(Fx::kMon, Sport::Run, 30, 40),
        Fx::session(Fx::kMon, Sport::Run, 20, 25),   // a second session the same day
        Fx::session(Fx::kTue, Sport::Run, 60, 90),
        Fx::session(Fx::kMon - 1, Sport::Run, 60, 70),
    };
    EXPECT_EQ(dayScore(e, 4, Fx::kMon, cfg), 65u);
    EXPECT_EQ(dayScore(e, 4, Fx::kTue, cfg), 90u);
    EXPECT_EQ(dayScore(e, 4, Fx::kWed, cfg), 0u);
    EXPECT_EQ(dayScore(nullptr, 0, Fx::kMon, cfg), 0u);
}

TEST(ActivityScore, TheDayIsTheLocalOne)
{
    // 23:30 local in UTC+1 is 22:30 UTC the same day: a late session belongs to the day the wearer lived it
    HybridXLink::Entry e = Fx::session(Fx::kMon, Sport::Run, 30, 40, 22 * 3600 + 30 * 60);
    e.tzOffsetMin = 60;
    EXPECT_EQ(localDay(e), Fx::kMon);
    // and 00:30 local in UTC+1 is the evening before in UTC, but the next local day
    HybridXLink::Entry f = Fx::session(Fx::kMon, Sport::Run, 30, 40, 23 * 3600 + 30 * 60);
    f.tzOffsetMin = 60;
    EXPECT_EQ(localDay(f), Fx::kTue);
}

TEST(ActivityScore, ThresholdsRiseWithFitness)
{
    const FaceConfig cfg;   // high 3.0 x, low 0.25 x
    Thresholds t = thresholds(4000, cfg);
    EXPECT_EQ(t.high, 120u);
    EXPECT_EQ(t.low, 10u);
    t = thresholds(6000, cfg);
    EXPECT_EQ(t.high, 180u);
    EXPECT_EQ(t.low, 15u);
}

TEST(ActivityScore, ANewWatchUsesTheFitnessFloor)
{
    const FaceConfig cfg;
    const Thresholds t = thresholds(0, cfg);     // no figure yet: 20.00
    EXPECT_EQ(t.high, 60u);
    EXPECT_EQ(t.low, 5u);
    EXPECT_EQ(thresholds(1500, cfg).high, 60u);  // below the floor counts as the floor
}

TEST(ActivityScore, ThresholdsAlwaysLeaveRoomForALowDay)
{
    FaceConfig cfg;
    cfg.lowX100  = 5;
    cfg.highX100 = 100;
    const Thresholds t = thresholds(0, cfg);
    EXPECT_GE(t.low, 1u);
    EXPECT_GT(t.high, t.low);
}

TEST(ActivityScore, GradesNoneLowHigh)
{
    const Thresholds t{10, 100};
    EXPECT_EQ(gradeDay(0, t).level, Level::None);
    EXPECT_EQ(gradeDay(0, t).fill, 0);
    EXPECT_EQ(gradeDay(9, t).level, Level::None);

    const Grade atLow = gradeDay(10, t);
    EXPECT_EQ(atLow.level, Level::Low);
    EXPECT_EQ(atLow.fill, kMinFill);   // a low day is always seen

    const Grade mid = gradeDay(55, t);
    EXPECT_EQ(mid.level, Level::Low);
    EXPECT_EQ(mid.fill, 55);

    const Grade nearHigh = gradeDay(99, t);
    EXPECT_EQ(nearHigh.level, Level::Low);
    EXPECT_EQ(nearHigh.fill, 99);      // a low day never looks full

    for (uint32_t s : {100u, 101u, 5000u}) {
        EXPECT_EQ(gradeDay(s, t).level, Level::High) << s;
        EXPECT_EQ(gradeDay(s, t).fill, 100) << s;
    }
}

TEST(ActivityScore, FillGrowsWithTheScore)
{
    const Thresholds t{10, 100};
    uint8_t last = 0;
    for (uint32_t s = 10; s <= 120; ++s) {
        const Grade g = gradeDay(s, t);
        EXPECT_GE(g.fill, last) << s;
        last = g.fill;
    }
}
