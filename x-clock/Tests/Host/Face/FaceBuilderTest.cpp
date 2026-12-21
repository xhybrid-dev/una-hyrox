#include <gtest/gtest.h>

#include <cstring>
#include <vector>

#include "FaceBuilder.hpp"
#include "FaceFixtures.hpp"

using namespace HybridClock;
using HybridXLink::Sport;
using XTraining::Kind;
using XTraining::TodayStatus;

namespace
{

/// A Tuesday morning with a steady form, Streak at 1 of 4, one run earlier in the week and nothing else.
struct World {
    FaceInputs                       in;
    DayHistory                       history;
    std::vector<HybridXLink::Entry>  entries;
    XTraining::TodayData             plan;
    bool                             hasPlan = false;

    explicit World(int32_t day = Fx::kTue, uint8_t hour = 9)
    {
        in.clock      = Fx::clockAt(day, hour);
        in.hasFigures = true;
        in.figures    = Fx::figures(4000, 4000);
        in.streak     = Fx::streakLine(1, 4);
        in.minMinutes = 10;
        in.history    = &history;
        in.battery    = 71;
        entries.push_back(Fx::session(Fx::kMon, Sport::Run, 40, 50));
    }

    const FaceView build()
    {
        in.entries    = entries.data();
        in.entryCount = entries.size();
        in.plan       = hasPlan ? &plan : nullptr;
        return buildFace(in);
    }
};

RunVo2::Glance::View vo2(uint16_t now10, uint16_t before10, std::initializer_list<uint16_t> trend)
{
    RunVo2::Glance::View v;
    v.hasData   = true;
    v.vo2x10    = now10;
    v.beforeX10 = before10;
    v.runs      = static_cast<uint8_t>(trend.size());
    v.count     = static_cast<uint8_t>(trend.size());
    uint8_t i = 0;
    for (uint16_t t : trend) {
        v.trend[i++] = t;
    }
    return v;
}

} // namespace

// ---- the states a face can be in, as a table: the words are the product ---------------------------------

struct Golden {
    const char* name;
    void (*set)(World&);
    Mood        mood;
    const char* head;
    const char* line;
};

