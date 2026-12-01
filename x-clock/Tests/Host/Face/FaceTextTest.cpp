#include <gtest/gtest.h>

#include <cstring>

#include "FaceFixtures.hpp"
#include "FaceText.hpp"

using namespace HybridClock;

TEST(FaceText, TheDate)
{
    char b[16];
    dateText(Fx::clockAt(Fx::kTue, 9), b, sizeof(b));
    EXPECT_STREQ(b, "TUE 1 DEC");
    ClockData c = Fx::clockAt(Fx::kTue, 9);
    c.monthFirst = 1;
    dateText(c, b, sizeof(b));
    EXPECT_STREQ(b, "TUE DEC 1");
    dateText(Fx::clockAt(Fx::kMon + 31 + 9, 9), b, sizeof(b));   // Saturday 9 January 2027
    EXPECT_STREQ(b, "SAT 9 JAN");
}

TEST(FaceText, NoDateWhileTheClockIsUnset)
{
    char b[16] = "x";
    dateText(ClockData(), b, sizeof(b));
    EXPECT_STREQ(b, "");
    dateText(ClockData(), nullptr, 0);   // and no crash
}

TEST(FaceText, TheLongestDateFits)
{
    char b[16];
    for (uint8_t w = 0; w < 7; ++w) {
        for (uint8_t m = 1; m <= 12; ++m) {
            ClockData c;
            c.valid = 1;
            c.wday  = w;
            c.mday  = 28;
            c.month = m;
            dateText(c, b, sizeof(b));
            EXPECT_EQ(std::strlen(b), 10u) << int(w) << " " << int(m);   // "WED 28 SEP"
        }
    }
}

TEST(FaceText, TheTimeIn24Hours)
{
    char hh[4], mm[4];
    const char* ap = nullptr;
    timeText(Fx::clockAt(Fx::kTue, 18, 42), hh, sizeof(hh), mm, sizeof(mm), &ap);
    EXPECT_STREQ(hh, "18");
    EXPECT_STREQ(mm, "42");
    EXPECT_STREQ(ap, "");
    timeText(Fx::clockAt(Fx::kTue, 7, 5), hh, sizeof(hh), mm, sizeof(mm), &ap);
    EXPECT_STREQ(hh, "07");
    EXPECT_STREQ(mm, "05");
}

TEST(FaceText, TheTimeIn12Hours)
{
    char hh[4], mm[4];
    const char* ap = nullptr;
    ClockData c = Fx::clockAt(Fx::kTue, 18, 42);
    c.is12h = 1;
    timeText(c, hh, sizeof(hh), mm, sizeof(mm), &ap);
    EXPECT_STREQ(hh, "6");
    EXPECT_STREQ(ap, "PM");
    c = Fx::clockAt(Fx::kTue, 0, 5);
    c.is12h = 1;
    timeText(c, hh, sizeof(hh), mm, sizeof(mm), &ap);
    EXPECT_STREQ(hh, "12");
    EXPECT_STREQ(mm, "05");
    EXPECT_STREQ(ap, "AM");
    c = Fx::clockAt(Fx::kTue, 12, 0);
    c.is12h = 1;
    timeText(c, hh, sizeof(hh), mm, sizeof(mm), &ap);
    EXPECT_STREQ(hh, "12");
    EXPECT_STREQ(ap, "PM");
}

TEST(FaceText, DashesWhileTheClockIsUnset)
{
    char hh[4], mm[4];
    const char* ap = nullptr;
    timeText(ClockData(), hh, sizeof(hh), mm, sizeof(mm), &ap);
    EXPECT_STREQ(hh, "--");
    EXPECT_STREQ(mm, "--");
    EXPECT_STREQ(ap, "");
    timeText(Fx::clockAt(Fx::kTue, 9, 9), hh, sizeof(hh), mm, sizeof(mm), nullptr);   // no am/pm wanted
    EXPECT_STREQ(hh, "09");
}

TEST(FaceText, TheVo2max)
{
    char b[16];
    vo2Text(507, b, sizeof(b));
    EXPECT_STREQ(b, "VO2 50.7");
    vo2Text(95, b, sizeof(b));
    EXPECT_STREQ(b, "VO2 9.5");
    vo2Text(800, b, sizeof(b));
    EXPECT_STREQ(b, "VO2 80.0");
}
