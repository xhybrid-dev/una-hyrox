// Battery saver's schedule (HeartPlan.hpp).
#include <gtest/gtest.h>

#include "HeartPlan.hpp"

using namespace XEnergy;

namespace
{
Minute armMinute(uint16_t stepX10)
{
    Minute m;
    m.flags = kFlagHasMotion;
    m.maxStepX10 = stepX10;
    m.changeX10 = static_cast<uint16_t>(stepX10 * 4);
    return m;
}
} // namespace

TEST(HeartPlan, OffMeansEverySecond)
{
    HeartPlan p;
    for (uint16_t t = 0; t < 1440; ++t) {
        EXPECT_TRUE(p.heartOn(false, t)) << t;
    }
}

TEST(HeartPlan, OneMinuteInFiveByDayOnly)
{
    HeartPlan p;
    int on = 0;
    for (uint16_t t = 10 * 60; t < 20 * 60; ++t) {
        on += p.heartOn(true, t) ? 1 : 0;
    }
    EXPECT_EQ(on, 120);   // ten hours, one minute in five
    EXPECT_TRUE(p.heartOn(true, 9 * 60 + 59));
    EXPECT_TRUE(p.heartOn(true, 20 * 60));
    EXPECT_TRUE(p.heartOn(true, 3 * 60 + 1));   // at night, always
}

TEST(HeartPlan, StillnessHoldsItOnAndMovingLetsItGo)
{
    HeartPlan p;
    const uint16_t t = 14 * 60 + 1;   // not a fifth minute
    EXPECT_FALSE(p.heartOn(true, t));
    for (int i = 0; i < 4; ++i) {
        p.observe(armMinute(20));
    }
    EXPECT_FALSE(p.heartOn(true, t));   // four still minutes: not yet
    p.observe(armMinute(20));
    EXPECT_TRUE(p.heartOn(true, t));    // five: a nap or rest may be starting
    p.observe(armMinute(300));
    p.observe(armMinute(300));
    Minute none;                         // no movement data changes nothing
    p.observe(none);
    EXPECT_TRUE(p.heartOn(true, t));    // two moving minutes: still held
    p.observe(armMinute(300));
    EXPECT_FALSE(p.heartOn(true, t));   // three: back to one in five
    EXPECT_FALSE(p.holding());
}