static const Golden kGolden[] = {
    {"night", [](World& w) { w.in.clock = Fx::clockAt(Fx::kFri, 23, 14); w.in.charging = true; }, Mood::Silent, "", ""},
    {"charging", [](World& w) { w.in.charging = true; w.in.battery = 78; }, Mood::Charging, "CHARGING", "78%"},
    {"low battery", [](World& w) { w.in.battery = 12; }, Mood::LowBattery, "LOW BATTERY", "12%"},
    {"three days out",
     [](World& w) { w.hasPlan = true; w.plan = Fx::planFile(); w.plan.end = 20261204; },
     Mood::RaceWindow, "3 DAYS OUT", "Keep it easy."},
    {"ease off", [](World& w) { w.in.figures = Fx::figures(4000, 6000); }, Mood::EaseOff, "WORK IS DONE", "Focus on recovery"},
    {"engine",
     [](World& w) { w.in.vo2Ok = true; w.in.vo2 = vo2(517, 507, {500, 507, 517}); w.in.vo2AgeSec = 7200; },
     Mood::Engine, "ENGINE +1.0", "VO2max, from X Run"},
    {"week closed", [](World& w) { w.in.streak = Fx::streakLine(4, 4, true, 5); }, Mood::WeekClosed, "WEEK COMPLETE", "5-week streak"},
    {"done today",
     [](World& w) { w.entries.push_back(Fx::session(Fx::kTue, Sport::Run, 35, 45, 7 * 3600)); w.in.streak = Fx::streakLine(2, 4); },
     Mood::Done, "DONE", "2 of 4 this week"},
    {"the plan today",
     [](World& w) {
         w.hasPlan = true;
         w.plan = Fx::planFile();
         Fx::addDay(w.plan, Fx::kTue, Kind::Tempo, TodayStatus::ToCome, "20 min", "4:16/km");
     },
     Mood::PlanToday, "TEMPO", "20 min 4:16/km"},
    {"the plan still on at night's edge",
     [](World& w) {
         w.in.clock = Fx::clockAt(Fx::kTue, 19, 30);
         w.hasPlan = true;
         w.plan = Fx::planFile();
         Fx::addDay(w.plan, Fx::kTue, Kind::Intervals, TodayStatus::ToCome, "4 x 4 min", "4:18/km");
     },
     Mood::StillOn, "STILL ON", "4 x 4 min 4:18/km"},
    {"a rest day",
     [](World& w) {
         w.hasPlan = true;
         w.plan = Fx::planFile();
         Fx::addDay(w.plan, Fx::kTue, Kind::Rest, TodayStatus::ToCome);
         Fx::addDay(w.plan, Fx::kThu, Kind::Long, TodayStatus::ToCome, "70 min", "5:40/km");
     },
     Mood::RestUp, "REST UP", "Next: Thu Long run"},
    {"sessions to go",
     [](World& w) { w.in.clock = Fx::clockAt(Fx::kThu, 9); w.in.streak = Fx::streakLine(0, 4); },
     Mood::ToGo, "4 TO GO", "4 days left this week"},
    {"fresh legs", [](World& w) { w.in.figures = Fx::figures(4000, 3000); }, Mood::FreshLegs, "FRESH LEGS", "Form +10"},
    {"a new watch", [](World& w) { w.entries.clear(); w.in.streak.show = false; }, Mood::FirstX, "FIRST X", ""},
    {"a status, nothing else to say", [](World&) {}, Mood::Status, "1 OF 4", "Form 0 steady"},
    {"a status while form is still learning", [](World& w) { w.in.figures = Fx::figures(4000, 4000, 9); }, Mood::Status, "1 OF 4",
     "Learning: day 9 of 14"},
    {"a status without Streak: the apps' own sessions", [](World& w) { w.in.streak.show = false; w.in.hasFigures = false; },
     Mood::Status, "1 SESSION", "this week"},
    {"nothing to say: no Streak and nothing this week", [](World& w) { w.in.streak.show = false; w.in.hasFigures = false; w.entries.clear();
                                                                      w.entries.push_back(Fx::session(Fx::kMon - 3, Sport::Run, 40, 50)); },
     Mood::Silent, "", ""},
    {"ease off with the plan's tempo due: the plan wins",
     [](World& w) {
         w.in.figures = Fx::figures(4000, 6000);
         w.hasPlan = true;
         w.plan = Fx::planFile();
         Fx::addDay(w.plan, Fx::kTue, Kind::Tempo, TodayStatus::ToCome, "20 min", "4:16/km");
     },
     Mood::PlanToday, "TEMPO", "20 min 4:16/km"},
};

TEST(FaceBuilder, TheGoldenStates)
{
    for (const Golden& g : kGolden) {
        World w;
        g.set(w);
        const FaceView v = w.build();
        EXPECT_EQ(v.mood, static_cast<uint8_t>(g.mood)) << g.name;
        EXPECT_STREQ(v.head, g.head) << g.name;
        EXPECT_STREQ(v.line, g.line) << g.name;
    }
}

TEST(FaceBuilder, EveryGoldenStateIsAValidFace)
{
    for (const Golden& g : kGolden) {
        World w;
        g.set(w);
        const FaceView v = w.build();
        EXPECT_LT(std::strlen(v.head), static_cast<size_t>(kHeadChars)) << g.name;
        EXPECT_LT(std::strlen(v.line), static_cast<size_t>(kLineChars)) << g.name;
        for (uint8_t i = 0; i < kDays; ++i) {
            EXPECT_EQ(v.level[i] == 0, v.fill[i] == 0) << g.name << " " << int(i);
            EXPECT_LE(v.fill[i], 100) << g.name;
            EXPECT_LE(v.move[i], 100) << g.name;
        }
        EXPECT_GE(v.today, 0) << g.name;
        EXPECT_LE(v.formMarker, 100) << g.name;
    }
}

