// Naps, rest, raised heart rate at rest, the day's resting rate, the baselines.
#include <gtest/gtest.h>

#include <vector>

#include "Baselines.hpp"
#include "Day.hpp"
#include "Sleep.hpp"

using namespace XEnergy;

namespace
{

std::vector<Minute> day(size_t count, uint8_t (*hrAt)(size_t), bool (*stillAt)(size_t))
{
    std::vector<Minute> out;
    for (size_t i = 0; i < count; ++i) {
        Minute m;
        m.day = 200;
        m.minuteOfDay = static_cast<uint16_t>(12 * 60 + i);
        m.utc = 200u * 86400u + m.minuteOfDay * 60u;
        m.flags = kFlagHasMotion | kFlagHasHeart;
        const bool s = stillAt(i);
        m.maxStepX10 = s ? 10 : 300;
        m.changeX10 = s ? 30 : 1500;
        m.hrGood = hrAt(i);
        m.hrGoodN = 60;
        m.hrAny = m.hrGood;
        m.hrAnyN = 60;
        out.push_back(m);
    }
    return out;
}

struct DayRun {
    std::vector<Minute>  m;
    std::vector<uint8_t> worn, inactive;
    std::vector<Label>   labels;
};

DayRun prepare(std::vector<Minute> m)
{
    DayRun r;
    r.m = std::move(m);
    r.worn.assign(r.m.size(), 0);
    r.inactive.assign(r.m.size(), 0);
    r.labels.assign(r.m.size(), Label::Unknown);
    markWear(r.m.data(), r.m.size(), r.worn.data());
    markInactive(r.m.data(), r.m.size(), r.worn.data(), r.inactive.data());
    labelBase(r.m.size(), r.worn.data(), r.labels.data());
    return r;
}

} // namespace

TEST(Day, ANapAtSleepingHeartRate)
{
    // Moving, then 40 still minutes at 47 bpm from 13:00, then moving.
    DayRun r = prepare(day(180, [](size_t i) -> uint8_t { return (i >= 60 && i < 100) ? 47 : 70; },
                        [](size_t i) { return i >= 60 && i < 100; }));
    Spell s[8];
    const size_t n = findSpells(r.m.data(), r.m.size(), r.worn.data(), r.inactive.data(), r.labels.data(), 44, 55,
                                s, 8);
    ASSERT_EQ(n, 1u);
    EXPECT_EQ(s[0].kind, SpellKind::Nap);
    EXPECT_EQ(s[0].minutes, 40);
    EXPECT_EQ(s[0].hr, 47);
    labelSpells(s, n, nullptr, r.labels.data());
    EXPECT_EQ(r.labels[70], Label::Nap);
    EXPECT_EQ(r.labels[10], Label::Awake);
}

TEST(Day, RestAndRaisedRest)
{
    // Still at 58 (rest against 55) for 15 minutes, later still at 75 (raised) for 15.
    DayRun r = prepare(day(180,
                        [](size_t i) -> uint8_t {
                            if (i >= 20 && i < 35) {
                                return 58;
                            }
                            if (i >= 100 && i < 115) {
                                return 75;
                            }
                            return 80;
                        },
                        [](size_t i) { return (i >= 20 && i < 35) || (i >= 100 && i < 115); }));
    Spell s[8];
    const size_t n = findSpells(r.m.data(), r.m.size(), r.worn.data(), r.inactive.data(), r.labels.data(), 44, 55,
                                s, 8);
    ASSERT_EQ(n, 2u);
    EXPECT_EQ(s[0].kind, SpellKind::Rest);
    EXPECT_EQ(s[1].kind, SpellKind::RaisedRest);
}

TEST(Day, NoBaselinesNoSpells)
{
    DayRun r = prepare(day(60, [](size_t) -> uint8_t { return 47; }, [](size_t) { return true; }));
    Spell s[4];
    EXPECT_EQ(findSpells(r.m.data(), r.m.size(), r.worn.data(), r.inactive.data(), r.labels.data(), 0, 0, s, 4), 0u);
}

TEST(Day, ShortMovesInsideASpellAreAllowed)
{
    // 30 still minutes with two single moving minutes inside: one spell.
    DayRun r = prepare(day(40, [](size_t) -> uint8_t { return 56; },
                        [](size_t i) { return i < 30 && i != 10 && i != 20; }));
    Spell s[4];
    const size_t n = findSpells(r.m.data(), r.m.size(), r.worn.data(), r.inactive.data(), r.labels.data(), 44, 55,
                                s, 4);
    ASSERT_EQ(n, 1u);
    EXPECT_EQ(s[0].minutes, 30);
}

TEST(Day, RestingRateIsTheQuarterPoint)
{
    // 40 still minutes: 10 each at 50, 54, 58 and 62 bpm; the 25th percentile is 50.
    DayRun r = prepare(day(40, [](size_t i) -> uint8_t { return static_cast<uint8_t>(50 + 4 * (i / 10)); },
                        [](size_t) { return true; }));
    EXPECT_EQ(dayRestingHrX10(r.m.data(), r.m.size(), r.worn.data(), r.labels.data()), 500);
    // Too few minutes: nothing.
    EXPECT_EQ(dayRestingHrX10(r.m.data(), 20, r.worn.data(), r.labels.data()), 0);
}

TEST(Baselines, MediansAfterThreeNights)
{
    Baselines b;
    b.addNight(450, 420, 300);
    b.addNight(430, 400, 310);
    EXPECT_EQ(b.sleepingHr(), 0);
    EXPECT_EQ(b.nightTempX10(), kNoTemp);
    b.addNight(470, 460, 305);
    EXPECT_EQ(b.sleepingHrX10(), 450);
    EXPECT_EQ(b.sleepingHr(), 45);
    EXPECT_EQ(b.asleepMin(), 420);
    EXPECT_EQ(b.nightTempX10(), 305);
    b.addNight(0, 0, kNoTemp);   // nothing to add
    EXPECT_EQ(b.nights(), 3);
    b.addDay(550);
    b.addDay(530);
    b.addDay(0);
    EXPECT_EQ(b.restingHr(), 0);
    b.addDay(570);
    EXPECT_EQ(b.restingHr(), 55);
}

TEST(Baselines, KeepsTheLastFourteen)
{
    Baselines b;
    for (int i = 0; i < 20; ++i) {
        b.addNight(static_cast<uint16_t>(400 + 10 * i), 0, kNoTemp);
    }
    EXPECT_EQ(b.nights(), 14);
    // The last 14: 460 .. 590, median of an even count: (520 + 530) / 2.
    EXPECT_EQ(b.sleepingHrX10(), 525);
}
