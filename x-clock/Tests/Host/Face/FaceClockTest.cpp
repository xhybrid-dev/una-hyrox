#include <gtest/gtest.h>

#include "FaceClock.hpp"
#include "FaceFixtures.hpp"

using namespace HybridClock;

TEST(FaceClock, IsInvalidUntilItHasAReading)
{
    FaceClock c;
    EXPECT_FALSE(c.valid());
    EXPECT_EQ(c.now(12345).valid, 0);
}

TEST(FaceClock, AdvancesFromTheLastReadingByTheKernelTick)
{
    FaceClock c;
    c.set(Fx::clockAt(Fx::kWed, 18, 42, 0), 1000);
    ClockData t = c.now(1000);
    EXPECT_EQ(t.hour, 18);
    EXPECT_EQ(t.minute, 42);
    t = c.now(1000 + 59000);
    EXPECT_EQ(t.minute, 42);
    EXPECT_EQ(t.second, 59);
    t = c.now(1000 + 61000);
    EXPECT_EQ(t.minute, 43);
    EXPECT_EQ(t.second, 1);
    t = c.now(1000 + 3600u * 1000u);
    EXPECT_EQ(t.hour, 19);
    EXPECT_EQ(t.minute, 42);
}

TEST(FaceClock, RollsTheDayOverItself)
{
    FaceClock c;
    c.set(Fx::clockAt(Fx::kFri, 23, 59, 30), 0);   // Friday 4 December
    const ClockData t = c.now(40000);              // 40 s later
    EXPECT_EQ(t.hour, 0);
    EXPECT_EQ(t.minute, 0);
    EXPECT_EQ(t.second, 10);
    EXPECT_EQ(t.day, Fx::kSat);
    EXPECT_EQ(t.wday, 5);                          // Saturday
    EXPECT_EQ(t.mday, 5);
    EXPECT_EQ(t.month, 12);
}

TEST(FaceClock, RollsTheMonthAndTheYear)
{
    FaceClock c;
    // Thursday 31 December 2026 is day 20818
    c.set(Fx::clockAt(Fx::kMon + 31, 23, 59, 59), 0);
    ASSERT_EQ(c.now(0).mday, 31);
    ASSERT_EQ(c.now(0).month, 12);
    const ClockData t = c.now(2000);
    EXPECT_EQ(t.mday, 1);
    EXPECT_EQ(t.month, 1);
    EXPECT_EQ(t.wday, 4);                          // Friday 1 January 2027
}

TEST(FaceClock, StaysRightAfterAServiceThatWasDeadForHours)
{
    // The probe's service was dead for 61 to 94 minutes after some apps: the face's clock must not mind
    FaceClock c;
    c.set(Fx::clockAt(Fx::kWed, 17, 30, 0), 5000);
    const ClockData t = c.now(5000 + 94u * 60u * 1000u);
    EXPECT_EQ(t.hour, 19);
    EXPECT_EQ(t.minute, 4);
    // and for days
    const ClockData d = c.now(5000 + 3u * 86400u * 1000u + 1000u);
    EXPECT_EQ(d.day, Fx::kWed + 3);
    EXPECT_EQ(d.hour, 17);
    EXPECT_EQ(d.minute, 30);
    EXPECT_EQ(d.second, 1);
}

TEST(FaceClock, TheTickWrapIsHarmless)
{
    FaceClock c;
    c.set(Fx::clockAt(Fx::kWed, 12, 0, 0), 0xFFFFFF00u);
    const ClockData t = c.now(0x00000C00u);        // 0xD00 ms = 3328 ms later across the wrap
    EXPECT_EQ(t.hour, 12);
    EXPECT_EQ(t.minute, 0);
    EXPECT_EQ(t.second, 3);
}

TEST(FaceClock, AResyncReplacesTheOldReading)
{
    FaceClock c;
    c.set(Fx::clockAt(Fx::kWed, 12, 0, 0), 0);
    c.set(Fx::clockAt(Fx::kWed, 12, 5, 0), 10000);   // the service says it is 12:05 at tick 10 s
    const ClockData t = c.now(10000);
    EXPECT_EQ(t.minute, 5);
    EXPECT_EQ(c.now(70000).minute, 6);
}

TEST(FaceClock, KeepsTheWatchsDisplayPreferences)
{
    ClockData base = Fx::clockAt(Fx::kWed, 12, 0, 0);
    base.is12h      = 1;
    base.monthFirst = 1;
    FaceClock c;
    c.set(base, 0);
    const ClockData t = c.now(1000);
    EXPECT_EQ(t.is12h, 1);
    EXPECT_EQ(t.monthFirst, 1);
}

TEST(FaceClock, WeekdaysFromDayNumbers)
{
    EXPECT_EQ(weekdayOfDay(Fx::kMon), 0);
    EXPECT_EQ(weekdayOfDay(Fx::kSun), 6);
    EXPECT_EQ(weekdayOfDay(0), 3);       // 1 January 1970 was a Thursday
    EXPECT_EQ(weekdayOfDay(-1), 2);      // and the day before a Wednesday
    EXPECT_EQ(weekdayOfDay(-7), 3);
}
