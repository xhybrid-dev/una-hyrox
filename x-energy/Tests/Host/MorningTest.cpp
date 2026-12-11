// Readiness, sleep debt, the Sleep Regularity Index, clock spread.
#include <gtest/gtest.h>

#include <vector>

#include "Morning.hpp"

using namespace XEnergy;

TEST(Readiness, AGoodNight)
{
    ReadinessInput in;
    in.night = true;
    in.asleepMin = 480;
    in.lowest30X10 = 440;
    in.baselineX10 = 450;
    in.debt7Min = 0;
    const Readiness r = readiness(in);
    ASSERT_TRUE(r.valid);
    EXPECT_EQ(r.sleepPart, 100);
    EXPECT_EQ(r.heartPart, 100);
    EXPECT_EQ(r.debtPart, 100);
    EXPECT_EQ(r.score, 100);
    EXPECT_EQ(r.driver, Driver::None);
}

TEST(Readiness, DriversAndWeights)
{
    ReadinessInput in;
    in.night = true;
    in.asleepMin = 300;              // 62 %
    in.lowest30X10 = 450;
    in.baselineX10 = 450;
    in.debt7Min = 60;                // 90
    Readiness r = readiness(in);
    EXPECT_EQ(r.sleepPart, 62);
    EXPECT_EQ(r.driver, Driver::ShortNight);
    EXPECT_EQ(r.score, (62 * 45 + 100 * 35 + 90 * 20 + 50) / 100);

    in.asleepMin = 470;
    in.lowest30X10 = 530;            // 8 bpm over: 20
    r = readiness(in);
    EXPECT_EQ(r.heartPart, 20);
    EXPECT_EQ(r.driver, Driver::HeartUp);

    in.lowest30X10 = 450;
    in.debt7Min = 400;               // 100 - 66
    r = readiness(in);
    EXPECT_EQ(r.debtPart, 34);
    EXPECT_EQ(r.driver, Driver::SleepDebt);
}

TEST(Readiness, NoHeartBaselineReweights)
{
    ReadinessInput in;
    in.night = true;
    in.asleepMin = 480;
    in.debt7Min = 0;
    const Readiness r = readiness(in);
    EXPECT_FALSE(r.heartKnown);
    EXPECT_EQ(r.score, 100);
    const Readiness none = readiness(ReadinessInput{});
    EXPECT_FALSE(none.valid);
    EXPECT_EQ(none.driver, Driver::NoNight);
}

TEST(Morning, SleepDebt)
{
    const uint16_t nights[] = {420, 480, 500, 400};
    EXPECT_EQ(sleepDebt(nights, 4, 480), 60 + 0 - 20 + 80);
    const uint16_t good[] = {540, 540};
    EXPECT_EQ(sleepDebt(good, 2, 480), 0);
    EXPECT_EQ(sleepDebt(nullptr, 3, 480), 0);
}

TEST(Morning, RegularityIndex)
{
    // Three identical days, asleep 23:00 to 07:00: perfectly regular.
    std::vector<uint8_t> s(3 * 1440, kAwake);
    for (size_t d = 0; d < 3; ++d) {
        for (size_t k = 0; k < 1440; ++k) {
            if (k < 7 * 60 || k >= 23 * 60) {
                s[d * 1440 + k] = kAsleep;
            }
        }
    }
    EXPECT_EQ(sleepRegularityIndex(s.data(), 3), 100);
    // Shift the second day's sleep by 4 hours: less regular.
    for (size_t k = 0; k < 1440; ++k) {
        s[1440 + k] = (k >= 3 * 60 && k < 11 * 60) ? kAsleep : kAwake;
    }
    const int16_t sri = sleepRegularityIndex(s.data(), 3);
    EXPECT_LT(sri, 100);
    EXPECT_GT(sri, 0);
    // Unknown everywhere: no index.
    std::vector<uint8_t> u(2 * 1440, kStateUnknown);
    EXPECT_EQ(sleepRegularityIndex(u.data(), 2), INT16_MIN);
    EXPECT_EQ(sleepRegularityIndex(s.data(), 1), INT16_MIN);
}

TEST(Morning, ClockSpreadAcrossMidnight)
{
    const uint16_t beds[] = {23 * 60 + 50, 10, 23 * 60 + 50, 10};   // 23:50 and 00:10
    EXPECT_EQ(clockSpreadMin(beds, 4), 12);   // sd of {-10, 10, -10, 10} with n-1
    const uint16_t one[] = {600};
    EXPECT_EQ(clockSpreadMin(one, 1), 0);
    const uint16_t around[] = {1430, 10};   // 23:50 and 00:10
    EXPECT_EQ(clockMeanMin(around, 2), 0);
    const uint16_t late[] = {1380, 1420, 20};   // 23:00, 23:40, 00:20
    EXPECT_EQ(clockMeanMin(late, 3), 1420);
    const uint16_t wakes[] = {400, 440};
    EXPECT_EQ(clockMeanMin(wakes, 2), 420);
    EXPECT_EQ(clockMeanMin(wakes, 0), kNone16);
}
