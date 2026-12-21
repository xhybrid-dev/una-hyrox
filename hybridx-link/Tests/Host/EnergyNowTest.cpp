// X Energy's figures for the family (EnergyNow): the file, its checks, and what a reader takes.

#include <gtest/gtest.h>

#include <cstring>
#include <string>

#include "EnergyNow.hpp"

using namespace HybridXLink;

namespace
{

constexpr int32_t  kDay = 20797;                                   // Wednesday 9 December 2026
constexpr uint32_t kUtc = static_cast<uint32_t>(kDay) * 86400u + 15u * 3600u + 5u * 60u;   // 15:05

EnergyNow afternoon()
{
    EnergyNow e;
    e.utc           = kUtc;
    e.day           = kDay;
    e.minute        = 15 * 60 + 5;
    e.energyX10     = 683;
    e.state         = static_cast<uint8_t>(EnergyState::Rest);
    e.learnNights   = 3;
    e.hasNight      = true;
    e.nightDay      = kDay - 1;
    e.bedMinute     = 22 * 60 + 49;
    e.wakeMinute    = 7 * 60 + 21;
    e.asleepMin     = 359;
    e.wakeEnergyX10 = 810;
    e.nightSettled  = true;
    e.hasReadiness  = true;
    e.readinessDay  = kDay;
    e.readiness     = 63;
    e.driver        = static_cast<uint8_t>(EnergyDriver::SleepDebt);
    return e;
}

std::string encoded(const EnergyNow& e)
{
    char buf[kEnergyNowMaxBytes];
    const size_t n = encodeEnergyNow(e, buf, sizeof(buf));
    return std::string(buf, n);
}

}  // namespace

TEST(EnergyNow, RoundTrips)
{
    const EnergyNow e = afternoon();
    const std::string text = encoded(e);
    ASSERT_FALSE(text.empty());
    EXPECT_EQ(text, "{\"v\":1,\"utc\":1796915100,\"day\":20797,\"min\":905,\"e\":683,\"lab\":5,\"chg\":0,\"ln\":3,"
                    "\"n\":[20796,1369,441,359,810,1],\"r\":[20797,63,4,0]}");
    EnergyNow back;
    ASSERT_TRUE(decodeEnergyNow(text.data(), text.size(), back));
    EXPECT_FALSE(energyNowDiffers(e, back));
    EXPECT_EQ(back.utc, e.utc);
    EXPECT_EQ(back.day, e.day);
    EXPECT_EQ(back.minute, e.minute);
}

TEST(EnergyNow, TheOptionalPartsAreOptional)
{
    EnergyNow e = afternoon();
    e.hasNight     = false;
    e.hasReadiness = false;
    e.learnNights  = 1;
    const std::string text = encoded(e);
    EXPECT_EQ(text.find("\"n\""), std::string::npos);
    EXPECT_EQ(text.find("\"r\""), std::string::npos);
    EnergyNow back;
    ASSERT_TRUE(decodeEnergyNow(text.data(), text.size(), back));
    EXPECT_FALSE(back.hasNight);
    EXPECT_FALSE(back.hasReadiness);
    EXPECT_EQ(back.learnNights, 1);
}

TEST(EnergyNow, RefusesOutOfRange)
{
    char buf[kEnergyNowMaxBytes];
    EnergyNow e = afternoon();
    e.energyX10 = 1001;
    EXPECT_EQ(encodeEnergyNow(e, buf, sizeof(buf)), 0u);
    EXPECT_EQ(buf[0], '\0');
    e = afternoon();
    e.state = kEnergyStateCount;
    EXPECT_EQ(encodeEnergyNow(e, buf, sizeof(buf)), 0u);
    e = afternoon();
    e.readiness = 101;
    EXPECT_EQ(encodeEnergyNow(e, buf, sizeof(buf)), 0u);
    e = afternoon();
    e.minute = 1440;
    EXPECT_EQ(encodeEnergyNow(e, buf, sizeof(buf)), 0u);
    // Too small a buffer: nothing half written.
    EXPECT_EQ(encodeEnergyNow(afternoon(), buf, 40), 0u);
    EXPECT_EQ(buf[0], '\0');
}

