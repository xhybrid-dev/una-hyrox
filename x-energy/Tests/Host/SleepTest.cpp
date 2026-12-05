// Worn or not, inactive minutes, the main sleep window, the night's numbers.
#include <gtest/gtest.h>

#include <vector>

#include "Sleep.hpp"

using namespace XEnergy;

namespace
{

/// A run of minutes from local @p startMinute on @p day, each built by @p make(i).
template <typename F>
std::vector<Minute> minutes(int32_t day, uint16_t startMinute, size_t count, F make)
{
    std::vector<Minute> out;
    for (size_t i = 0; i < count; ++i) {
        Minute m;
        const uint32_t total = startMinute + static_cast<uint32_t>(i);
        m.day = day + static_cast<int32_t>(total / 1440u);
        m.minuteOfDay = static_cast<uint16_t>(total % 1440u);
        m.utc = static_cast<uint32_t>(m.day) * 86400u + m.minuteOfDay * 60u;
        make(i, m);
        out.push_back(m);
    }
    return out;
}

void still(Minute& m, uint8_t hr)
{
    m.flags |= kFlagHasMotion;
    m.maxStepX10 = 10;      // 1 degree: still, but a living arm
    m.changeX10 = 30;
    m.enmoX10 = 40;
    m.hrGood = hr;
    m.hrGoodMin = hr;
    m.hrAny = hr;
    m.hrGoodN = m.hrAnyN = 60;
    m.tempX10 = 305;
}

void moving(Minute& m, uint8_t hr)
{
    m.flags |= kFlagHasMotion;
    m.maxStepX10 = 300;
    m.changeX10 = 1500;
    m.enmoX10 = 400;
    m.hrGood = hr;
    m.hrAny = hr;
    m.hrGoodN = m.hrAnyN = 60;
}

struct Night {
    std::vector<Minute>  m;
    std::vector<uint8_t> worn, inactive;
};

Night analyse(std::vector<Minute> m)
{
    Night n;
    n.m = std::move(m);
    n.worn.assign(n.m.size(), 0);
    n.inactive.assign(n.m.size(), 0);
    markWear(n.m.data(), n.m.size(), n.worn.data());
    markInactive(n.m.data(), n.m.size(), n.worn.data(), n.inactive.data());
    return n;
}

/// 18:00 to 14:00: awake until 23:00, asleep to 07:00 with a 10-minute waking at 03:00, then awake.
std::vector<Minute> ordinaryNight()
{
    return minutes(100, 18 * 60, 20 * 60, [](size_t i, Minute& m) {
        const uint32_t t = 18 * 60 + static_cast<uint32_t>(i);   // minutes since 00:00 of day 100
        const bool asleep = t >= 23 * 60 && t < (24 + 7) * 60;
        const bool waking = t >= (24 + 3) * 60 && t < (24 + 3) * 60 + 10;
        if (asleep && !waking) {
            still(m, 48);
        } else {
            moving(m, waking ? 60 : 70);
        }
    });
}

} // namespace

TEST(Wear, ChargingFrozenAndUnknown)
{
    auto m = minutes(1, 600, 30, [](size_t i, Minute& x) {
        if (i < 5) {
            x.flags |= kFlagCharging;
        } else if (i < 20) {
            x.flags |= kFlagHasMotion;   // frozen: no change at all
            x.maxStepX10 = 0;
            x.changeX10 = 0;
        } else if (i < 25) {
            x.flags |= kFlagHasMotion;   // a short frozen run: worn
            x.maxStepX10 = 0;
            x.changeX10 = 0;
        }
    });
    // Break the second run from the first with one living minute.
    m[19].changeX10 = 30;
    m[19].maxStepX10 = 10;
    std::vector<uint8_t> worn(m.size());
    markWear(m.data(), m.size(), worn.data());
    EXPECT_EQ(worn[0], kWearOff);              // charging
    EXPECT_EQ(worn[5], kWearOff);              // 14 frozen minutes in a row (5..18)
    EXPECT_EQ(worn[18], kWearOff);
    EXPECT_EQ(worn[19], kWearOn);
    EXPECT_EQ(worn[20], kWearOn);              // only 5 frozen in a row
    EXPECT_EQ(worn[29], kWearUnknown);         // no data
}

TEST(Sleep, InactiveNeedsFiveStillMinutesInARow)
{
    auto m = minutes(1, 0, 12, [](size_t i, Minute& x) {
        if (i < 4 || (i >= 5 && i < 11)) {
            still(x, 50);
        } else {
            moving(x, 70);
        }
    });
    Night n = analyse(m);
    EXPECT_EQ(n.inactive[0], 0);    // a run of 4
    EXPECT_EQ(n.inactive[5], 1);    // a run of 6
    EXPECT_EQ(n.inactive[10], 1);
    EXPECT_EQ(n.inactive[11], 0);
}