TEST(FaceBuilder, TheViewIsTheWeekAsLived)
{
    World w(Fx::kWed, 18);
    w.entries = {Fx::session(Fx::kMon, Sport::Strength, 80, 40),   // gym floor: 120, the high at fitness 40
                 Fx::session(Fx::kTue, Sport::Run, 40, 30)};
    w.history.onSensors(Fx::kMon, 0, 45);
    w.history.onSensors(Fx::kTue, 0, 60);
    const FaceView v = w.build();
    EXPECT_EQ(v.today, 2);
    EXPECT_EQ(v.level[0], static_cast<uint8_t>(Level::High));
    EXPECT_EQ(v.level[1], static_cast<uint8_t>(Level::Low));
    EXPECT_EQ(v.level[2], static_cast<uint8_t>(Level::None));
    EXPECT_EQ(v.move[0], 75);
    EXPECT_EQ(v.move[1], 100);
    EXPECT_EQ(v.battery, 71);
    EXPECT_EQ(v.charging, 0);
}

TEST(FaceBuilder, TheBarsRiseWithFitness)
{
    // The same Tuesday run of load 30 is a bigger share of the week's "high" for a fit-less watch than a fit one.
    uint8_t fills[3];
    const uint32_t fit[3] = {1000, 3000, 6000};   // 20.00 (the floor), 30.00 and 60.00
    for (int i = 0; i < 3; ++i) {
        World w(Fx::kWed, 9);
        w.entries = {Fx::session(Fx::kTue, Sport::Run, 40, 30)};
        w.in.figures = Fx::figures(fit[i], fit[i]);
        fills[i] = w.build().fill[1];
    }
    EXPECT_EQ(fills[0], 50);   // high 60
    EXPECT_EQ(fills[1], 33);   // high 90
    EXPECT_EQ(fills[2], 17);   // high 180
}

TEST(FaceBuilder, NoStreakFigureStillGradesAWeek)
{
    World w(Fx::kWed, 9);
    w.in.hasFigures = false;
    w.in.streak.show = false;
    w.entries = {Fx::session(Fx::kTue, Sport::Run, 40, 70)};
    const FaceView v = w.build();
    EXPECT_EQ(v.level[1], static_cast<uint8_t>(Level::High));   // 70 over the new-watch high of 60
    EXPECT_EQ(v.formZone, static_cast<int8_t>(FormZone::Unknown));
}

TEST(FaceBuilder, TheNightFlagFollowsTheHour)
{
    for (uint8_t h = 0; h < 24; ++h) {
        World w(Fx::kTue, h);
        EXPECT_EQ(w.build().night, (h >= 22 || h < 6) ? 1 : 0) << int(h);
    }
}

TEST(FaceBuilder, TheXIsEarnedTheWayStreakCountsASession)
{
    World w;
    w.entries = {Fx::session(Fx::kTue, Sport::Run, 8, 20)};   // 8 minutes: under Streak's 10
    EXPECT_EQ(w.build().trained, 0);
    w.entries = {Fx::session(Fx::kTue, Sport::Run, 10, 20)};
    EXPECT_EQ(w.build().trained, 1);
    w.entries = {Fx::session(Fx::kMon, Sport::Run, 60, 80)};  // yesterday's does not count today
    EXPECT_EQ(w.build().trained, 0);

    w.entries = {Fx::session(Fx::kTue, Sport::Strength, 45, 40)};
    w.in.scope = HybridXLink::kindCode(Sport::Run);            // Streak's goal is runs only
    EXPECT_EQ(w.build().trained, 0);
    w.in.scope = HybridXLink::kScopeAny;
    EXPECT_EQ(w.build().trained, 1);
}