TEST(EnergyNow, DecodeRefusesGarbage)
{
    EnergyNow out;
    out.energyX10 = 5;
    const char* bad[] = {
        "",
        "not json",
        "{\"v\":2,\"utc\":1,\"day\":1,\"min\":1,\"e\":1,\"lab\":1,\"chg\":0,\"ln\":0}",
        "{\"v\":1,\"utc\":1,\"day\":1,\"min\":1440,\"e\":1,\"lab\":1,\"chg\":0,\"ln\":0}",
        "{\"v\":1,\"utc\":1,\"day\":1,\"min\":1,\"e\":1001,\"lab\":1,\"chg\":0,\"ln\":0}",
        "{\"v\":1,\"utc\":1,\"day\":1,\"min\":1,\"e\":-1,\"lab\":1,\"chg\":0,\"ln\":0}",
        "{\"v\":1,\"utc\":1,\"day\":1,\"min\":1,\"e\":1,\"lab\":8,\"chg\":0,\"ln\":0}",
        "{\"v\":1,\"utc\":1,\"day\":1,\"min\":1,\"e\":1,\"lab\":1,\"chg\":2,\"ln\":0}",
        "{\"v\":1,\"utc\":1,\"day\":1,\"min\":1,\"e\":1,\"lab\":1,\"chg\":0}",
    };
    for (const char* t : bad) {
        EXPECT_FALSE(decodeEnergyNow(t, std::strlen(t), out)) << t;
        EXPECT_EQ(out.energyX10, 0) << t;
    }
    EXPECT_FALSE(decodeEnergyNow(nullptr, 4, out));
}

TEST(EnergyNow, ABadOptionalPartIsDroppedAlone)
{
    const char* t = "{\"v\":1,\"utc\":1796915100,\"day\":20797,\"min\":905,\"e\":683,\"lab\":5,\"chg\":0,\"ln\":3,"
                    "\"n\":[20796,1369,441,359,810],\"r\":[20797,163,4,0]}";
    EnergyNow e;
    ASSERT_TRUE(decodeEnergyNow(t, std::strlen(t), e));
    EXPECT_EQ(e.energyX10, 683);
    EXPECT_FALSE(e.hasNight);       // five fields, not six
    EXPECT_FALSE(e.hasReadiness);   // 163
}

TEST(EnergyNow, TheSleepNeedIsOptional)
{
    // Hybrid Clock F5: X Energy adds the wearer's sleep need, so a reader can set last night against it.
    EnergyNow e = afternoon();
    e.needMin = 480;
    const std::string text = encoded(e);
    EXPECT_EQ(text, "{\"v\":1,\"utc\":1796915100,\"day\":20797,\"min\":905,\"e\":683,\"lab\":5,\"chg\":0,\"ln\":3,"
                    "\"need\":480,\"n\":[20796,1369,441,359,810,1],\"r\":[20797,63,4,0]}");
    EnergyNow back;
    ASSERT_TRUE(decodeEnergyNow(text.data(), text.size(), back));
    EXPECT_EQ(back.needMin, 480);
    EXPECT_FALSE(energyNowDiffers(e, back));
    // A change of need alone is worth a write.
    EnergyNow other = e;
    other.needMin = 450;
    EXPECT_TRUE(energyNowDiffers(e, other));
    // An older file has no need, and reads as before.
    const std::string old = encoded(afternoon());
    EXPECT_EQ(old.find("need"), std::string::npos);
    ASSERT_TRUE(decodeEnergyNow(old.data(), old.size(), back));
    EXPECT_EQ(back.needMin, 0);
    EXPECT_TRUE(back.hasNight);
}

TEST(EnergyNow, AnOutOfRangeNeedIsDroppedAlone)
{
    char buf[kEnergyNowMaxBytes];
    EnergyNow e = afternoon();
    e.needMin = 179;
    EXPECT_EQ(encodeEnergyNow(e, buf, sizeof(buf)), 0u);
    e.needMin = 721;
    EXPECT_EQ(encodeEnergyNow(e, buf, sizeof(buf)), 0u);
    const char* t = "{\"v\":1,\"utc\":1796915100,\"day\":20797,\"min\":905,\"e\":683,\"lab\":5,\"chg\":0,\"ln\":3,"
                    "\"need\":9999,\"n\":[20796,1369,441,359,810,1]}";
    EnergyNow back;
    ASSERT_TRUE(decodeEnergyNow(t, std::strlen(t), back));
    EXPECT_EQ(back.needMin, 0);
    EXPECT_TRUE(back.hasNight);
}

