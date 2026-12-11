#include <gtest/gtest.h>

#include "FaceFixtures.hpp"
#include "FormBand.hpp"

using namespace HybridClock;

TEST(FormBand, UnknownWithoutStreakOrBeforeTheWarmUp)
{
    EXPECT_EQ(formBandFor(false, Fx::figures(4000, 3800)).zone, FormZone::Unknown);
    const FormBand learning = formBandFor(true, Fx::figures(4000, 3800, 9));   // 9 days of history
    EXPECT_EQ(learning.zone, FormZone::Unknown);
    EXPECT_EQ(learning.marker, 0);
    EXPECT_EQ(formBandFor(true, Fx::figures(0, 0)).zone, FormZone::Unknown);   // no load yet
}

TEST(FormBand, TheFourZonesAreStreaksOwn)
{
    EXPECT_EQ(formBandFor(true, Fx::figures(4000, 6000)).zone, FormZone::EaseOff);    // -50%
    EXPECT_EQ(formBandFor(true, Fx::figures(4000, 5200)).zone, FormZone::Building);   // -30% exactly stays Building
    EXPECT_EQ(formBandFor(true, Fx::figures(4000, 4300)).zone, FormZone::Steady);     // -7.5%
    EXPECT_EQ(formBandFor(true, Fx::figures(4000, 3300)).zone, FormZone::Fresh);      // +17.5%
    EXPECT_EQ(formBandFor(true, Fx::figures(4000, 5300)).zone, FormZone::EaseOff);    // just below -30%
}

TEST(FormBand, TheMarkerSitsInsideItsZone)
{
    for (int fat = 1000; fat <= 9000; fat += 25) {
        const FormBand b = formBandFor(true, Fx::figures(4000, static_cast<uint32_t>(fat)));
        ASSERT_NE(b.zone, FormZone::Unknown) << fat;
        const int lo = static_cast<int>(b.zone) * 25;
        EXPECT_GE(b.marker, lo) << fat;
        EXPECT_LE(b.marker, lo + 25) << fat;
    }
}

TEST(FormBand, TheMarkerMovesTheWayFormDoes)
{
    uint8_t last = 100;
    for (int fat = 1000; fat <= 9000; fat += 100) {   // more fatigue, lower form: the marker never moves right
        const FormBand b = formBandFor(true, Fx::figures(4000, static_cast<uint32_t>(fat)));
        EXPECT_LE(b.marker, last) << fat;
        last = b.marker;
    }
}

TEST(FormBand, TheEndsAreHeld)
{
    EXPECT_EQ(formBandFor(true, Fx::figures(4000, 9000)).marker, 0);
    EXPECT_EQ(formBandFor(true, Fx::figures(4000, 500)).marker, 100);
}

TEST(FormBand, SteadyAtZeroIsMidBand)
{
    const FormBand b = formBandFor(true, Fx::figures(4000, 4000));
    EXPECT_EQ(b.zone, FormZone::Steady);
    EXPECT_EQ(b.marker, 62);   // the 0% point, 50 / 80 of the way along
    EXPECT_EQ(b.form, 0);
}

TEST(FormBand, FormIsInWholePointsRoundedAwayFromZero)
{
    EXPECT_EQ(formBandFor(true, Fx::figures(4150, 3000)).form, 12);   // +11.5 -> 12
    EXPECT_EQ(formBandFor(true, Fx::figures(3000, 4150)).form, -12);
    EXPECT_EQ(formBandFor(true, Fx::figures(4020, 4000)).form, 0);
}
