// state.bin (StateCodec.hpp): a round trip, and every way a file can be wrong.
#include <gtest/gtest.h>

#include <cstring>
#include <vector>

#include "StateCodec.hpp"

using namespace XEnergy;

namespace
{
struct Sample {
    TrackerState t;
    History      h;
    AppExtras    x;
};

Sample sample()
{
    Sample s;
    s.t.started = true;
    s.t.openDay = 20426;
    s.t.frontierUtc = 1764900000u;
    s.t.lastUtc = 1764903000u;
    s.t.lastDay = 20427;
    s.t.haveBefore = true;
    s.t.energyF = 61234;
    s.t.carryZone = 2;
    s.t.carryLeft = 3;
    for (int k = 0; k < 5; ++k) {
        s.t.base.addNight(static_cast<uint16_t>(440 + k), static_cast<uint16_t>(410 + k), static_cast<int16_t>(300 + k));
        s.t.base.addDay(static_cast<uint16_t>(580 + k));
    }
    s.t.bases[0] = DayBase{20426, 45, 58, 452, 3};
    s.t.windows[0] = SettledWindow{20425, true, 1764800000u, 1764826000u};
    s.t.asleep[0] = 431;
    s.t.asleep[1] = 380;
    s.t.asleepN = 2;
    s.t.hist.setBin(57, 40);
    s.t.hist.setBin(61, 12);
    s.t.spellCount = 1;
    s.t.spells[0] = DaySpell{1764880000u, 14 * 60 + 13, 25, SpellKind::Nap, 52};
    s.t.dayAny = true;
    s.t.dayMin = 22;
    s.t.dayMax = 78;
    s.t.dayEnd = 30;
    NightBrief n;
    n.day = 20425;
    n.flags = kBriefFound | kBriefReadiness;
    n.readiness = 82;
    n.tempX10 = -12;
    s.h.add(n);
    DayBrief d;
    d.day = 20425;
    d.restingX10 = 590;
    s.h.add(d);
    s.x.lastCheckIn = CheckIn{1764890000u, 4, kTagCaffeine | kTagUnwell};
    s.x.firstUtc = 1764000000u;
    s.x.starts = 7;
    return s;
}

std::vector<uint8_t> encoded(const Sample& s)
{
    std::vector<uint8_t> buf(kStateMaxBytes);
    const size_t n = encodeState(s.t, s.h, s.x, buf.data(), buf.size());
    buf.resize(n);
    return buf;
}
} // namespace

TEST(StateCodec, RoundTrip)
{
    const Sample s = sample();
    const std::vector<uint8_t> b = encoded(s);
    ASSERT_FALSE(b.empty());
    Sample back;
    ASSERT_EQ(decodeState(b.data(), b.size(), back.t, back.h, back.x), StateLoad::Ok);
    EXPECT_EQ(back.t.openDay, s.t.openDay);
    EXPECT_EQ(back.t.frontierUtc, s.t.frontierUtc);
    EXPECT_EQ(back.t.energyF, s.t.energyF);
    EXPECT_EQ(back.t.carryLeft, 3);
    EXPECT_EQ(back.t.base.sleepingHrX10(), s.t.base.sleepingHrX10());
    EXPECT_EQ(back.t.base.restingHrX10(), s.t.base.restingHrX10());
    EXPECT_EQ(back.t.base.nightTempX10(), s.t.base.nightTempX10());
    EXPECT_EQ(back.t.base.asleepMin(), s.t.base.asleepMin());
    EXPECT_EQ(back.t.bases[0].spellsBefore, 3);
    EXPECT_EQ(back.t.windows[0].endUtc, 1764826000u);
    EXPECT_EQ(back.t.asleepN, 2);
    EXPECT_EQ(back.t.hist.total(), 52u);
    EXPECT_EQ(back.t.hist.bin(61), 12);
    EXPECT_EQ(back.t.spells[0].kind, SpellKind::Nap);
    EXPECT_EQ(back.t.dayEnd, 30);
    EXPECT_EQ(back.h.nights(), 1u);
    EXPECT_EQ(back.h.night(0).tempX10, -12);
    EXPECT_EQ(back.h.day(0).restingX10, 590);
    EXPECT_EQ(back.x.lastCheckIn.tags, kTagCaffeine | kTagUnwell);
    EXPECT_EQ(back.x.starts, 7);
    // Encoding again gives the same bytes.
    EXPECT_EQ(encoded(back), b);
}

TEST(StateCodec, FullHistoryFits)
{
    Sample s = sample();
    for (size_t k = 0; k < 40; ++k) {
        s.h.add(NightBrief{});
        s.h.add(DayBrief{});
    }
    s.t.spellCount = kDaySpells;
    for (uint16_t b = 30; b < 200; ++b) {
        s.t.hist.setBin(static_cast<uint8_t>(b), 9);
    }
    const std::vector<uint8_t> b = encoded(s);
    ASSERT_FALSE(b.empty());
    EXPECT_LT(b.size(), kStateMaxBytes);
}

TEST(StateCodec, WrongFilesAreRefusedAndLeaveItEmpty)
{
    const std::vector<uint8_t> good = encoded(sample());
    Sample out = sample();
    EXPECT_EQ(decodeState(nullptr, 0, out.t, out.h, out.x), StateLoad::Empty);
    EXPECT_FALSE(out.t.started);

    std::vector<uint8_t> b = good;
    b[0] = 'Y';
    EXPECT_EQ(decodeState(b.data(), b.size(), out.t, out.h, out.x), StateLoad::NotOurs);

    b = good;
    b[4] = static_cast<uint8_t>(kStateVersion + 1);
    EXPECT_EQ(decodeState(b.data(), b.size(), out.t, out.h, out.x), StateLoad::OtherVersion);

    b = good;
    b[40] ^= 0x01;   // a flipped bit
    out = sample();
    EXPECT_EQ(decodeState(b.data(), b.size(), out.t, out.h, out.x), StateLoad::Corrupt);
    EXPECT_FALSE(out.t.started);
    EXPECT_EQ(out.h.nights(), 0u);

    b = good;
    b.resize(b.size() - 10);   // cut short (a write interrupted)
    EXPECT_EQ(decodeState(b.data(), b.size(), out.t, out.h, out.x), StateLoad::Corrupt);
}
