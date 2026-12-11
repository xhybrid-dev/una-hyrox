// Energy, minute by minute.
#include <gtest/gtest.h>

#include "CheckIn.hpp"
#include "Energy.hpp"

using namespace XEnergy;

TEST(Energy, AwakeDrainsAndEffortDrainsMore)
{
    EnergyModel e;
    const EnergyConstants c;
    EXPECT_EQ(e.value(), 50);
    EXPECT_EQ(e.step(Label::Awake, 0, 70, 55), -c.awakeDrain);
    EXPECT_EQ(e.step(Label::Awake, 3, 140, 55), -(c.awakeDrain + 3 * c.zoneDrain));
    EXPECT_EQ(e.step(Label::RaisedRest, 0, 75, 55), -(c.awakeDrain + c.raisedDrain));
    EXPECT_EQ(e.step(Label::Rest, 0, 56, 55), c.restCharge);
    EXPECT_EQ(e.step(Label::AwakeInNight, 0, 60, 55), -c.nightAwakeDrain);
}

TEST(Energy, OffTheWristHolds)
{
    EnergyModel e;
    EXPECT_EQ(e.step(Label::OffWrist, 5, 0, 55), 0);
    EXPECT_EQ(e.step(Label::Unknown, 0, 0, 55), 0);
    EXPECT_EQ(e.thousandths(), EnergyConstants{}.start);
}

TEST(Energy, SleepFillsTheGap)
{
    // Eight hours asleep 10 bpm under resting from 20: near the top, never over.
    EnergyModel e;
    e.set(20000);
    for (int i = 0; i < 480; ++i) {
        e.step(Label::Asleep, 0, 45, 55);
    }
    EXPECT_GE(e.value(), 92);
    EXPECT_LE(e.value(), 100);
    // A lower sleeping heart rate charges faster.
    EnergyModel calm, restless;
    calm.set(20000);
    restless.set(20000);
    for (int i = 0; i < 60; ++i) {
        calm.step(Label::Asleep, 0, 42, 55);
        restless.step(Label::Asleep, 0, 54, 55);
    }
    EXPECT_GT(calm.thousandths(), restless.thousandths());
    // A nap charges as sleep does.
    EnergyModel nap;
    nap.set(30000);
    EXPECT_GT(nap.step(Label::Nap, 0, 0, 0), 0);
}

TEST(Energy, ClampsAtBothEnds)
{
    EnergyModel e;
    // With the knee off, a hard effort drains to 0 and stops there.
    EnergyConstants off;
    off.drainKnee = 0;
    EnergyModel flat(off);
    flat.set(500);
    for (int i = 0; i < 100; ++i) {
        flat.step(Label::Awake, 5, 180, 55);
    }
    EXPECT_EQ(flat.thousandths(), 0);
    e.set(200000);
    EXPECT_EQ(e.thousandths(), EnergyModel::kMax);
    EXPECT_EQ(e.step(Label::Asleep, 0, 40, 55), 0);
    e.set(-5);
    EXPECT_EQ(e.value(), 0);
}

// Gate SL2: below the knee every drain is scaled by Energy / knee, so a long day ends low but
// never sits at 0; above it, and for charges, nothing changes.
TEST(Energy, DrainsEaseBelowTheKnee)
{
    EnergyModel e;
    const int32_t knee = e.constants().drainKnee;
    ASSERT_GT(knee, 0);
    // Above the knee: the full drain.
    e.set(knee + 10000);
    EXPECT_EQ(e.step(Label::Awake, 0, 60, 55), -e.constants().awakeDrain);
    EXPECT_EQ(e.step(Label::Awake, 2, 120, 55), -(e.constants().awakeDrain + 2 * e.constants().zoneDrain));
    // At half the knee: half of each drain (rounded towards zero).
    e.set(knee / 2);
    EXPECT_EQ(e.step(Label::Awake, 0, 60, 55), -e.constants().awakeDrain / 2);
    e.set(knee / 2);
    EXPECT_EQ(e.step(Label::RaisedRest, 0, 70, 55), -(e.constants().awakeDrain + e.constants().raisedDrain) / 2);
    e.set(knee / 2);
    EXPECT_EQ(e.step(Label::AwakeInNight, 0, 60, 55), -e.constants().nightAwakeDrain / 2);
    // Charges are not scaled.
    e.set(knee / 2);
    EXPECT_EQ(e.step(Label::Rest, 0, 50, 55), e.constants().restCharge);
    // A whole day of hard effort from the knee never reaches 0, and the drain keeps easing.
    e.set(knee);
    int32_t lastDrop = 1 << 30;
    for (int i = 0; i < 16 * 60; ++i) {
        const int32_t d = -e.step(Label::Awake, 5, 180, 55);
        EXPECT_LE(d, lastDrop);
        lastDrop = d;
    }
    EXPECT_GT(e.thousandths(), 0);
    EXPECT_LT(e.thousandths(), 1000);   // it is low: under a point
}

TEST(CheckIn, RoundTripAndRejects)
{
    CheckIn c;
    c.utc = 1796000000u;
    c.feel = 4;
    c.tags = kTagCaffeine | kTagLateMeal;
    char line[32];
    const size_t n = formatCheckIn(c, line, sizeof(line));
    ASSERT_GT(n, 0u);
    EXPECT_STREQ(line, "1796000000,4,5\n");
    CheckIn back;
    ASSERT_TRUE(parseCheckIn(line, n, back));
    EXPECT_EQ(back.utc, c.utc);
    EXPECT_EQ(back.feel, 4);
    EXPECT_EQ(back.tags, c.tags);
    EXPECT_STREQ(feelWord(5), "Calm");
    EXPECT_STREQ(feelWord(9), "");

    CheckIn bad;
    EXPECT_FALSE(parseCheckIn("1,6,0", 5, bad));     // feel out of range
    EXPECT_FALSE(parseCheckIn("1,3,99", 6, bad));    // unknown tags
    EXPECT_FALSE(parseCheckIn("1,3", 3, bad));
    EXPECT_FALSE(parseCheckIn("x,3,0", 5, bad));
    EXPECT_FALSE(parseCheckIn(nullptr, 0, bad));
    c.feel = 0;
    EXPECT_EQ(formatCheckIn(c, line, sizeof(line)), 0u);
    c.feel = 3;
    char tiny[4];
    EXPECT_EQ(formatCheckIn(c, tiny, sizeof(tiny)), 0u);
}
