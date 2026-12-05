// X Energy's minute: angles, steps, heart rate tiers, temperature, flags.
#include <gtest/gtest.h>

#include "MinuteBuilder.hpp"

using namespace XEnergy;

namespace
{
constexpr float kG = 9.80665f;
}

TEST(MinuteBuilder, StillArmHasNoSteps)
{
    MinuteBuilder b;
    b.begin(1000, 20781, 600);
    for (uint32_t ms = 0; ms < 60000; ms += 100) {
        b.accel(ms, 0.0f, 0.0f, kG);
    }
    const Minute m = b.finish();
    EXPECT_TRUE(m.hasMotion());
    EXPECT_EQ(m.maxStepX10, 0);
    EXPECT_EQ(m.changeX10, 0);
    EXPECT_EQ(m.enmoX10, 0);
    EXPECT_TRUE(isStill(m));
    EXPECT_EQ(m.utc, 1000u);
    EXPECT_EQ(m.minuteOfDay, 600);
}

TEST(MinuteBuilder, StepsAcrossBucketsAndMinutes)
{
    MinuteBuilder b;
    b.begin(0, 0, 0);
    // Face up for 30 s, then 45 degrees: one step of 45.
    for (uint32_t ms = 0; ms < 60000; ms += 100) {
        if (ms < 30000) {
            b.accel(ms, 0.0f, 0.0f, kG);
        } else {
            b.accel(ms, 6.934f, 0.0f, 6.934f);
        }
    }
    Minute m = b.finish();
    EXPECT_EQ(m.maxStepX10, 450);
    EXPECT_EQ(m.changeX10, 450);
    EXPECT_FALSE(isStill(m));

    // The next minute starts face up again: the step from the carried angle counts.
    b.begin(60, 0, 1);
    for (uint32_t ms = 0; ms < 5000; ms += 100) {
        b.accel(ms, 0.0f, 0.0f, kG);
    }
    m = b.finish();
    EXPECT_EQ(m.maxStepX10, 450);

    // After resetAll nothing carries.
    b.resetAll();
    b.begin(120, 0, 2);
    for (uint32_t ms = 0; ms < 5000; ms += 100) {
        b.accel(ms, 0.0f, 0.0f, kG);
    }
    EXPECT_EQ(b.finish().maxStepX10, 0);
}

TEST(MinuteBuilder, NoAccelerometerMeansNoMotion)
{
    MinuteBuilder b;
    b.begin(0, 0, 0);
    b.heart(60.0f, 3.0f);
    const Minute m = b.finish();
    EXPECT_FALSE(m.hasMotion());
    EXPECT_EQ(m.maxStepX10, kNone16);
    EXPECT_FALSE(isStill(m));
}

TEST(MinuteBuilder, HeartRateTiers)
{
    MinuteBuilder b;
    b.begin(0, 0, 0);
    b.heart(50.0f, 3.0f);
    b.heart(54.0f, 2.0f);
    b.heart(70.0f, 1.0f);    // any tier only
    b.heart(90.0f, 0.0f);    // rejected
    b.heart(15.0f, 3.0f);    // rejected
    const Minute m = b.finish();
    EXPECT_EQ(m.hrGood, 52);
    EXPECT_EQ(m.hrGoodMin, 50);
    EXPECT_EQ(m.hrGoodN, 2);
    EXPECT_EQ(m.hrAny, 58);    // (50 + 54 + 70) / 3
    EXPECT_EQ(m.hrAnyN, 3);
    EXPECT_TRUE(m.flags & kFlagHasHeart);
}

TEST(MinuteBuilder, TemperatureChargingAndEvents)
{
    MinuteBuilder b;
    b.begin(0, 0, 0);
    b.temperature(30.04f);
    b.temperature(30.26f);
    b.charging(true);
    b.sigMotion();
    b.sigMotion();
    const Minute m = b.finish();
    EXPECT_EQ(m.tempX10, 301);
    EXPECT_TRUE(m.charging());
    EXPECT_EQ(m.sigMotion, 2);
}

TEST(MinuteBuilder, EnmoInMilliG)
{
    MinuteBuilder b;
    b.begin(0, 0, 0);
    for (int i = 0; i < 10; ++i) {
        b.accel(0, 0.0f, 0.0f, 1.5f * kG);
    }
    EXPECT_EQ(b.finish().enmoX10, 5000);
}
