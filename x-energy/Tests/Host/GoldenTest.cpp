// The probe week's summary through X Energy's core, kept as a golden file: a change to any rule
// or constant that changes what the app would say shows up as a readable diff.
//
// To accept a change: XENERGY_UPDATE_GOLDEN=1 x-energy-host-tests --gtest_filter=Golden.*,
// then read the diff of Tests/Host/golden/ before committing.
#include <gtest/gtest.h>

#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>

#include "Replay.hpp"

TEST(Golden, ProbeWeek)
{
    const std::string path = std::string(XENERGY_GOLDEN) + "/probe_week.md";
    const std::string got =
        XEnergyReplay::markdown(XEnergyReplay::run(XEnergyReplay::loadProbeLogs(XENERGY_FIXTURES)));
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