TEST(FaceBuilder, ARaceWindowComesFromThePlansEnd)
{
    World w;
    w.hasPlan = true;
    w.plan = Fx::planFile();
    w.plan.end = 20261208;   // seven days on
    EXPECT_EQ(w.build().mood, static_cast<uint8_t>(Mood::RaceWindow));
    EXPECT_STREQ(w.build().head, "7 DAYS OUT");
    w.plan.end = 20261209;   // eight
    EXPECT_NE(w.build().mood, static_cast<uint8_t>(Mood::RaceWindow));
    w.plan.end = 20261201;   // today
    EXPECT_STREQ(w.build().head, "RACE DAY");
    w.plan.end = 20261130;   // yesterday: the plan is over
    EXPECT_NE(w.build().mood, static_cast<uint8_t>(Mood::RaceWindow));
    w.plan.end = 20261203;
    w.plan.pausedFrom = 20261201;   // a paused plan has no race
    EXPECT_NE(w.build().mood, static_cast<uint8_t>(Mood::RaceWindow));
}

TEST(FaceBuilder, AStalePlanFileSaysNothing)
{
    World w;
    w.hasPlan = true;
    w.plan = Fx::planFile();
    w.plan.first = 20261101;   // the app has not been opened for a month
    w.plan.last  = 20261115;
    Fx::addDay(w.plan, Fx::kTue - 30, Kind::Tempo, TodayStatus::ToCome, "20 min", "4:16/km");
    const FaceView v = w.build();
    EXPECT_EQ(v.mood, static_cast<uint8_t>(Mood::Status));   // a plan from a month ago says nothing: the status does
    EXPECT_EQ(v.planned, 0);
}

TEST(FaceBuilder, TheEngineIsNewsForADay)
{
    World w;
    w.in.vo2Ok = true;
    w.in.vo2   = vo2(517, 507, {500, 507, 517});
    w.in.vo2AgeSec = 86400;
    EXPECT_EQ(w.build().mood, static_cast<uint8_t>(Mood::Engine));
    w.in.vo2AgeSec = 86401;
    EXPECT_EQ(w.build().mood, static_cast<uint8_t>(Mood::Status));
    w.in.vo2AgeSec = kNever;   // when the run ended is not known: not news
    EXPECT_EQ(w.build().mood, static_cast<uint8_t>(Mood::Status));
    w.in.vo2AgeSec = 60;
    w.in.vo2 = vo2(507, 517, {517, 507});   // it fell: no word, the number's colour says it
    FaceView v = w.build();
    EXPECT_EQ(v.mood, static_cast<uint8_t>(Mood::Status));
    EXPECT_EQ(v.vo2delta10, -10);
    w.in.vo2 = vo2(507, 0, {507});          // a first estimate has nothing before it
    v = w.build();
    EXPECT_EQ(v.vo2delta10, 0);
    EXPECT_EQ(v.vo2x10, 507);
    w.in.vo2Ok = false;                     // X Run not installed
    v = w.build();
    EXPECT_EQ(v.vo2x10, 0);
    EXPECT_EQ(v.trendCount, 0);
}

TEST(FaceBuilder, TheVo2TrendIsScaledToTheBars)
{
    World w;
    w.in.vo2Ok = true;
    w.in.vo2   = vo2(530, 520, {500, 510, 520, 530});
    FaceView v = w.build();
    ASSERT_EQ(v.trendCount, 4);
    EXPECT_EQ(v.trend[0], 2);     // the lowest is the shortest bar
    EXPECT_EQ(v.trend[3], 20);    // the highest the tallest
    EXPECT_LT(v.trend[0], v.trend[1]);
    EXPECT_LT(v.trend[1], v.trend[2]);

    w.in.vo2 = vo2(500, 500, {500, 500, 500});   // flat: mid height
    v = w.build();
    for (uint8_t i = 0; i < v.trendCount; ++i) {
        EXPECT_EQ(v.trend[i], 11);
    }

    RunVo2::Glance::View many;
    many.hasData = true;
    many.vo2x10  = 500;
    many.count   = 12;                            // more than the face draws: the latest ten
    for (uint8_t i = 0; i < 12; ++i) {
        many.trend[i] = static_cast<uint16_t>(400 + i * 5);
    }
    w.in.vo2 = many;
    v = w.build();
    EXPECT_EQ(v.trendCount, kTrendMax);
}

