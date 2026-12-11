// Recorded weeks through X Energy's core, kept as golden files: a change to any rule or constant
// that changes what the app would say shows up as a readable diff.
//   probe_week.md    Jon's Energy Probe logs, 24 November to 5 December 2026 (SL1)
//   app_week_1.md    Jon's X Energy Data folder, 6 to 11 December 2026 (Gate SL2)
//
// To accept a change: XENERGY_UPDATE_GOLDEN=1 x-energy-host-tests --gtest_filter=Golden.*,
// then read the diff of Tests/Host/golden/ before committing.
#include <gtest/gtest.h>

#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>

#include "Replay.hpp"

namespace
{

void compareGolden(const std::string& name, const std::string& got)
{
    const std::string path = std::string(XENERGY_GOLDEN) + "/" + name;
    if (std::getenv("XENERGY_UPDATE_GOLDEN") != nullptr) {
        std::ofstream(path) << got;
        GTEST_SKIP() << "wrote " << path;
    }
    std::ifstream in(path);
    std::stringstream want;
    want << in.rdbuf();
    EXPECT_FALSE(want.str().empty()) << path << " is missing: run with XENERGY_UPDATE_GOLDEN=1";
    EXPECT_EQ(got, want.str());
}

std::string appWeekDir()
{
    return std::string(XENERGY_FIXTURES_ROOT) + "/app-week-1";
}

} // namespace

TEST(Golden, ProbeWeek)
{
    compareGolden("probe_week.md",
                  XEnergyReplay::markdown(XEnergyReplay::run(XEnergyReplay::loadProbeLogs(XENERGY_FIXTURES))));
}

TEST(Golden, AppWeek1)
{
    const XEnergyReplay::Loaded in = XEnergyReplay::loadAppData(appWeekDir());
    ASSERT_FALSE(in.minutes.empty());
    // The folder named as the repository has it, so the golden is the same on every machine.
    compareGolden("app_week_1.md",
                  XEnergyReplay::markdown(XEnergyReplay::run(in), "Tests/Host/fixtures/app-week-1"));
}

// The labels Jon's watch settled live (minutes.bin) are the batch replay's, minute for minute:
// the Tracker's promise (TrackerTest) held on a real wrist, across restarts and charging.
TEST(AppWeek, StoredLabelsEqualReplay)
{
    const XEnergyReplay::Loaded in = XEnergyReplay::loadAppData(appWeekDir());
    ASSERT_FALSE(in.minutes.empty());
    const XEnergyReplay::Agreement a = XEnergyReplay::storedAgreement(in, XEnergyReplay::run(in));
    EXPECT_GT(a.settled, 7000u);
    EXPECT_EQ(a.same, a.settled);
}
