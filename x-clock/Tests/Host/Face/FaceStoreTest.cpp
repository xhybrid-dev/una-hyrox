#include <gtest/gtest.h>

#include <string>

#include "FaceFixtures.hpp"
#include "FaceStore.hpp"

using namespace HybridClock;

namespace
{
struct Folder {
    TreeFileSystem fs{Fx::kSandbox};
    char           scratch[kStoreScratch] = {};
};
} // namespace

TEST(FaceStore, NoConfigFileMeansTheDefaults)
{
    Folder f;
    bool found = true;
    const FaceConfig c = loadConfig(f.fs, f.scratch, sizeof(f.scratch), &found);
    EXPECT_FALSE(found);
    EXPECT_EQ(c.highX100, 300);
    EXPECT_EQ(c.light.setting, LightSetting::On);
}

TEST(FaceStore, ReadsFaceTxt)
{
    Folder f;
    f.fs.addFile("/Apps/HybridClock/face.txt", "high = 4\nlow = 0.5\nlight = off\n");
    bool found = false;
    const FaceConfig c = loadConfig(f.fs, f.scratch, sizeof(f.scratch), &found);
    EXPECT_TRUE(found);
    EXPECT_EQ(c.highX100, 400);
    EXPECT_EQ(c.lowX100, 50);
    EXPECT_EQ(c.light.setting, LightSetting::Off);
}

TEST(FaceStore, AFaceTxtTooBigIsIgnoredNotHalfRead)
{
    Folder f;
    f.fs.addFile("/Apps/HybridClock/face.txt", std::string(2000, '#') + "\nhigh = 4\n");
    bool found = true;
    const FaceConfig c = loadConfig(f.fs, f.scratch, sizeof(f.scratch), &found);
    EXPECT_FALSE(found);
    EXPECT_EQ(c.highX100, 300);
}

TEST(FaceStore, HistorySurvivesARestart)
{
    Folder f;
    DayHistory h;
    h.onSensors(100, 0, 40);
    h.onSensors(101, 0, 50);
    ASSERT_TRUE(saveHistory(f.fs, f.scratch, sizeof(f.scratch), h));
    EXPECT_TRUE(f.fs.hasFile("/Apps/HybridClock/history.txt"));
    EXPECT_FALSE(f.fs.hasFile("/Apps/HybridClock/history.new"));   // swapped in, not left behind

    DayHistory g;
    ASSERT_TRUE(loadHistory(f.fs, f.scratch, sizeof(f.scratch), g));
    EXPECT_EQ(g.activeOn(100), 40);
    EXPECT_EQ(g.activeOn(101), 50);
}

TEST(FaceStore, SavingTwiceReplacesTheFirst)
{
    Folder f;
    DayHistory h;
    h.onSensors(100, 0, 40);
    ASSERT_TRUE(saveHistory(f.fs, f.scratch, sizeof(f.scratch), h));
    h.onSensors(100, 0, 55);
    ASSERT_TRUE(saveHistory(f.fs, f.scratch, sizeof(f.scratch), h));
    DayHistory g;
    ASSERT_TRUE(loadHistory(f.fs, f.scratch, sizeof(f.scratch), g));
    EXPECT_EQ(g.activeOn(100), 55);
}

TEST(FaceStore, ARebootMidSwapLeavesTheNewCopyToRead)
{
    Folder f;
    f.fs.addFile("/Apps/HybridClock/history.new", "100,40\n101,50\n");   // history.txt was removed, the rename never ran
    DayHistory g;
    ASSERT_TRUE(loadHistory(f.fs, f.scratch, sizeof(f.scratch), g));
    EXPECT_EQ(g.activeOn(101), 50);
}

TEST(FaceStore, AGarbageHistoryFallsBackToTheNewCopyThenToNothing)
{
    Folder f;
    f.fs.addFile("/Apps/HybridClock/history.txt", "garbage");
    f.fs.addFile("/Apps/HybridClock/history.new", "100,40\n");
    DayHistory g;
    ASSERT_TRUE(loadHistory(f.fs, f.scratch, sizeof(f.scratch), g));
    EXPECT_EQ(g.activeOn(100), 40);

    Folder bad;
    bad.fs.addFile("/Apps/HybridClock/history.txt", "garbage");
    DayHistory h;
    h.onSensors(5, 0, 5);
    EXPECT_FALSE(loadHistory(bad.fs, bad.scratch, sizeof(bad.scratch), h));
    EXPECT_EQ(h.count(), 0);   // cleared, not half-loaded

    Folder none;
    EXPECT_FALSE(loadHistory(none.fs, none.scratch, sizeof(none.scratch), h));
}

TEST(FaceStore, AnEmptyHistoryIsNothingToKeep)
{
    Folder f;
    DayHistory h;
    EXPECT_TRUE(saveHistory(f.fs, f.scratch, sizeof(f.scratch), h));
    EXPECT_FALSE(f.fs.hasFile("/Apps/HybridClock/history.txt"));
}

TEST(FaceStore, AFullFortnightFitsTheScratch)
{
    Folder f;
    DayHistory h;
    for (int d = 0; d < 14; ++d) {
        h.onSensors(20000 + d, 0, 100 + d);   // the widest lines: a five digit day, a three digit minute
    }
    char buf[kStoreScratch];
    const size_t n = h.toText(buf, sizeof(buf));
    EXPECT_EQ(n, 14u * 10u);
    EXPECT_LT(n + 1, sizeof(buf));
}