TEST(EnergyNow, TheLongestFileFits)
{
    // Every field at its widest: the file must still fit kEnergyNowMaxBytes.
    EnergyNow e;
    e.utc = 0xFFFFFFFFu;
    e.day = 49999;
    e.minute = 1439;
    e.energyX10 = 1000;
    e.state = kEnergyStateCount - 1;
    e.charging = true;
    e.learnNights = 3;
    e.needMin = 720;
    e.hasNight = true;
    e.nightDay = 49999;
    e.bedMinute = 1439;
    e.wakeMinute = 1439;
    e.asleepMin = 1440;
    e.wakeEnergyX10 = 1000;
    e.nightSettled = true;
    e.hasReadiness = true;
    e.readinessDay = 49999;
    e.readiness = 100;
    e.driver = kEnergyDriverCount - 1;
    e.soFar = true;
    char buf[kEnergyNowMaxBytes];
    EXPECT_GT(encodeEnergyNow(e, buf, sizeof(buf)), 0u);
}

TEST(EnergyNow, DiffersIgnoresTheClock)
{
    const EnergyNow a = afternoon();
    EnergyNow b = a;
    b.utc += 60;
    b.minute += 1;
    EXPECT_FALSE(energyNowDiffers(a, b));
    b.energyX10 -= 1;
    EXPECT_TRUE(energyNowDiffers(a, b));
    b = a;
    b.charging = true;
    EXPECT_TRUE(energyNowDiffers(a, b));
    b = a;
    b.soFar = true;
    EXPECT_TRUE(energyNowDiffers(a, b));
    b = a;
    b.wakeEnergyX10 = 0;
    EXPECT_TRUE(energyNowDiffers(a, b));
}

TEST(EnergyNow, FreshForFortyFiveMinutes)
{
    const EnergyNow e = afternoon();
    EXPECT_TRUE(energyFresh(e, kUtc));
    EXPECT_TRUE(energyFresh(e, kUtc + kEnergyNowMaxAgeSec));
    EXPECT_FALSE(energyFresh(e, kUtc + kEnergyNowMaxAgeSec + 1));
    EXPECT_TRUE(energyFresh(e, kUtc - kEnergyNowAheadSec));        // the minute has just started
    EXPECT_FALSE(energyFresh(e, kUtc - kEnergyNowAheadSec - 1));   // the clock went back
    EXPECT_FALSE(energyFresh(e, 0));                               // no clock
    EXPECT_LT(kEnergyNowRefreshSec, kEnergyNowMaxAgeSec);          // a running X Energy is always fresh
}

TEST(EnergyNow, FiguresForASession)
{
    const EnergyNow e = afternoon();
    EnergyFigures f = energyFigures(e, kUtc + 600, kDay);
    EXPECT_TRUE(f.hasEnergy);
    EXPECT_EQ(f.energy, 68);
    EXPECT_EQ(f.state, static_cast<uint8_t>(EnergyState::Rest));
    EXPECT_TRUE(f.hasReadiness);
    EXPECT_EQ(f.readiness, 63);
    EXPECT_EQ(f.driver, static_cast<uint8_t>(EnergyDriver::SleepDebt));
    // Readiness is this morning's only.
    f = energyFigures(e, kUtc + 600, kDay + 1);
    EXPECT_TRUE(f.hasEnergy);
    EXPECT_FALSE(f.hasReadiness);
    // A stale file gives nothing.
    f = energyFigures(e, kUtc + kEnergyNowMaxAgeSec + 60, kDay);
    EXPECT_FALSE(f.hasEnergy);
    EXPECT_FALSE(f.hasReadiness);
}