TEST(FaceBuilder, WithoutAClockOnlyTheWatchsOwnVoiceSpeaks)
{
    World w;
    w.in.clock = ClockData();
    w.in.streak.show = false;   // Streak's week cannot be projected without a date (FamilyReader)
    w.entries.clear();
    FaceView v = w.build();
    EXPECT_EQ(v.today, -1);
    EXPECT_EQ(v.mood, static_cast<uint8_t>(Mood::Silent));
    EXPECT_EQ(v.trained, 0);
    for (uint8_t i = 0; i < kDays; ++i) {
        EXPECT_EQ(v.level[i], 0);
    }
    w.in.charging = true;
    v = w.build();
    EXPECT_EQ(v.mood, static_cast<uint8_t>(Mood::Charging));
    EXPECT_EQ(v.charging, 1);
}

TEST(FaceBuilder, ToleratesNoHistoryAndNoEntries)
{
    World w;
    w.in.history = nullptr;
    w.entries.clear();
    FaceInputs in = w.in;
    in.entries = nullptr;
    in.entryCount = 0;
    const FaceView v = buildFace(in);
    EXPECT_EQ(v.move[0], 0);
    EXPECT_EQ(v.today, 1);
}

TEST(FaceBuilder, TheFormBandComesFromStreaksFigures)
{
    World w;
    w.in.figures = Fx::figures(4000, 4300);   // -7.5%
    FaceView v = w.build();
    EXPECT_EQ(v.formZone, static_cast<int8_t>(FormZone::Steady));
    EXPECT_GE(v.formMarker, 50);
    EXPECT_LE(v.formMarker, 75);
    w.in.figures = Fx::figures(4000, 4300, 9);   // still learning
    EXPECT_EQ(w.build().formZone, static_cast<int8_t>(FormZone::Unknown));
    w.in.hasFigures = false;                     // Streak not installed
    EXPECT_EQ(w.build().formZone, static_cast<int8_t>(FormZone::Unknown));
}

// ---- reading X Run's file ---------------------------------------------------------------------------------

TEST(FaceBuilder, ReadsWhenXRunsLatestRunEnded)
{
    const char* ok = "{\"v\":2,\"vo2maxX10\":523,\"runs\":5,\"utc\":1791000000,\"beforeX10\":519,\"trend\":[505,512]}";
    uint32_t utc = 7;
    ASSERT_TRUE(vo2RunUtc(ok, std::strlen(ok), utc));
    EXPECT_EQ(utc, 1791000000u);

    for (const char* bad : {"", "{}", "{\"utc\":}", "{\"utc\":x}", "{\"utc\":99999999999}", "{\"utc\":"}) {
        utc = 7;
        EXPECT_FALSE(vo2RunUtc(bad, std::strlen(bad), utc)) << bad;
        EXPECT_EQ(utc, 0u) << bad;
    }
    EXPECT_FALSE(vo2RunUtc(nullptr, 0, utc));
}

TEST(FaceBuilder, AgeInSeconds)
{
    EXPECT_EQ(ageSeconds(1000, 400), 600u);
    EXPECT_EQ(ageSeconds(1000, 1000), 0u);
    EXPECT_EQ(ageSeconds(1000, 2000), kNever);   // from the future: a clock that was wrong
    EXPECT_EQ(ageSeconds(0, 400), kNever);       // no UTC yet
    EXPECT_EQ(ageSeconds(1000, 0), kNever);      // no run
}

// ---- X Energy (F5): the gauge, the morning row and TIME FOR REST --------------------------------------------

namespace
{
constexpr uint32_t kUtc = 1796900400u;   // any UTC: freshness is the file's utc against the watch's

/// World at @p hour:@p minute on Tuesday, with X Energy's file written @p ageMin minutes before.
struct EnergyWorld : World {
    HybridXLink::EnergyNow e;
    EnergyWorld(uint8_t hour, uint8_t minute, uint8_t energy, uint32_t ageMin = 5) : World(Fx::kTue, hour)
    {
        in.clock  = Fx::clockAt(Fx::kTue, hour, minute);
        in.nowUtc = kUtc + ageMin * 60u;
        e         = Fx::energyNow(kUtc, Fx::kTue, static_cast<uint16_t>(hour * 60 + minute), energy);
        in.energy = &e;
    }
};
} // namespace