TEST(Sleep, FindsAnOrdinaryNight)
{
    Night n = analyse(ordinaryNight());
    const SleepWindow w = findMainSleep(n.m.data(), n.m.size(), n.worn.data(), n.inactive.data(), 55);
    ASSERT_TRUE(w.found);
    const NightReport r = reportNight(n.m.data(), n.m.size(), n.worn.data(), n.inactive.data(), w);
    EXPECT_EQ(r.startMinute, 23 * 60);
    EXPECT_EQ(r.endMinute, 7 * 60);
    EXPECT_EQ(r.endDay, r.startDay + 1);
    EXPECT_EQ(r.windowMin, 8 * 60);
    EXPECT_EQ(r.asleepMin, 8 * 60 - 10);
    EXPECT_EQ(r.wasoMin, 10);
    EXPECT_EQ(r.awakenings, 1);
    EXPECT_EQ(r.efficiencyPct, 98);
    EXPECT_EQ(r.sleepHrX10, 480);
    EXPECT_EQ(r.lowest30X10, 480);
    EXPECT_EQ(r.floorMin, 0);
    EXPECT_EQ(r.tempX10, 305);

    std::vector<Label> labels(n.m.size());
    labelBase(n.m.size(), n.worn.data(), labels.data());
    labelNight(n.m.data(), n.m.size(), n.worn.data(), n.inactive.data(), w, labels.data());
    EXPECT_EQ(labels[0], Label::Awake);
    EXPECT_EQ(labels[w.first], Label::Asleep);
    EXPECT_EQ(labels[(27 - 18) * 60 + 5], Label::AwakeInNight);   // 03:05
}

TEST(Sleep, AWakingOfUnderAnHourJoinsTheNight)
{
    auto m = ordinaryNight();
    // Up for 45 minutes from 02:00: the night must not split.
    for (auto& x : m) {
        const uint32_t t = (x.day - 100) * 1440u + x.minuteOfDay;
        if (t >= (24 + 2) * 60 && t < (24 + 2) * 60 + 45) {
            moving(x, 65);
        }
    }
    Night n = analyse(m);
    const SleepWindow w = findMainSleep(n.m.data(), n.m.size(), n.worn.data(), n.inactive.data(), 55);
    ASSERT_TRUE(w.found);
    const NightReport r = reportNight(n.m.data(), n.m.size(), n.worn.data(), n.inactive.data(), w);
    EXPECT_EQ(r.startMinute, 23 * 60);
    EXPECT_EQ(r.endMinute, 7 * 60);
    EXPECT_GE(r.wasoMin, 45);
}

TEST(Sleep, StillButAwakeHeartIsNotSleep)
{
    // Still from 23:00 to 07:00 but at 80 bpm against a resting 55: rejected.
    auto m = minutes(100, 18 * 60, 20 * 60, [](size_t i, Minute& x) {
        const uint32_t t = 18 * 60 + static_cast<uint32_t>(i);
        if (t >= 23 * 60 && t < 31 * 60) {
            still(x, 80);
        } else {
            moving(x, 85);
        }
    });
    Night n = analyse(m);
    EXPECT_FALSE(findMainSleep(n.m.data(), n.m.size(), n.worn.data(), n.inactive.data(), 55).found);
    // With no resting baseline yet, there is no guard.
    EXPECT_TRUE(findMainSleep(n.m.data(), n.m.size(), n.worn.data(), n.inactive.data(), 0).found);
}

TEST(Sleep, ADaytimeBlockIsNotTheNight)
{
    // Asleep 13:00 to 14:30 only (a nap) in a span with no sleep in the small hours.
    auto m = minutes(100, 12 * 60, 3 * 60, [](size_t i, Minute& x) {
        if (i >= 60 && i < 150) {
            still(x, 48);
        } else {
            moving(x, 70);
        }
    });
    Night n = analyse(m);
    EXPECT_FALSE(findMainSleep(n.m.data(), n.m.size(), n.worn.data(), n.inactive.data(), 55).found);
}

TEST(Sleep, AWatchOnTheTableIsNotAsleep)
{
    // Frozen from 23:00 to 07:00: off the wrist, so no night.
    auto m = minutes(100, 18 * 60, 20 * 60, [](size_t i, Minute& x) {
        const uint32_t t = 18 * 60 + static_cast<uint32_t>(i);
        if (t >= 23 * 60 && t < 31 * 60) {
            x.flags |= kFlagHasMotion;
            x.maxStepX10 = 0;
            x.changeX10 = 0;
            x.hrAny = 60;   // a phantom pulse, low trust
        } else {
            moving(x, 70);
        }
    });
    Night n = analyse(m);
    EXPECT_EQ(n.worn[6 * 60], kWearOff);
    EXPECT_FALSE(findMainSleep(n.m.data(), n.m.size(), n.worn.data(), n.inactive.data(), 0).found);
}

TEST(Sleep, FloorMinutesAndGaps)
{
    auto m = ordinaryNight();
    for (auto& x : m) {
        if (x.hrGood == 48) {
            x.hrGoodMin = 40;   // the watch's floor
        }
    }
    // A 20-minute gap in the records at 04:00.
    std::vector<Minute> gapped;
    for (const auto& x : m) {
        const uint32_t t = (x.day - 100) * 1440u + x.minuteOfDay;
        if (!(t >= 28 * 60 && t < 28 * 60 + 20)) {
            gapped.push_back(x);
        }
    }
    Night n = analyse(gapped);
    const SleepWindow w = findMainSleep(n.m.data(), n.m.size(), n.worn.data(), n.inactive.data(), 55);
    ASSERT_TRUE(w.found);
    const NightReport r = reportNight(n.m.data(), n.m.size(), n.worn.data(), n.inactive.data(), w);
    EXPECT_EQ(r.missingMin, 20);
    EXPECT_EQ(r.floorMin, r.asleepMin);
    EXPECT_EQ(r.windowMin, 8 * 60);
}

TEST(Sleep, NothingInNothingOut)
{
    EXPECT_FALSE(findMainSleep(nullptr, 0, nullptr, nullptr, 0).found);
    const NightReport r = reportNight(nullptr, 0, nullptr, nullptr, SleepWindow{});
    EXPECT_FALSE(r.found);
}