TEST(EnergyNow, AnActivitysThreeFields)
{
    EnergyNow e = afternoon();
    char buf[kEnergyNowMaxBytes];
    const size_t n = encodeEnergyNow(e, buf, sizeof(buf));
    ASSERT_GT(n, 0u);

    // The first start: Energy then (68.3 -> 68) and this morning's readiness.
    EnergySession s;
    EXPECT_EQ(s.energyStart, kEnergyFieldNone);
    energyAtStart(energyFiguresFromText(buf, n, kUtc + 60, kDay), s);
    EXPECT_EQ(s.energyStart, 68);
    EXPECT_EQ(s.readiness, 63);
    EXPECT_EQ(s.energyEnd, kEnergyFieldNone);

    // The save, an hour later: X Energy has written again.
    e.utc += 3600;
    e.minute += 60;
    e.energyX10 = 512;
    const size_t n2 = encodeEnergyNow(e, buf, sizeof(buf));
    energyAtEnd(energyFiguresFromText(buf, n2, e.utc + 120, kDay), s);
    EXPECT_EQ(s.energyStart, 68);
    EXPECT_EQ(s.energyEnd, 51);
    EXPECT_EQ(s.readiness, 63);

    // X Energy stopped during the session: no end, the start kept.
    energyAtEnd(energyFiguresFromText(buf, n2, e.utc + kEnergyNowMaxAgeSec + 60, kDay), s);
    EXPECT_EQ(s.energyStart, 68);
    EXPECT_EQ(s.energyEnd, kEnergyFieldNone);

    // No file, or garbage, at the start: nothing, and a later start clears the end.
    s.energyEnd = 40;
    energyAtStart(energyFiguresFromText(nullptr, 0, kUtc, kDay), s);
    EXPECT_EQ(s.energyStart, kEnergyFieldNone);
    EXPECT_EQ(s.energyEnd, kEnergyFieldNone);
    EXPECT_EQ(s.readiness, kEnergyFieldNone);
    energyAtStart(energyFiguresFromText("{\"v\":1", 7, kUtc, kDay), s);
    EXPECT_EQ(s.energyStart, kEnergyFieldNone);

    // Readiness settled during the session (a session from 03:00): taken at the save.
    energyAtStart(EnergyFigures{true, 70, 7, false, false, 0, 0}, s);
    energyAtEnd(EnergyFigures{true, 66, 7, false, true, 58, 2}, s);
    EXPECT_EQ(s.readiness, 58);
    // Yesterday's readiness does not count on today's session.
    energyAtStart(energyFiguresFromText(buf, n2, e.utc, kDay + 1), s);
    EXPECT_EQ(s.energyStart, 51);
    EXPECT_EQ(s.readiness, kEnergyFieldNone);
}

TEST(EnergyNow, PointsAndWords)
{
    EXPECT_EQ(energyPoints(0), 0);
    EXPECT_EQ(energyPoints(4), 0);
    EXPECT_EQ(energyPoints(5), 1);
    EXPECT_EQ(energyPoints(684), 68);
    EXPECT_EQ(energyPoints(685), 69);
    EXPECT_EQ(energyPoints(1000), 100);
    EXPECT_STREQ(energyStateWord(static_cast<uint8_t>(EnergyState::Rest), false), "Resting");
    EXPECT_STREQ(energyStateWord(static_cast<uint8_t>(EnergyState::Rest), true), "Charging");
    for (uint8_t s = 0; s < kEnergyStateCount; ++s) {
        const std::string w = energyStateWord(s, false);
        EXPECT_FALSE(w.empty());
        EXPECT_EQ(w.find("tress"), std::string::npos);   // never "stress" (X Energy's rule)
    }
    EXPECT_STREQ(energyDriverWord(0), "");
    EXPECT_STREQ(energyDriverWord(static_cast<uint8_t>(EnergyDriver::ShortNight)), "Short night");
    EXPECT_STREQ(energyDriverWord(kEnergyDriverCount), "");
}

TEST(EnergyNow, LevelWordsByFifths)
{
    // Jon's five words (11 December 2026), each band's edges.
    const struct { uint8_t points; const char* word; uint8_t level; } kCases[] = {
        {0, "Drained", 0},     {19, "Drained", 0},    {20, "Low", 1},          {39, "Low", 1},
        {40, "Balanced", 2},   {59, "Balanced", 2},   {60, "Energised", 3},    {79, "Energised", 3},
        {80, "Fully charged", 4}, {100, "Fully charged", 4}, {255, "Fully charged", 4},
    };
    for (const auto& c : kCases) {
        EXPECT_EQ(energyLevel(c.points), c.level) << unsigned(c.points);
        EXPECT_STREQ(energyLevelWord(c.points), c.word) << unsigned(c.points);
    }
    for (unsigned e = 0; e <= 100; ++e) {
        EXPECT_LT(energyLevel(static_cast<uint8_t>(e)), kEnergyLevelCount);
        const std::string w = energyLevelWord(static_cast<uint8_t>(e));
        EXPECT_EQ(w.find("attery"), std::string::npos);   // never "Body Battery"
    }
    // The level speaks while Energy is measured; not charging, off the wrist or with no data.
    for (uint8_t s = 0; s < kEnergyStateCount; ++s) {
        const bool measured = s != static_cast<uint8_t>(EnergyState::Unknown)
                              && s != static_cast<uint8_t>(EnergyState::OffWrist);
        EXPECT_EQ(energyLevelShown(s, false), measured) << unsigned(s);
        EXPECT_FALSE(energyLevelShown(s, true)) << unsigned(s);
    }
    EXPECT_FALSE(energyLevelShown(kEnergyStateCount, false));
}
