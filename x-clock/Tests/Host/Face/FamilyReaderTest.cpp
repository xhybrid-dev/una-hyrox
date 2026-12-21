#include <gtest/gtest.h>

#include <string>

#include "FamilyReader.hpp"
#include "FaceFixtures.hpp"

using namespace HybridClock;
using HybridXLink::Sport;

namespace
{
struct Watch {
    TreeFileSystem fs{Fx::kSandbox};
    char           scratch[kFamilyScratch] = {};
    FamilyData     data;

    void put(const char* name, const std::string& text) { fs.addFile(std::string(Fx::kHx) + name, text); }
    void read(int32_t today = Fx::kTue) { readFamily(fs, scratch, sizeof(scratch), today, data); }
};

std::vector<HybridXLink::Entry> runs()
{
    return {Fx::session(Fx::kMon, Sport::Run, 40, 50), Fx::session(Fx::kTue, Sport::Run, 35, 45, 7 * 3600)};
}
} // namespace

TEST(FamilyReader, AWatchWithNoHybridXAppsReadsAsNothing)
{
    Watch w;
    w.read();
    EXPECT_EQ(w.data.entryCount, 0u);
    EXPECT_EQ(w.data.actFound, 0);
    EXPECT_FALSE(w.data.streak.show);
    EXPECT_FALSE(w.data.hasFigures);
    EXPECT_FALSE(w.data.hasPlan);
    EXPECT_FALSE(w.data.vo2Ok);
    EXPECT_FALSE(w.data.streakFound);
}

TEST(FamilyReader, ReadsEveryAppsSessions)
{
    Watch w;
    w.put("act_run.json", Fx::actText("HybridXRun", runs()));
    w.put("act_workout.json", Fx::actText("HybridXWorkout", {Fx::session(Fx::kMon, Sport::Strength, 60, 40)}));
    w.put("act_training.json", Fx::actText("HybridXTraining", {Fx::session(Fx::kTue, Sport::Run, 30, 35)}));
    w.read();
    EXPECT_EQ(w.data.actFound, 3);
    EXPECT_EQ(w.data.actRead, 3);
    EXPECT_EQ(w.data.entryCount, 4u);
}

TEST(FamilyReader, StreaksWeekAndFormComeThroughTheProjector)
{
    Watch w;
    w.put("act_run.json", Fx::actText("HybridXRun", runs()));
    w.put("streak_now.json", Fx::streakNowText(Fx::kMon, 4, 2, 6, true, 4000, 3000));
    w.read();
    ASSERT_TRUE(w.data.streakFound);
    ASSERT_TRUE(w.data.streakRead);
    EXPECT_TRUE(w.data.streak.show);
    EXPECT_EQ(w.data.streak.target, 4);
    EXPECT_GE(w.data.streak.done, 2);   // the two Streak counted, and Tuesday's run it has not
    EXPECT_EQ(w.data.minMinutes, 10);
    EXPECT_EQ(w.data.scope, HybridXLink::kScopeAny);
    ASSERT_TRUE(w.data.hasFigures);
    EXPECT_GT(w.data.figures.fitnessX100, 0u);
}

TEST(FamilyReader, WithoutStreakThereIsNoLineAndNoFigures)
{
    Watch w;
    w.put("act_run.json", Fx::actText("HybridXRun", runs()));
    w.read();
    EXPECT_FALSE(w.data.streak.show);
    EXPECT_FALSE(w.data.hasFigures);
    EXPECT_EQ(w.data.entryCount, 2u);   // the sessions still grade the rim
}

TEST(FamilyReader, WithoutADateThereIsNoProjection)
{
    Watch w;
    w.put("act_run.json", Fx::actText("HybridXRun", runs()));
    w.put("streak_now.json", Fx::streakNowText(Fx::kMon, 4, 2, 6, true));
    w.read(-1);
    EXPECT_TRUE(w.data.streakRead);
    EXPECT_FALSE(w.data.streak.show);
    EXPECT_FALSE(w.data.hasFigures);
    EXPECT_EQ(w.data.entryCount, 2u);
}

TEST(FamilyReader, ReadsThePlanAndTheVo2max)
{
    Watch w;
    XTraining::TodayData p = Fx::planFile();
    Fx::addDay(p, Fx::kTue, XTraining::Kind::Tempo, XTraining::TodayStatus::ToCome, "20 min", "4:16/km");
    w.put("training_today.json", Fx::planText(p));
    w.put("vo2max.json", Fx::kVo2Json);
    w.read();
    ASSERT_TRUE(w.data.hasPlan);
    ASSERT_NE(w.data.plan.find(20261201), nullptr);
    EXPECT_STREQ(w.data.plan.find(20261201)->what, "20 min");
    ASSERT_TRUE(w.data.vo2Ok);
    EXPECT_EQ(w.data.vo2.vo2x10, 523);
    EXPECT_EQ(w.data.vo2.beforeX10, 519);
    EXPECT_EQ(w.data.vo2RunUtc, 1791000000u);
}

