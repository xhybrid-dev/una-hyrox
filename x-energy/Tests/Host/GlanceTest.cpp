// X Energy's glance (NOTES "SL3"): what it says from energy_now.json and the clock, and that every
// wording fits the band in the face it is drawn in.
#include <gtest/gtest.h>

#include <cstring>
#include <string>

#include "GlanceFontWidths.hpp"
#include "GlanceLayout.hpp"
#include "GlanceView.hpp"

using namespace EnergyGlance;
using HybridXLink::EnergyNow;
using HybridXLink::EnergyState;

namespace
{

constexpr int32_t kDay = 20797;   // Wednesday 9 December 2026 (UTC = local here)

Clock at(int32_t day, unsigned hour, unsigned minute)
{
    Clock c;
    c.day = day;
    c.minute = static_cast<uint16_t>(hour * 60 + minute);
    c.utc = static_cast<uint32_t>(day) * 86400u + c.minute * 60u;
    return c;
}

/// The file as X Energy leaves it at @p c: Energy 68, resting, last night settled.
EnergyNow fileAt(const Clock& c)
{
    EnergyNow e;
    e.utc = c.utc;
    e.day = c.day;
    e.minute = c.minute;
    e.energyX10 = 680;
    e.state = static_cast<uint8_t>(EnergyState::Rest);
    e.learnNights = 3;
    e.hasNight = true;
    e.nightDay = c.day - 1;
    e.bedMinute = 22 * 60 + 49;
    e.wakeMinute = 7 * 60 + 21;
    e.asleepMin = 359;
    e.wakeEnergyX10 = 810;
    e.nightSettled = true;
    e.hasReadiness = true;
    e.readinessDay = c.day;
    e.readiness = 63;
    e.driver = 4;
    return e;
}

std::string line(const View& v)
{
    Words w;
    words(v, w);
    return std::string(w.head) + " | " + w.line;
}

} // namespace

TEST(Glance, MorningShowsTheNightAndReadiness)
{
    const Clock c = at(kDay, 7, 40);
    const EnergyNow f = fileAt(c);
    View v;
    makeView(&f, c, v);
    EXPECT_EQ(v.state, State::Morning);
    EXPECT_EQ(line(v), "Energy 68 | Slept 5h59, ready 63");
    Layout l;
    layout(v, 240, 60, 32, l);
    EXPECT_EQ(l.kind, Layout::Kind::Full);
    ASSERT_EQ(l.count, 4);
    EXPECT_EQ(l.items[3].type, Spec::Type::Rect);
    EXPECT_EQ(l.items[3].w, 160 * 68 / 100);
    EXPECT_EQ(l.items[3].colour, energyColour(68));
}

TEST(Glance, AfterNoonTheLevelAndTheWaking)
{
    const Clock c = at(kDay, 15, 5);
    const EnergyNow f = fileAt(c);
    View v;
    makeView(&f, c, v);
    EXPECT_EQ(v.state, State::Now);
    EXPECT_EQ(line(v), "Energy 68 | Energised, woke 81");   // the level, not "Resting"
}

TEST(Glance, AnOpenNightHasNotWoken)
{
    const Clock c = at(kDay, 2, 0);
    EnergyNow f = fileAt(c);
    f.state = static_cast<uint8_t>(EnergyState::Asleep);
    f.nightSettled = false;   // tonight, so far
    f.hasReadiness = false;
    View v;
    makeView(&f, c, v);
    EXPECT_EQ(v.state, State::Now);
    EXPECT_EQ(line(v), "Energy 68 | Energised");
}

TEST(Glance, YesterdaysReadinessIsNotThisMorning)
{
    const Clock c = at(kDay, 8, 0);
    EnergyNow f = fileAt(c);
    f.readinessDay = kDay - 1;
    f.nightDay = kDay - 2;
    View v;
    makeView(&f, c, v);
    EXPECT_EQ(v.state, State::Now);
    EXPECT_EQ(line(v), "Energy 68 | Energised");   // nor its waking
}

TEST(Glance, LearningAndCharging)
{
    const Clock c = at(kDay, 15, 5);
    EnergyNow f = fileAt(c);
    f.learnNights = 1;
    f.hasReadiness = false;
    View v;
    makeView(&f, c, v);
    EXPECT_EQ(line(v), "Energy 68 | Learning: night 2 of 3");
    f = fileAt(c);
    f.charging = true;
    makeView(&f, c, v);
    EXPECT_EQ(line(v), "Energy 68 | Charging");
}

TEST(Glance, StaleNotRunningAndNoFile)
{
    const Clock wrote = at(kDay, 14, 5);
    const EnergyNow f = fileAt(wrote);
    View v;
    makeView(&f, at(kDay, 15, 30), v);
    EXPECT_EQ(v.state, State::Stale);
    EXPECT_EQ(line(v), "Energy 68 | At 14:05");
    Words w;
    words(v, w);
    EXPECT_EQ(w.headColour, GLANCE_COLOR_GRAY);
    Layout l;
    layout(v, 240, 60, 32, l);
    EXPECT_EQ(l.kind, Layout::Kind::Compact);   // no bar for an old figure
    makeView(&f, at(kDay + 1, 9, 0), v);
    EXPECT_EQ(v.state, State::NotRunning);
    EXPECT_EQ(line(v), "X Energy | Open X Energy");
    makeView(nullptr, at(kDay, 9, 0), v);
    EXPECT_EQ(line(v), "X Energy | Open X Energy");
    makeView("{\"v\":2}", 7, at(kDay, 9, 0), v);
    EXPECT_EQ(v.state, State::NoFile);
    makeView(&f, Clock{}, v);
    EXPECT_EQ(line(v), "X Energy | Set the watch's date");
}

