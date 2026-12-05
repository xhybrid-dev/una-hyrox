// Four weeks of nights and days, and the CSV lines (History.hpp).
#include <gtest/gtest.h>

#include <algorithm>
#include <cstring>
#include <string>

#include "History.hpp"

using namespace XEnergy;

// The probe's CivilDate.hpp comes first on the tests' include path, so the dates as numbers.
constexpr int32_t kDec3 = 20790;   // 2026-12-03
constexpr int32_t kDec4 = 20791;

namespace
{
NightRecord sampleNight()
{
    NightRecord r;
    r.day = kDec3;
    NightReport& rp = r.report;
    rp.found = true;
    rp.startDay = r.day;
    rp.startMinute = 23 * 60 + 12;
    rp.endDay = r.day + 1;
    rp.endMinute = 6 * 60 + 48;
    rp.asleepMin = 431;
    rp.wasoMin = 25;
    rp.awakenings = 2;
    rp.efficiencyPct = 95;
    rp.sleepHrX10 = 478;
    rp.lowest30X10 = 441;
    rp.floorMin = 3;
    rp.tempX10 = 312;
    r.energyBed = 31;
    r.energyWake = 78;
    r.readiness.valid = true;
    r.readiness.score = 82;
    r.readiness.heartKnown = true;
    r.readiness.driver = Driver::ShortNight;
    r.debt7 = 75;
    r.baselineSleepX10 = 450;
    r.restingUsed = 58;
    r.motion = true;
    return r;
}
} // namespace

TEST(History, NightLine)
{
    char buf[256];
    const size_t n = nightCsvLine(sampleNight(), buf, sizeof(buf));
    ASSERT_GT(n, 0u);
    EXPECT_EQ(std::string(buf),
              "2026-12-03,1,2026-12-03T23:12,2026-12-04T06:48,431,25,2,95,478,441,3,312,0,0,31,78,82,short_night,75,"
              "450,58,1\n");
    // As many fields as the header.
    const auto commas = [](const char* s) { return std::count(s, s + std::strlen(s), ','); };
    EXPECT_EQ(commas(buf), commas(kNightsCsvHeader));
    NightRecord none;
    none.day = kDec4;
    none.readiness.driver = Driver::NoNight;
    ASSERT_GT(nightCsvLine(none, buf, sizeof(buf)), 0u);
    EXPECT_EQ(commas(buf), commas(kNightsCsvHeader));
    EXPECT_EQ(std::string(buf), "2026-12-04,0,,,,,,,,,,,,,,,,no_night,0,0,0,0\n");
    EXPECT_EQ(nightCsvLine(sampleNight(), buf, 20), 0u);   // too small: nothing
    EXPECT_EQ(buf[0], '\0');
}

TEST(History, DayLine)
{
    DayRecord d;
    d.day = kDec4;
    d.restingX10 = 590;
    d.any = true;
    d.energyMin = 22;
    d.energyMax = 78;
    d.energyEnd = 30;
    d.spellCount = 2;
    d.spells[0].kind = SpellKind::Nap;
    d.spells[0].startMinute = 14 * 60 + 13;
    d.spells[0].minutes = 25;
    d.spells[0].hr = 52;
    d.spells[1].kind = SpellKind::RaisedRest;
    d.spells[1].startMinute = 17 * 60 + 2;
    d.spells[1].minutes = 12;
    d.spells[1].hr = 81;
    d.napMin = 25;
    d.raisedMin = 12;
    char buf[256];
    ASSERT_GT(dayCsvLine(d, buf, sizeof(buf)), 0u);
    EXPECT_EQ(std::string(buf), "2026-12-04,590,22,78,30,25,0,12,nap@14:13/25/52;raised@17:02/12/81\n");
    const DayBrief b = briefOf(d);
    EXPECT_TRUE(b.any());
    EXPECT_EQ(b.naps, 1);
    EXPECT_EQ(b.raisedMin, 12);
}

TEST(History, KeepsTheLastFourWeeksNewestFirst)
{
    History h;
    NightRecord r = sampleNight();
    for (int k = 0; k < 30; ++k) {
        r.day = 20000 + k;
        r.report.found = k % 3 != 0;
        r.report.asleepMin = static_cast<uint16_t>(400 + k);
        h.add(briefOf(r));
    }
    EXPECT_EQ(h.nights(), History::kKeep);
    EXPECT_EQ(h.night(0).day, 20029);
    EXPECT_EQ(h.night(27).day, 20002);
    EXPECT_EQ(h.night(28).day, 0);   // beyond: empty
    uint16_t asleep[7];
    // The newest seven: days 20023-20029, of which 20025 and 20028 were not found.
    const size_t n = h.asleepMinutes(7, asleep, 7);
    ASSERT_EQ(n, 5u);
    EXPECT_EQ(asleep[0], 423);
    EXPECT_EQ(asleep[4], 429);
    EXPECT_EQ(h.night(0).readiness, 82);
    EXPECT_TRUE(h.night(0).found());
}
