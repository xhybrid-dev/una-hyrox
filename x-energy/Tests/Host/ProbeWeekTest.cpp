// Jon's probe week (24 November to 5 December 2026) through X Energy's core: what the SL0
// findings say must hold (x-energy/docs/NOTES.md, "Gate SL0: the week", "Off the wrist").
#include <gtest/gtest.h>

#include <cstdlib>
#include <string>

#include "Replay.hpp"

using namespace XEnergy;
using namespace XEnergyReplay;

namespace
{

const Result& week()
{
    static const Result r = run(loadProbeLogs(XENERGY_FIXTURES));
    return r;
}

const NightOut* nightOf(const std::string& date)
{
    for (const NightOut& n : week().nights) {
        if (dateText(n.day) == date) {
            return &n;
        }
    }
    return nullptr;
}

int minutesBetween(uint16_t a, uint16_t b)
{
    // Clock distance, across midnight.
    const int d = std::abs(static_cast<int>(a) - static_cast<int>(b)) % 1440;
    return d > 720 ? 1440 - d : d;
}

size_t indexAt(const std::string& local)
{
    const Result& r = week();
    for (size_t i = 0; i < r.minutes.size(); ++i) {
        if (dateText(r.minutes[i].day) + "T" + clockText(r.minutes[i].minuteOfDay) == local) {
            return i;
        }
    }
    return SIZE_MAX;
}

} // namespace

TEST(ProbeWeek, LoadsEveryRow)
{
    const Result& r = week();
    EXPECT_GT(r.minutes.size(), 13000u);
    EXPECT_EQ(r.nights.size(), r.days.size());
    EXPECT_EQ(r.nights.size(), 12u);
}

TEST(ProbeWeek, NightsWithMovementAreFoundNearTheCrudeWindows)
{
    // The probe report's crude windows (NOTES "Gate SL0: the week"): asleep, woke.
    struct Expect {
        const char* night;
        uint16_t    asleep;
        uint16_t    woke;
        int         onsetTol;
    } const kNights[] = {
        {"2026-11-24", 22 * 60 + 59, 7 * 60 + 59, 30},
        {"2026-11-26", 23 * 60 + 25, 7 * 60 + 41, 30},
        {"2026-11-28", 0 * 60 + 31, 7 * 60 + 51, 30},
        {"2026-12-02", 23 * 60 + 22, 7 * 60 + 22, 30},
        // The crude window began at 22:23; the evening was still at 55 to 80 bpm and the core
        // starts the night at 00:48 (Jon to say at the SL1 gate).
        {"2026-12-04", 22 * 60 + 23, 7 * 60 + 8, 150},
    };
    for (const Expect& e : kNights) {
        const NightOut* n = nightOf(e.night);
        ASSERT_NE(n, nullptr) << e.night;
        ASSERT_TRUE(n->report.found) << e.night;
        EXPECT_LE(minutesBetween(n->report.startMinute, e.asleep), e.onsetTol) << e.night;
        EXPECT_LE(minutesBetween(n->report.endMinute, e.woke), 30) << e.night;
        EXPECT_GE(n->report.asleepMin, 4 * 60) << e.night;
    }
}

TEST(ProbeWeek, NightsWithoutMovementSayNoData)
{
    for (const char* d : {"2026-11-25", "2026-11-27", "2026-11-29", "2026-11-30", "2026-12-01", "2026-12-03"}) {
        const NightOut* n = nightOf(d);
        ASSERT_NE(n, nullptr) << d;
        EXPECT_FALSE(n->report.found) << d;
        EXPECT_FALSE(n->motion) << d;
    }
}

TEST(ProbeWeek, ChargerStretchesAreOffTheWristAndSleepNeverIs)
{
    const Result& r = week();
    for (const char* t : {"2026-11-28T19:00", "2026-11-28T20:00", "2026-12-05T10:30"}) {
        const size_t i = indexAt(t);
        ASSERT_NE(i, SIZE_MAX) << t;
        EXPECT_EQ(r.labels[i], Label::OffWrist) << t;
    }
    for (const NightOut& n : r.nights) {
        if (!n.report.found) {
            continue;
        }
        for (size_t i = 0; i < r.minutes.size(); ++i) {
            if (r.minutes[i].utc >= n.report.startUtc && r.minutes[i].utc < n.report.endUtc) {
                EXPECT_NE(r.labels[i], Label::OffWrist) << dateText(n.day) << " " << i;
            }
        }
    }
}

TEST(ProbeWeek, TheSaturdayNapIsFound)
{
    // 5 December 14:52-15:22 at 46 bpm (NOTES "Naps, rest").
    const size_t i = indexAt("2026-12-05T15:05");
    ASSERT_NE(i, SIZE_MAX);
    EXPECT_EQ(week().labels[i], Label::Nap);
}

TEST(ProbeWeek, EnergyStaysInRangeAndNightsCharge)
{
    const Result& r = week();
    for (int32_t e : r.energy) {
        EXPECT_GE(e, 0);
        EXPECT_LE(e, EnergyModel::kMax);
    }
    for (const NightOut& n : r.nights) {
        if (n.report.found && n.report.asleepMin >= 4 * 60) {
            EXPECT_GT(n.energyWake, n.energyBed + 30) << dateText(n.day);
            EXPECT_GE(n.energyWake, 70) << dateText(n.day);
        }
    }
}

TEST(ProbeWeek, TheFloorIsCounted)
{
    // Heart rate sat on 40 bpm through much of 26 November's night.
    const NightOut* n = nightOf("2026-11-26");
    ASSERT_NE(n, nullptr);
    EXPECT_GT(n->report.floorMin, 120);
}
