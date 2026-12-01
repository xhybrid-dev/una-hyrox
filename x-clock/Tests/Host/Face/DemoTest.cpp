#include <gtest/gtest.h>

#include <cstring>

#include "Demo.hpp"
#include "FaceView.hpp"

using namespace HybridClock;

// The demo scenarios are what the simulator's captures draw. They must never show something the real face
// could not (a text too long for its box, an out-of-range bar), or the captures would flatter the design.

TEST(Demo, EveryScenarioIsAValidFace)
{
    for (int n = 0; n < kDemoCount; ++n) {
        const FaceView  v = demoView(n);
        const ClockData c = demoClock(n);
        EXPECT_TRUE(c.valid) << n;
        EXPECT_LT(c.hour, 24) << n;
        EXPECT_LT(c.minute, 60) << n;
        EXPECT_LT(c.wday, 7) << n;
        EXPECT_EQ(v.today, static_cast<int8_t>(c.wday)) << n;
        for (uint8_t i = 0; i < kDays; ++i) {
            EXPECT_LE(v.level[i], static_cast<uint8_t>(Level::High)) << n << " day " << int(i);
            EXPECT_LE(v.fill[i], 100) << n;
            EXPECT_LE(v.move[i], 100) << n;
            // a day graded none shows no bar; a graded day has some length
            EXPECT_EQ(v.level[i] == 0, v.fill[i] == 0) << n << " day " << int(i);
        }
        EXPECT_LE(v.trendCount, kTrendMax) << n;
        for (uint8_t i = 0; i < v.trendCount; ++i) {
            EXPECT_GE(v.trend[i], 2) << n;
            EXPECT_LE(v.trend[i], 20) << n;
        }
        EXPECT_LT(std::strlen(v.head), static_cast<size_t>(kHeadChars)) << n;
        EXPECT_LT(std::strlen(v.line), static_cast<size_t>(kLineChars)) << n;
    }
}

TEST(Demo, TheViewFitsAKernelMessage)
{
    // The service sends the whole view in one message: the kernel's are 256 bytes, the base is a few.
    EXPECT_LE(sizeof(FaceView), 160u);
    EXPECT_LE(sizeof(ClockData), 24u);
}