TEST(FaceBuilderEnergy, WithoutXEnergyTheFaceIsAsBefore)
{
    World w(Fx::kTue, 8);
    const FaceView v = w.build();
    EXPECT_EQ(v.energy, kNoByte);
    EXPECT_EQ(v.bottom, static_cast<uint8_t>(BottomRow::Vo2));
    EXPECT_EQ(v.readiness, kNoByte);
    EXPECT_EQ(v.shortMin, kNoShort);
}

TEST(FaceBuilderEnergy, TheGaugeShowsAFreshFileOnly)
{
    EnergyWorld w(15, 0, 68, 5);
    FaceView v = w.build();
    EXPECT_EQ(v.energy, 68);
    EXPECT_EQ(v.energyShown, 1);
    EXPECT_EQ(v.energyUntil, 15 * 60 + 40);   // fresh for 45 minutes from the file's minute

    w.in.nowUtc = kUtc + HybridXLink::kEnergyNowMaxAgeSec + 60u;   // X Energy has stopped
    v = w.build();
    EXPECT_EQ(v.energy, kNoByte);
    EXPECT_EQ(v.bottom, static_cast<uint8_t>(BottomRow::Vo2));

    w.in.nowUtc = 0;   // no clock: nothing can be fresh
    EXPECT_EQ(w.build().energy, kNoByte);
}

TEST(FaceBuilderEnergy, ChargingOrOffTheWristShowsTheTrackOnly)
{
    EnergyWorld w(15, 0, 12);
    w.e.charging = true;
    FaceView v = w.build();
    EXPECT_EQ(v.energy, 12);
    EXPECT_EQ(v.energyShown, 0);
    EXPECT_NE(v.mood, static_cast<uint8_t>(Mood::Rest));   // not measured: nothing to say about it

    w.e.charging = false;
    w.e.state    = static_cast<uint8_t>(HybridXLink::EnergyState::OffWrist);
    v = w.build();
    EXPECT_EQ(v.energyShown, 0);
    EXPECT_NE(v.mood, static_cast<uint8_t>(Mood::Rest));
}

TEST(FaceBuilderEnergy, TheMorningRowFromWakingToItsEnd)
{
    // Woken at 07:00: the row until 11:00 (the default), then VO2max.
    for (const auto& c : {std::pair<int, bool>{6 * 60 + 59, false}, {7 * 60, true}, {10 * 60 + 59, true}, {11 * 60, false}}) {
        EnergyWorld w(static_cast<uint8_t>(c.first / 60), static_cast<uint8_t>(c.first % 60), 80);
        const FaceView v = w.build();
        EXPECT_EQ(v.bottom, static_cast<uint8_t>(c.second ? BottomRow::Morning : BottomRow::Vo2)) << c.first;
        if (c.second) {
            EXPECT_EQ(v.morningUntil, 11 * 60);
            EXPECT_EQ(v.readiness, 74);
            EXPECT_EQ(v.asleepMin, 392);
            EXPECT_EQ(v.shortMin, 88);
        }
    }
}

TEST(FaceBuilderEnergy, TheMorningRowEndsThreeHoursAfterALateWakeButNeverAfterTwo)
{
    EXPECT_EQ(morningEnd(7 * 60, 11), 11 * 60);
    EXPECT_EQ(morningEnd(9 * 60 + 30, 11), 12 * 60 + 30);
    EXPECT_EQ(morningEnd(12 * 60, 11), 14 * 60);
    EXPECT_EQ(morningEnd(6 * 60, 9), 9 * 60);
    EXPECT_EQ(morningEnd(5 * 60, 7), 8 * 60);

    EnergyWorld w(12, 0, 70);
    w.e.wakeMinute = 9 * 60 + 30;
    EXPECT_EQ(w.build().bottom, static_cast<uint8_t>(BottomRow::Morning));
    w.in.cfg.morningHour = 9;
    EXPECT_EQ(w.build().morningUntil, 12 * 60 + 30);
}

