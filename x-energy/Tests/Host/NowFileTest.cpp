// When X Energy rewrites energy_now.json (NowFile.hpp; NOTES "SL3").
#include <gtest/gtest.h>

#include "Minute.hpp"
#include "NowFile.hpp"

using namespace XEnergy;
using HybridXLink::EnergyNow;

namespace
{

EnergyNow at(uint32_t utc, uint16_t energyX10)
{
    EnergyNow e;
    e.utc = utc;
    e.day = static_cast<int32_t>(utc / 86400u);
    e.minute = static_cast<uint16_t>((utc % 86400u) / 60u);
    e.energyX10 = energyX10;
    e.state = static_cast<uint8_t>(Label::Awake);
    e.learnNights = 3;
    return e;
}

constexpr uint32_t kT = 1796900400u;

} // namespace

TEST(NowFile, TheFirstIsAlwaysWritten)
{
    EXPECT_TRUE(nowFileDue(false, EnergyNow{}, 0, at(kT, 500)));
}

TEST(NowFile, EnergyAtMostEveryFiveMinutes)
{
    const EnergyNow last = at(kT, 500);
    EXPECT_FALSE(nowFileDue(true, last, kT, at(kT + 60, 500)));    // nothing new
    EXPECT_FALSE(nowFileDue(true, last, kT, at(kT + 240, 490)));   // new, but too soon
    EXPECT_TRUE(nowFileDue(true, last, kT, at(kT + 300, 490)));
    EXPECT_FALSE(nowFileDue(true, last, kT, at(kT + 600, 500)));   // back where it was
}

TEST(NowFile, TheRestAtOnce)
{
    const EnergyNow last = at(kT, 500);
    EnergyNow next = at(kT + 60, 500);
    next.state = static_cast<uint8_t>(Label::Rest);
    EXPECT_TRUE(nowFileDue(true, last, kT, next));
    next = at(kT + 60, 500);
    next.charging = true;
    EXPECT_TRUE(nowFileDue(true, last, kT, next));
    next = at(kT + 60, 500);
    next.hasReadiness = true;
    next.readinessDay = next.day;
    next.readiness = 70;
    EXPECT_TRUE(nowFileDue(true, last, kT, next));
    EnergyNow settled = next;
    EXPECT_FALSE(nowFileDue(true, next, kT + 60, settled));
    settled.soFar = true;
    EXPECT_TRUE(nowFileDue(true, next, kT + 60, settled));
}

TEST(NowFile, RefreshedSoReadersSeeItFresh)
{
    const EnergyNow last = at(kT, 500);
    EXPECT_FALSE(nowFileDue(true, last, kT, at(kT + HybridXLink::kEnergyNowRefreshSec - 60, 500)));
    EXPECT_TRUE(nowFileDue(true, last, kT, at(kT + HybridXLink::kEnergyNowRefreshSec, 500)));
}

TEST(NowFile, AClockThatWentBackRewrites)
{
    const EnergyNow last = at(kT, 500);
    EXPECT_TRUE(nowFileDue(true, last, kT, at(kT - 3600, 500)));
}