TEST(FamilyReader, FilesThatDoNotReadAreAbsentNeverACrash)
{
    Watch w;
    w.put("act_run.json", "{not json at all");
    w.put("act_race.json", std::string(300, 'x'));
    w.put("streak_now.json", "{\"v\":9}");
    w.put("training_today.json", "[]");
    w.put("vo2max.json", "{\"v\":1}");
    w.read();
    EXPECT_EQ(w.data.actFound, 2);
    EXPECT_EQ(w.data.actRead, 0);
    EXPECT_EQ(w.data.entryCount, 0u);
    EXPECT_TRUE(w.data.streakFound);
    EXPECT_FALSE(w.data.streakRead);
    EXPECT_FALSE(w.data.streak.show);
    EXPECT_TRUE(w.data.planFound);
    EXPECT_FALSE(w.data.hasPlan);
    EXPECT_TRUE(w.data.vo2Found);
    EXPECT_FALSE(w.data.vo2Ok);
}

TEST(FamilyReader, AFileBiggerThanTheScratchIsRefusedNotParsedCut)
{
    TreeFileSystem fs(Fx::kSandbox);
    fs.addFile("/Apps/SharedData/HybridX/act_run.json", std::string(5000, ' '));
    char buf[128];
    const FileText t = readText(fs, "../SharedData/HybridX/act_run.json", buf, sizeof(buf));
    EXPECT_TRUE(t.exists);
    EXPECT_TRUE(t.truncated);
    EXPECT_FALSE(t.ok);
    EXPECT_STREQ(buf, "");
}

TEST(FamilyReader, ReadsAMissingFileAsMissing)
{
    TreeFileSystem fs(Fx::kSandbox);
    char buf[64] = "x";
    const FileText t = readText(fs, "face.txt", buf, sizeof(buf));
    EXPECT_FALSE(t.exists);
    EXPECT_FALSE(t.ok);
    EXPECT_STREQ(buf, "");
    EXPECT_FALSE(readText(fs, nullptr, buf, sizeof(buf)).ok);
    EXPECT_FALSE(readText(fs, "face.txt", nullptr, 0).ok);
}

TEST(FamilyReader, HandsTheBuilderWhatItNeeds)
{
    Watch w;
    w.put("act_run.json", Fx::actText("HybridXRun", runs()));
    w.put("streak_now.json", Fx::streakNowText(Fx::kMon, 4, 2, 6, true, 4000, 3000));
    w.put("vo2max.json", Fx::kVo2Json);
    w.read();

    FaceInputs in;
    applyFamily(w.data, 1791000000u + 3600u, in);
    EXPECT_EQ(in.entryCount, 2u);
    EXPECT_TRUE(in.streak.show);
    EXPECT_TRUE(in.hasFigures);
    EXPECT_EQ(in.plan, nullptr);
    EXPECT_TRUE(in.vo2Ok);
    EXPECT_EQ(in.vo2AgeSec, 3600u);   // X Run's last run ended an hour ago

    applyFamily(w.data, 0, in);       // no UTC yet: its age is not known, so it is not news
    EXPECT_EQ(in.vo2AgeSec, kNever);
}

TEST(FamilyReader, TheWholeFamilyBuildsAFace)
{
    // From files to a headline, through the same path the service takes.
    Watch w;
    w.put("act_run.json", Fx::actText("HybridXRun", runs()));
    w.put("streak_now.json", Fx::streakNowText(Fx::kMon, 4, 0, 6, true, 4000, 3900));
    w.read();
    FaceInputs in;
    in.clock   = Fx::clockAt(Fx::kTue, 18, 42);
    in.battery = 71;
    DayHistory h;
    in.history = &h;
    applyFamily(w.data, 0, in);
    const FaceView v = buildFace(in);
    EXPECT_EQ(v.trained, 1);   // Tuesday's 35 minute run is over Streak's 10
    EXPECT_EQ(v.mood, static_cast<uint8_t>(Mood::Done));
    EXPECT_STREQ(v.head, "DONE");
    EXPECT_EQ(v.level[0] != 0, true);
}

TEST(FamilyReader, ReadsXEnergysFileAndPassesItOn)
{
    Watch w;
    w.read();
    EXPECT_FALSE(w.data.energyFound);
    EXPECT_FALSE(w.data.energyRead);
    FaceInputs in;
    applyFamily(w.data, 1796900400u, in);
    EXPECT_EQ(in.energy, nullptr);

    w.put("energy_now.json", Fx::energyText(Fx::energyNow(1796900400u, Fx::kTue, 8 * 60, 68)));
    w.read();
    EXPECT_TRUE(w.data.energyFound);
    ASSERT_TRUE(w.data.energyRead);
    EXPECT_EQ(w.data.energy.energyX10, 680);
    EXPECT_EQ(w.data.energy.needMin, 480);
    applyFamily(w.data, 1796900700u, in);
    ASSERT_EQ(in.energy, &w.data.energy);
    EXPECT_EQ(in.nowUtc, 1796900700u);

    w.put("energy_now.json", "{\"v\":1,\"utc\":");
    w.read();
    EXPECT_TRUE(w.data.energyFound);
    EXPECT_FALSE(w.data.energyRead);
}