TEST(FaceBuilderEnergy, TheShortfallsSignAndWhatIsLeftOut)
{
    EnergyWorld w(8, 0, 90);
    w.e.asleepMin = 500;
    EXPECT_EQ(w.build().shortMin, -20);   // over the need
    w.e.needMin = 0;                      // an older X Energy: no need in the file
    EXPECT_EQ(w.build().shortMin, kNoShort);
    w.e.readinessDay = Fx::kMon;          // yesterday's readiness is not this morning's
    FaceView v = w.build();
    EXPECT_EQ(v.readiness, kNoByte);
    EXPECT_EQ(v.bottom, static_cast<uint8_t>(BottomRow::Morning));
    EXPECT_EQ(v.asleepMin, 500);
}

TEST(FaceBuilderEnergy, NoMorningRowWithoutLastNightOrWhileAsleep)
{
    EnergyWorld w(8, 0, 90);
    w.e.nightDay = Fx::kMon - 1;   // the night before last
    EXPECT_EQ(w.build().bottom, static_cast<uint8_t>(BottomRow::Vo2));
    w.e.nightDay = Fx::kMon;
    w.e.hasNight = false;
    EXPECT_EQ(w.build().bottom, static_cast<uint8_t>(BottomRow::Vo2));
    w.e.hasNight = true;
    w.e.state    = static_cast<uint8_t>(HybridXLink::EnergyState::Nap);
    EXPECT_EQ(w.build().bottom, static_cast<uint8_t>(BottomRow::Vo2));
}

TEST(FaceBuilderEnergy, TimeForRestWhenDrainedAndAwake)
{
    EnergyWorld w(16, 20, 14);
    FaceView v = w.build();
    EXPECT_EQ(v.mood, static_cast<uint8_t>(Mood::Rest));
    EXPECT_STREQ(v.head, "TIME FOR REST");
    EXPECT_STREQ(v.line, "Energy 14, drained");
    EXPECT_EQ(v.tone, static_cast<uint8_t>(Tone::Orange));

    w.e.energyX10 = 200;   // 20 is Low, not Drained
    EXPECT_NE(w.build().mood, static_cast<uint8_t>(Mood::Rest));
    w.e.energyX10 = 140;
    w.e.state = static_cast<uint8_t>(HybridXLink::EnergyState::Nap);
    EXPECT_NE(w.build().mood, static_cast<uint8_t>(Mood::Rest));
}

TEST(FaceBuilderEnergy, TimeForRestRanksAfterThePlanAndBeforeWorkIsDone)
{
    EnergyWorld w(16, 20, 10);
    w.in.figures = Fx::figures(4000, 6000);   // form far below fitness: WORK IS DONE without X Energy
    EXPECT_EQ(w.build().mood, static_cast<uint8_t>(Mood::Rest));
    w.in.energy = nullptr;
    EXPECT_EQ(w.build().mood, static_cast<uint8_t>(Mood::EaseOff));

    w.in.energy = &w.e;
    w.plan    = Fx::planFile();
    Fx::addDay(w.plan, Fx::kTue, Kind::Tempo, TodayStatus::ToCome, "20 min", "4:16/km");
    w.hasPlan = true;
    EXPECT_EQ(w.build().mood, static_cast<uint8_t>(Mood::PlanToday));   // the plan has its own rules for fatigue
}

TEST(FaceBuilderEnergy, SilentAtNight)
{
    EnergyWorld w(23, 0, 5);
    const FaceView v = w.build();
    EXPECT_EQ(v.mood, static_cast<uint8_t>(Mood::Silent));
    EXPECT_EQ(v.energy, 5);   // the gauge stays, dimmed by the GUI
}