TEST(Glance, ReadsTheFileText)
{
    const char* t = "{\"v\":1,\"utc\":1796915100,\"day\":20797,\"min\":905,\"e\":683,\"lab\":7,\"chg\":0,\"ln\":3,"
                    "\"n\":[20796,1369,441,359,810,1],\"r\":[20797,63,4,0]}";
    View v;
    makeView(t, std::strlen(t), at(kDay, 15, 10), v);
    EXPECT_EQ(line(v), "Energy 68 | Energised, woke 81");
}

TEST(Glance, EnergysFiveWords)
{
    // Jon's words (11 December 2026), by fifths, with the bar in the level's colour.
    const Clock c = at(kDay, 15, 5);
    const struct { uint16_t x10; const char* text; uint8_t colour; } kCases[] = {
        {460, "Energy 46 | Balanced, woke 81", GLANCE_COLOR_CYAN_LIGHT},
        {190, "Energy 19 | Drained, woke 81", GLANCE_COLOR_BROWN},
        {200, "Energy 20 | Low, woke 81", GLANCE_COLOR_YELLOW_DARK},
        {790, "Energy 79 | Energised, woke 81", GLANCE_COLOR_CYAN},
        {800, "Energy 80 | Fully charged", GLANCE_COLOR_GREEN}   // too wide with its waking,
    };
    for (const auto& k : kCases) {
        EnergyNow f = fileAt(c);
        f.energyX10 = k.x10;
        View v;
        makeView(&f, c, v);
        EXPECT_EQ(line(v), k.text);
        EXPECT_EQ(energyColour(v.energy), k.colour) << k.text;
    }
    // Not measured: the state says why, as before.
    EnergyNow f = fileAt(c);
    f.state = static_cast<uint8_t>(EnergyState::OffWrist);
    View v;
    makeView(&f, c, v);
    EXPECT_EQ(line(v), "Energy 68 | Off the wrist, woke 81");
    f.state = static_cast<uint8_t>(EnergyState::Unknown);
    makeView(&f, c, v);
    EXPECT_EQ(line(v), "Energy 68 | No data, woke 81");
    // Every level fits with the widest waking, or stands alone.
    for (unsigned e = 0; e <= 100; ++e) {
        View w {};
        w.state = State::Now;
        w.energy = static_cast<uint8_t>(e);
        w.energyState = static_cast<uint8_t>(EnergyState::Awake);
        w.hasWake = true;
        w.wakeEnergy = 100;
        Words t;
        words(w, t);
        EXPECT_LE(Fonts::width(t.line, Fonts::kRegular18), kBandW) << t.line;
        EXPECT_EQ(std::strncmp(t.line, HybridXLink::energyLevelWord(w.energy),
                               std::strlen(HybridXLink::energyLevelWord(w.energy))), 0) << t.line;
    }
}

TEST(Glance, EveryWordingFitsTheBand)
{
    // The widest of each: 100, the longest night, every state, charging.
    View v;
    for (State s : {State::NoFile, State::ClockUnset, State::NotRunning, State::Stale, State::Learning, State::Morning,
                    State::Now}) {
        for (uint8_t st = 0; st < HybridXLink::kEnergyStateCount; ++st) {
            v = View{};
            v.state = s;
            v.energy = 100;
            v.energyState = st;
            v.atMinute = 23 * 60 + 59;
            v.asleepMin = 13 * 60 + 59;
            v.readiness = 100;
            v.hasWake = true;
            v.wakeEnergy = 100;
            Words w;
            words(v, w);
            EXPECT_LE(Fonts::width(w.head, Fonts::kSemiBold20), kBandW) << w.head;
            EXPECT_LE(Fonts::width(w.line, Fonts::kRegular18), kBandW) << w.line;
            EXPECT_GT(std::strlen(w.line), 0u);
            for (const char* p = w.line; *p; ++p) {
                EXPECT_TRUE(*p >= 0x20 && *p <= 0x7E) << w.line;   // the faces hold ASCII only
            }
        }
    }
    // Morning's wording fits as it is, even at its widest: no fallback for any night.
    v = View{};
    v.state = State::Morning;
    v.energy = 100;
    v.asleepMin = 9 * 60 + 59;
    v.readiness = 100;
    Words w;
    words(v, w);
    EXPECT_STREQ(w.line, "Slept 9h59, ready 100");
}

TEST(Glance, ATinyOrShortAreaStillShowsEnergy)
{
    const Clock c = at(kDay, 15, 5);
    const EnergyNow f = fileAt(c);
    View v;
    makeView(&f, c, v);
    Layout l;
    layout(v, 240, 30, 32, l);
    EXPECT_EQ(l.kind, Layout::Kind::Tiny);
    EXPECT_STREQ(l.items[0].text, "Energy 68");
    layout(v, 240, 50, 32, l);
    EXPECT_EQ(l.kind, Layout::Kind::Compact);
    layout(v, 240, 60, 3, l);
    EXPECT_EQ(l.kind, Layout::Kind::Compact);
}
