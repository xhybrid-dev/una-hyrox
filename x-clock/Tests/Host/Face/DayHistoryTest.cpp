#include <gtest/gtest.h>

#include <cstring>

#include "DayHistory.hpp"

using namespace HybridClock;

TEST(DayHistory, ActiveMinutesFillTheHairlineAtAnHour)
{
    DayHistory h;
    h.onSensors(100, 4000, 30);
    EXPECT_EQ(h.activeOn(100), 30);
    EXPECT_EQ(h.moveFill(100), 50);
    h.onSensors(100, 8000, 60);
    EXPECT_EQ(h.moveFill(100), 100);
    h.onSensors(100, 9000, 130);
    EXPECT_EQ(h.moveFill(100), 100);   // never past full
    EXPECT_EQ(h.moveFill(99), 0);      // a day not seen
    EXPECT_EQ(h.activeOn(99), 0);
}

TEST(DayHistory, NoReadingChangesNothing)
{
    DayHistory h;
    h.onSensors(100, 100, 20);
    h.onSensors(100, 100, -1);
    EXPECT_EQ(h.activeOn(100), 20);
}

TEST(DayHistory, YesterdaysActiveMinutesAreNotTodays)
{
    // Jon's days.csv: just after midnight the steps are 0 but the active minutes still hold yesterday's 128
    // until they next change.
    DayHistory h;
    h.onSensors(10, 9000, 128);
    EXPECT_EQ(h.moveFill(10), 100);

    h.onSensors(11, 0, 128);          // the stale reading
    EXPECT_EQ(h.activeOn(11), 0);
    h.onSensors(11, 0, 128);          // and again, an hour later
    EXPECT_EQ(h.activeOn(11), 0);
    EXPECT_EQ(h.moveFill(10), 100);   // yesterday keeps its own

    h.onSensors(11, 200, 3);          // it changed: this is today's
    EXPECT_EQ(h.activeOn(11), 3);
    h.onSensors(11, 900, 128);        // a real 128 later in the day is believed
    EXPECT_EQ(h.activeOn(11), 128);
}

TEST(DayHistory, ZeroAfterMidnightIsToday)
{
    DayHistory h;
    h.onSensors(10, 9000, 128);
    h.onSensors(11, 0, 0);            // the sensor reset: a real zero
    EXPECT_EQ(h.activeOn(11), 0);
    h.onSensors(11, 500, 7);
    EXPECT_EQ(h.activeOn(11), 7);
}

TEST(DayHistory, AGapInDaysCarriesNothingOver)
{
    DayHistory h;
    h.onSensors(10, 9000, 128);
    h.onSensors(13, 100, 128);        // the face was not running for two days: 128 is today's own
    EXPECT_EQ(h.activeOn(13), 128);
}

TEST(DayHistory, KeepsAFortnight)
{
    DayHistory h;
    for (int d = 0; d < 20; ++d) {
        h.onSensors(100 + d, 0, 10 + d);
    }
    EXPECT_EQ(h.count(), DayHistory::kDays);
    EXPECT_EQ(h.activeOn(100), 0);          // the oldest are gone
    EXPECT_EQ(h.activeOn(105), 0);
    EXPECT_EQ(h.activeOn(106), 10 + 6);
    EXPECT_EQ(h.activeOn(119), 10 + 19);
}

TEST(DayHistory, TheClockGoingBackNeverRewritesThePast)
{
    DayHistory h;
    h.onSensors(100, 0, 40);
    h.onSensors(101, 0, 50);
    h.onSensors(100, 0, 99);          // an earlier day offered again: ignored
    EXPECT_EQ(h.activeOn(100), 40);
    EXPECT_EQ(h.activeOn(101), 50);
}

TEST(DayHistory, SavesAndLoadsAsText)
{
    DayHistory h;
    h.onSensors(100, 0, 40);
    h.onSensors(101, 0, 50);
    h.onSensors(102, 0, 0);
    char buf[128];
    const size_t n = h.toText(buf, sizeof(buf));
    ASSERT_GT(n, 0u);
    EXPECT_STREQ(buf, "100,40\n101,50\n102,0\n");

    DayHistory g;
    ASSERT_TRUE(g.fromText(buf, n));
    EXPECT_EQ(g.count(), 3);
    EXPECT_EQ(g.activeOn(100), 40);
    EXPECT_EQ(g.activeOn(101), 50);
    EXPECT_EQ(g.activeOn(102), 0);
}

TEST(DayHistory, ASmallBufferTakesWhatFits)
{
    DayHistory h;
    for (int d = 0; d < 5; ++d) {
        h.onSensors(100 + d, 0, 10);
    }
    char buf[16];
    const size_t n = h.toText(buf, sizeof(buf));
    EXPECT_LT(n, sizeof(buf));
    EXPECT_EQ(std::strlen(buf), n);
    EXPECT_EQ(buf[n - 1], '\n');       // whole lines only
    EXPECT_EQ(h.toText(nullptr, 0), 0u);
}

TEST(DayHistory, BadTextIsRefusedAndLeavesNothing)
{
    const char* bad[] = {"100,40\n99,10\n",       // days not ascending
                         "100,40\n100,50\n",      // a day twice
                         "abc\n",                 //
                         "100;40\n",              //
                         "100,300\n",             // more than a byte of minutes
                         "100,\n",                //
                         "100,40 \n",             // trailing junk
                         "100,40\n,\n"};
    for (const char* t : bad) {
        DayHistory h;
        h.onSensors(5, 0, 5);
        EXPECT_FALSE(h.fromText(t, std::strlen(t))) << t;
        EXPECT_EQ(h.count(), 0) << t;
    }
    DayHistory h;
    EXPECT_FALSE(h.fromText(nullptr, 0));
    EXPECT_TRUE(h.fromText("", 0));    // an empty file is an empty history
    EXPECT_EQ(h.count(), 0);
}

TEST(DayHistory, ALoadedHistoryAcceptsTodayWithoutStaleness)
{
    DayHistory h;
    ASSERT_TRUE(h.fromText("100,128\n", 8));
    h.onSensors(100, 0, 130);          // a restart mid-day: the same day carries on
    EXPECT_EQ(h.activeOn(100), 130);
}
