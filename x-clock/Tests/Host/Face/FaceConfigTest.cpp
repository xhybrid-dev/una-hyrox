#include <gtest/gtest.h>

#include <cstring>

#include "FaceConfig.hpp"

using namespace HybridClock;

static FaceConfig parse(const char* s) { return parseFaceText(s, std::strlen(s)); }

TEST(FaceConfig, DefaultsAreTheAgreedRule)
{
    const FaceConfig c = parse("");
    EXPECT_EQ(c.highX100, 300);   // 3.0 x fitness
    EXPECT_EQ(c.lowX100, 25);     // 0.25 x fitness
    EXPECT_EQ(c.floorX10, 15);    // 1.5 points a minute at the gym
    EXPECT_EQ(c.light.setting, LightSetting::On);   // the face lights on every raise
    EXPECT_EQ(c.light.timeoutMs, 3000);
    EXPECT_EQ(c.light.quietFrom, 22);
    EXPECT_EQ(c.light.quietTo, 6);
    EXPECT_EQ(parseFaceText(nullptr, 0).highX100, 300);
}

TEST(FaceConfig, EveryKeyIsRead)
{
    const FaceConfig c = parse("high = 2.5\nlow=0.3\nfloor = 2\nlight = off\nlight_ms = 5000\nquiet = 23-5\n");
    EXPECT_EQ(c.highX100, 250);
    EXPECT_EQ(c.lowX100, 30);
    EXPECT_EQ(c.floorX10, 20);
    EXPECT_EQ(c.light.setting, LightSetting::Off);
    EXPECT_EQ(c.light.timeoutMs, 5000);
    EXPECT_EQ(c.light.quietFrom, 23);
    EXPECT_EQ(c.light.quietTo, 5);
}

TEST(FaceConfig, KeysAndWordsIgnoreCaseAndWindowsLineEnds)
{
    const FaceConfig c = parse("HIGH = 4\r\nLight = AUTO\r\nQuiet = 21 7\r\n");
    EXPECT_EQ(c.highX100, 400);
    EXPECT_EQ(c.light.setting, LightSetting::Auto);
    EXPECT_EQ(c.light.quietFrom, 21);
    EXPECT_EQ(c.light.quietTo, 7);
}

TEST(FaceConfig, ABadValueKeepsThatDefaultOnly)
{
    const FaceConfig c = parse("high = lots\nlow = 0.4\nfloor = -1\nlight = maybe\nquiet = 25-6\nlight_ms = x\n");
    EXPECT_EQ(c.highX100, 300);
    EXPECT_EQ(c.lowX100, 40);
    EXPECT_EQ(c.floorX10, 15);
    EXPECT_EQ(c.light.setting, LightSetting::On);
    EXPECT_EQ(c.light.quietFrom, 22);
    EXPECT_EQ(c.light.timeoutMs, 3000);
}

TEST(FaceConfig, RangesAreHeld)
{
    EXPECT_EQ(parse("high = 0.5").highX100, 300);    // under 1.0
    EXPECT_EQ(parse("high = 11").highX100, 300);     // over 10.0
    EXPECT_EQ(parse("low = 0.01").lowX100, 25);      // under 0.05
    EXPECT_EQ(parse("floor = 6").floorX10, 15);      // over 5.0
    EXPECT_EQ(parse("floor = 0").floorX10, 0);       // off is allowed
    EXPECT_EQ(parse("light_ms = 10").light.timeoutMs, 1000);
    EXPECT_EQ(parse("light_ms = 60000").light.timeoutMs, 10000);
}

TEST(FaceConfig, LowMustStayUnderHigh)
{
    const FaceConfig c = parse("high = 1.5\nlow = 1.6\n");
    EXPECT_EQ(c.highX100, 300);   // both back to their defaults: a face with no low days is not what was meant
    EXPECT_EQ(c.lowX100, 25);
}

TEST(FaceConfig, JunkLinesAreIgnored)
{
    const FaceConfig c = parse("# a comment\n\nnonsense\n=\nhigh=3.5\n  low   =   0.2  \n");
    EXPECT_EQ(c.highX100, 350);
    EXPECT_EQ(c.lowX100, 20);
}

TEST(FaceConfig, TheMorningRowsHour)
{
    EXPECT_EQ(parse("").morningHour, 11);
    EXPECT_EQ(parse("morning = 9").morningHour, 9);
    EXPECT_EQ(parse("morning = 6").morningHour, 11);    // under 7
    EXPECT_EQ(parse("morning = 14").morningHour, 11);   // over 13
    EXPECT_EQ(parse("morning = soon").morningHour, 11);
}
