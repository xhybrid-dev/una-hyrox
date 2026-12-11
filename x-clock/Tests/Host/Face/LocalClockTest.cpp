// LocalClock: the watch's clock as a ClockData, the same for the service and the GUI (NOTES "Loading faster").

#include <gtest/gtest.h>

#include <cstdlib>
#include <ctime>

#include "LocalClock.hpp"

using namespace HybridClock;

namespace
{
std::tm tmOf(int year, int month, int mday, int hour, int minute, int second)
{
    std::tm t {};
    t.tm_year = year - 1900;
    t.tm_mon  = month - 1;
    t.tm_mday = mday;
    t.tm_hour = hour;
    t.tm_min  = minute;
    t.tm_sec  = second;
    return t;
}
constexpr uint32_t kUtc = 1797019200u;   // 2026-12-11 20:00:00 UTC
} // namespace

TEST(LocalClock, ReadsTheLocalBreakdown)
{
    const std::tm t = tmOf(2026, 12, 11, 7, 5, 42);
    const ClockData c = clockFrom(kUtc, &t, false, false);
    EXPECT_EQ(c.valid, 1);
    EXPECT_EQ(c.hour, 7);
    EXPECT_EQ(c.minute, 5);
    EXPECT_EQ(c.second, 42);
    EXPECT_EQ(c.day, daysFromCivil(2026, 12, 11));
    EXPECT_EQ(c.mday, 11);
    EXPECT_EQ(c.month, 12);
    EXPECT_EQ(c.wday, 4);   // a Friday, Monday 0
    EXPECT_EQ(c.is12h, 0);
    EXPECT_EQ(c.monthFirst, 0);
}

TEST(LocalClock, TheYearsEndAndTheSettings)
{
    const std::tm eve = tmOf(2026, 12, 31, 23, 59, 59);
    const std::tm day = tmOf(2027, 1, 1, 0, 0, 0);
    const ClockData a = clockFrom(kUtc, &eve, true, true);
    const ClockData b = clockFrom(kUtc, &day, true, true);
    EXPECT_EQ(b.day, a.day + 1);
    EXPECT_EQ(a.mday, 31);
    EXPECT_EQ(a.month, 12);
    EXPECT_EQ(b.mday, 1);
    EXPECT_EQ(b.month, 1);
    EXPECT_EQ(b.wday, (a.wday + 1) % 7);
    EXPECT_EQ(a.is12h, 1);         // the settings pass through untouched: the hour stays 0-23
    EXPECT_EQ(a.monthFirst, 1);
    EXPECT_EQ(a.hour, 23);
}

TEST(LocalClock, WithoutALocalBreakdownItIsUtc)
{
    const ClockData c = clockFrom(kUtc, nullptr, false, false);
    EXPECT_EQ(c.valid, 1);
    EXPECT_EQ(c.hour, 20);
    EXPECT_EQ(c.minute, 0);
    EXPECT_EQ(c.day, static_cast<int32_t>(kUtc / 86400u));
    EXPECT_EQ(c.mday, 11);
}

TEST(LocalClock, AnUnsetClockIsNotValid)
{
    EXPECT_EQ(clockFrom(kSaneUtc - 1u, nullptr, false, false).valid, 0);
    EXPECT_EQ(clockFrom(kSaneUtc, nullptr, false, false).valid, 1);
}

TEST(LocalClock, TheWatchsClockMatchesItsOwnReading)
{
    // readLocalClock is time() and localtime_r(): what it gives must be clockFrom of the same second.
    uint32_t utc = 0;
    const ClockData c = readLocalClock(false, true, &utc);
    const std::time_t t = static_cast<std::time_t>(utc);
    std::tm tm {};
    ASSERT_NE(localtime_r(&t, &tm), nullptr);
    const ClockData d = clockFrom(utc, &tm, false, true);
    EXPECT_EQ(c.day, d.day);
    EXPECT_EQ(c.hour, d.hour);
    EXPECT_EQ(c.minute, d.minute);
    EXPECT_EQ(c.monthFirst, 1);
    EXPECT_EQ(c.valid, 1);
}
