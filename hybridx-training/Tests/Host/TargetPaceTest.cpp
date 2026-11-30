// X Training: the target pace written into each record (TargetPace.hpp; NOTES "Target pace in the FIT file").

#include <gtest/gtest.h>

#include <memory>

#include "TargetPace.hpp"

using SDK::Workout::Program;
using SDK::Workout::Step;
using SDK::Workout::Target;
using XTraining::bandMiddleSecPerKm;
using XTraining::kTargetPaceNone;
using XTraining::programHasPaceTarget;
using XTraining::targetPaceSecPerKm;

namespace {
uint32_t mmps(uint32_t secPerKm) { return 1000000u / secPerKm; }   // as a band edge is stored

Step speedStep(uint32_t slowSecPerKm, uint32_t fastSecPerKm)
{
    Step s;
    s.target        = Target::Speed;
    s.speedLowMmps  = mmps(slowSecPerKm);
    s.speedHighMmps = mmps(fastSecPerKm);
    return s;
}
} // namespace

TEST(TargetPace, IntervalBandMiddle)
{
    // The 10K plan's week-5 intervals, 4:12-4:24 /km: the middle is 4:18.
    EXPECT_EQ(targetPaceSecPerKm(speedStep(264, 252)), 258);
}

TEST(TargetPace, EasyBandMiddleIsTheMeanOfThePaces)
{
    // Easy 5:27-6:08 /km (327-368 s): the mean of the paces, 347.5, half up (not the pace of the mean speed).
    EXPECT_EQ(targetPaceSecPerKm(speedStep(368, 327)), 348);
}

TEST(TargetPace, EqualEdges)
{
    EXPECT_EQ(bandMiddleSecPerKm(4000, 4000), 250);
    EXPECT_EQ(bandMiddleSecPerKm(3000, 3000), 333);
}

TEST(TargetPace, NoPaceTarget)
{
    Step open;
    EXPECT_EQ(targetPaceSecPerKm(open), kTargetPaceNone);

    Step hr;
    hr.target = Target::HeartRate;
    hr.hrLow  = 140;
    hr.hrHigh = 150;
    EXPECT_EQ(targetPaceSecPerKm(hr), kTargetPaceNone);
}

TEST(TargetPace, ZeroEdge)
{
    EXPECT_EQ(bandMiddleSecPerKm(0, 4000), kTargetPaceNone);
    EXPECT_EQ(bandMiddleSecPerKm(4000, 0), kTargetPaceNone);
}

TEST(TargetPace, VerySlowBandsSaturate)
{
    EXPECT_EQ(bandMiddleSecPerKm(16, 16), 62500);           // 17:21:40 /km, still fits
    EXPECT_EQ(bandMiddleSecPerKm(1, 1), kTargetPaceNone);   // 1,000,000 s/km does not
    EXPECT_EQ(bandMiddleSecPerKm(0xFFFFFFFFu, 0xFFFFFFFFu), 0);   // no overflow at the top
}

TEST(TargetPace, ProgramHasPaceTarget)
{
    auto p = std::make_unique<Program>();   // about 15 KB: never on the stack
    p->stepCount = 2;
    EXPECT_FALSE(programHasPaceTarget(*p));
    p->steps[1] = speedStep(264, 252);
    EXPECT_TRUE(programHasPaceTarget(*p));
    p->stepCount = 1;
    EXPECT_FALSE(programHasPaceTarget(*p));
}
