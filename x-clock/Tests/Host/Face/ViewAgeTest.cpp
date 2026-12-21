#include <gtest/gtest.h>

#include <cstring>

#include "FaceFixtures.hpp"
#include "ViewAge.hpp"

using namespace HybridClock;

namespace
{
// Wednesday's view: a graded week so far, a plan for Friday and Sunday, a session done today.
FaceView wednesday()
{
    FaceView v;
    v.level[0] = 2; v.fill[0] = 100; v.move[0] = 60;
    v.level[1] = 1; v.fill[1] = 40;  v.move[1] = 30;
    v.level[2] = 1; v.fill[2] = 30;
    v.planned = (1u << 2) | (1u << 4) | (1u << 6);
    v.today   = 2;
    v.trained = 1;
    v.mood    = static_cast<uint8_t>(Mood::Done);
    std::snprintf(v.head, sizeof(v.head), "DONE");
    std::snprintf(v.line, sizeof(v.line), "3 of 4 this week");
    return v;
}
} // namespace

TEST(ViewAge, TheSameDayIsLeftAlone)
{
    const FaceView v = wednesday();
    const FaceView r = ageView(v, Fx::kWed, Fx::clockAt(Fx::kWed, 18, 42));
    EXPECT_EQ(std::memcmp(&v, &r, sizeof(v)), 0);
}

TEST(ViewAge, NoClockMeansNoJudgement)
{
    const FaceView v = wednesday();
    const FaceView r = ageView(v, Fx::kWed, ClockData());
    EXPECT_EQ(std::memcmp(&v, &r, sizeof(v)), 0);
}

TEST(ViewAge, TheNightIsTheGuisOwn)
{
    // built at 21:30, drawn at 22:05: the service may be dead, the face is still quiet
    const FaceView r = ageView(wednesday(), Fx::kWed, Fx::clockAt(Fx::kWed, 22, 5));
    EXPECT_EQ(r.night, 1);
    EXPECT_STREQ(r.head, "");
    EXPECT_STREQ(r.line, "");
    EXPECT_EQ(r.mood, static_cast<uint8_t>(Mood::Silent));
    EXPECT_EQ(r.trained, 1);   // today's session still counts at night: the X stays
    EXPECT_EQ(r.level[0], 2);

    // and the morning: 06:00 is day again, but a night view's silence is kept until the service speaks
    FaceView night = wednesday();
    night.night = 1;
    EXPECT_EQ(ageView(night, Fx::kWed, Fx::clockAt(Fx::kWed, 6, 0)).night, 0);
}

TEST(ViewAge, TodaysMarkFollowsTheGuisWeekday)
{
    EXPECT_EQ(ageView(wednesday(), Fx::kWed, Fx::clockAt(Fx::kWed, 9)).today, 2);
    EXPECT_EQ(ageView(wednesday(), Fx::kWed, Fx::clockAt(Fx::kThu, 0, 1)).today, 3);
}

TEST(ViewAge, ANewDayDropsTodaysFacts)
{
    // midnight passed with the service dead: yesterday's headline, yesterday's X
    const FaceView r = ageView(wednesday(), Fx::kWed, Fx::clockAt(Fx::kThu, 8, 0));
    EXPECT_EQ(r.trained, 0);
    EXPECT_EQ(r.mood, static_cast<uint8_t>(Mood::Silent));
    EXPECT_STREQ(r.head, "");
    EXPECT_STREQ(r.line, "");
    // the week's rim is this week's still
    EXPECT_EQ(r.level[0], 2);
    EXPECT_EQ(r.fill[1], 40);
    EXPECT_EQ(r.move[0], 60);
    // Wednesday's plan notch has passed; Friday's and Sunday's have not
    EXPECT_EQ(r.planned, (1u << 4) | (1u << 6));
    EXPECT_EQ(r.today, 3);
}

TEST(ViewAge, ANewWeekClearsTheRim)
{
    // built on Sunday, drawn on Monday: the rim was last week's
    FaceView v = wednesday();
    v.today = 6;
    const FaceView r = ageView(v, Fx::kSun, Fx::clockAt(Fx::kSun + 1, 7, 0));
    for (uint8_t i = 0; i < kDays; ++i) {
        EXPECT_EQ(r.level[i], 0) << int(i);
        EXPECT_EQ(r.fill[i], 0) << int(i);
        EXPECT_EQ(r.move[i], 0) << int(i);
    }
    EXPECT_EQ(r.planned, 0);
    EXPECT_EQ(r.today, 0);
    EXPECT_EQ(r.trained, 0);
}

TEST(ViewAge, AClockThatWentBackChangesNothingButTheFlags)
{
    const FaceView r = ageView(wednesday(), Fx::kWed, Fx::clockAt(Fx::kTue, 9));
    EXPECT_EQ(r.level[0], 2);
    EXPECT_EQ(r.trained, 1);
    EXPECT_EQ(r.today, 1);
}

TEST(ViewAge, XEnergysFiguresEndWhenTheyWouldHave)
{
    FaceView v = wednesday();
    v.energy       = 14;
    v.energyShown  = 1;
    v.energyUntil  = 16 * 60 + 45;
    v.bottom       = static_cast<uint8_t>(BottomRow::Morning);
    v.morningUntil = 11 * 60;
    v.mood         = static_cast<uint8_t>(Mood::Rest);
    std::snprintf(v.head, sizeof(v.head), "TIME FOR REST");

    FaceView r = ageView(v, Fx::kWed, Fx::clockAt(Fx::kWed, 10, 59));
    EXPECT_EQ(std::memcmp(&v, &r, sizeof(v)), 0);

    r = ageView(v, Fx::kWed, Fx::clockAt(Fx::kWed, 11, 0));   // the morning is over by the GUI's own clock
    EXPECT_EQ(r.bottom, static_cast<uint8_t>(BottomRow::Vo2));
    EXPECT_EQ(r.energy, 14);
    EXPECT_STREQ(r.head, "TIME FOR REST");

    r = ageView(v, Fx::kWed, Fx::clockAt(Fx::kWed, 16, 45));  // the file would no longer be fresh
    EXPECT_EQ(r.energy, kNoByte);
    EXPECT_EQ(r.mood, static_cast<uint8_t>(Mood::Silent));
    EXPECT_STREQ(r.head, "");

    v.energyUntil = 1440;
    r = ageView(v, Fx::kWed, Fx::clockAt(Fx::kThu, 9, 0));     // a later day: neither
    EXPECT_EQ(r.energy, kNoByte);
    EXPECT_EQ(r.bottom, static_cast<uint8_t>(BottomRow::Vo2));
}
