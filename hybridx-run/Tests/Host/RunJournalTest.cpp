// HybridX Run: the journal behind "Resume later" (RunJournal).

#include <gtest/gtest.h>

#include <vector>

#include "RunJournal.hpp"

using namespace RunVo2::Journal;

namespace
{
Event make(Type t, uint32_t ms)
{
    Event e;
    e.type = t;
    e.ms   = ms;
    e.utc  = 1793000000u + ms / 1000u;
    e.f[0] = 1.5f + static_cast<float>(ms);
    e.f[1] = -2.25f;
    e.f[2] = 123.5f;
    e.b[0] = 1;
    e.b[1] = 2;
    e.b[2] = 3;
    return e;
}

// Only the fields a type carries survive; compare those.
void expectSame(const Event& a, const Event& b)
{
    const Layout l = layoutOf(a.type);
    EXPECT_EQ(a.type, b.type);
    EXPECT_EQ(a.ms, b.ms);
    if (l.utc) {
        EXPECT_EQ(a.utc, b.utc);
    }
    for (uint8_t i = 0; i < l.floats; ++i) {
        EXPECT_EQ(a.f[i], b.f[i]);
    }
    for (uint8_t i = 0; i < l.bytes; ++i) {
        EXPECT_EQ(a.b[i], b.b[i]);
    }
}
}  // namespace

TEST(RunJournal, EveryTypeRoundTrips)
{
    for (uint8_t t = 1; t <= 13; ++t) {
        const Event in = make(static_cast<Type>(t), 4000000000u + t);   // past 2^31: a wrapped clock
        uint8_t buf[kMaxRecordBytes];
        const size_t n = encode(in, buf, sizeof(buf));
        ASSERT_EQ(n, sizeOf(in.type));
        Event out;
        size_t used = 0;
        ASSERT_EQ(decode(buf, n, out, used), Decode::Ok);
        EXPECT_EQ(used, n);
        expectSame(in, out);
    }
}

TEST(RunJournal, RecordsReadBackToBackInOrder)
{
    std::vector<uint8_t> file;
    const Type order[] = {Type::Tick, Type::Hr, Type::Loc, Type::Speed, Type::Pause, Type::Resume, Type::Lap};
    for (uint32_t i = 0; i < 7; ++i) {
        uint8_t buf[kMaxRecordBytes];
        const size_t n = encode(make(order[i], 1000 * (i + 1)), buf, sizeof(buf));
        file.insert(file.end(), buf, buf + n);
    }
    size_t pos = 0;
    for (uint32_t i = 0; i < 7; ++i) {
        Event out;
        size_t used = 0;
        ASSERT_EQ(decode(file.data() + pos, file.size() - pos, out, used), Decode::Ok);
        expectSame(make(order[i], 1000 * (i + 1)), out);
        pos += used;
    }
    EXPECT_EQ(pos, file.size());
}

TEST(RunJournal, ATornTailIsNotReadAndNothingBeforeItIsLost)
{
    uint8_t buf[kMaxRecordBytes];
    const size_t n = encode(make(Type::Loc, 5000), buf, sizeof(buf));
    for (size_t cut = 0; cut < n; ++cut) {
        Event out;
        size_t used = 99;
        EXPECT_EQ(decode(buf, cut, out, used), Decode::NeedMore) << cut;
        EXPECT_EQ(used, 0u);
    }
}

TEST(RunJournal, AnUnknownTypeStopsTheRead)
{
    const uint8_t junk[8] = {0xEE, 0, 0, 0, 0, 0, 0, 0};
    Event out;
    size_t used = 0;
    EXPECT_EQ(decode(junk, sizeof(junk), out, used), Decode::Bad);
    const uint8_t zero[8] = {};
    EXPECT_EQ(decode(zero, sizeof(zero), out, used), Decode::Bad);
}

TEST(RunJournal, EncodeRefusesASmallBuffer)
{
    uint8_t buf[4];
    EXPECT_EQ(encode(make(Type::Tick, 1), buf, sizeof(buf)), 0u);
}

TEST(RunJournal, AFloatKeepsItsExactBits)
{
    Event in = make(Type::Loc, 1);
    in.f[0] = 51.507351f;
    in.f[1] = -0.127758f;
    in.f[2] = 11.25f;
    uint8_t buf[kMaxRecordBytes];
    const size_t n = encode(in, buf, sizeof(buf));
    Event out;
    size_t used = 0;
    ASSERT_EQ(decode(buf, n, out, used), Decode::Ok);
    EXPECT_EQ(std::memcmp(&in.f[0], &out.f[0], 4), 0);
    EXPECT_EQ(std::memcmp(&in.f[1], &out.f[1], 4), 0);
}

TEST(RunJournal, TheHeaderRoundTripsAndRefusesAnotherVersion)
{
    Header h;
    h.startUtc = 1793000123u;
    h.parkedUtc = 1793001999u;
    h.settingsHash = 0xDEADBEEFu;
    h.treadmill = true;
    uint8_t buf[kHeaderBytes];
    encodeHeader(h, buf);

    Header r;
    ASSERT_TRUE(decodeHeader(buf, sizeof(buf), r));
    EXPECT_EQ(r.startUtc, h.startUtc);
    EXPECT_EQ(r.parkedUtc, h.parkedUtc);
    EXPECT_EQ(r.settingsHash, h.settingsHash);
    EXPECT_TRUE(r.treadmill);

    EXPECT_FALSE(decodeHeader(buf, kHeaderBytes - 1, r));   // short
    uint8_t other[kHeaderBytes];
    std::memcpy(other, buf, kHeaderBytes);
    other[4] = kVersion + 1;
    EXPECT_FALSE(decodeHeader(other, sizeof(other), r));    // another version
    other[4] = kVersion;
    other[0] ^= 0xFF;
    EXPECT_FALSE(decodeHeader(other, sizeof(other), r));    // not a journal
}

TEST(RunJournal, TheHeaderKeepsTheStartsEnergy)
{
    // A resumed run keeps X Energy's figures from its first start (hybridx-link EnergyNow).
    Header h;
    h.startUtc = 1793000123u;
    uint8_t buf[kHeaderBytes];
    Header r;
    EXPECT_EQ(r.energyStart, kNoEnergy);   // none by default
    EXPECT_EQ(r.readiness, kNoEnergy);

    encodeHeader(h, buf);                  // none travels as none
    ASSERT_TRUE(decodeHeader(buf, sizeof(buf), r));
    EXPECT_EQ(r.energyStart, kNoEnergy);
    EXPECT_EQ(r.readiness, kNoEnergy);

    for (const uint8_t v : {0, 1, 63, 100}) {
        h.energyStart = v;
        h.readiness = static_cast<uint8_t>(100 - v);
        encodeHeader(h, buf);
        ASSERT_TRUE(decodeHeader(buf, sizeof(buf), r));
        EXPECT_EQ(r.energyStart, v);
        EXPECT_EQ(r.readiness, 100 - v);
        EXPECT_EQ(r.startUtc, h.startUtc);
    }

    h.energyStart = 101;                   // out of range: none
    h.readiness = 200;
    encodeHeader(h, buf);
    ASSERT_TRUE(decodeHeader(buf, sizeof(buf), r));
    EXPECT_EQ(r.energyStart, kNoEnergy);
    EXPECT_EQ(r.readiness, kNoEnergy);

    // A journal written before these bytes were used has zeros there: none, not Energy 0.
    h.energyStart = 70;
    h.readiness = 60;
    encodeHeader(h, buf);
    buf[20] = 0;
    buf[21] = 0;
    ASSERT_TRUE(decodeHeader(buf, sizeof(buf), r));
    EXPECT_EQ(r.energyStart, kNoEnergy);
    EXPECT_EQ(r.readiness, kNoEnergy);
}

TEST(RunJournal, AParkedRunIsOfferedForADayOnly)
{
    const uint32_t parked = 1793000000u;
    EXPECT_TRUE(resumable(parked, parked + 60));
    EXPECT_TRUE(resumable(parked, parked + kResumeWindowSec));
    EXPECT_FALSE(resumable(parked, parked + kResumeWindowSec + 1));
    EXPECT_FALSE(resumable(parked, parked - 1));   // the clock went back
    EXPECT_FALSE(resumable(0, parked));            // never parked
}

TEST(RunJournal, TheSettingsHashSeesAChange)
{
    const uint32_t a[3] = {1, 2, 3};
    const uint32_t b[3] = {1, 2, 4};
    EXPECT_EQ(hashWords(a, 3), hashWords(a, 3));
    EXPECT_NE(hashWords(a, 3), hashWords(b, 3));
}

TEST(RunJournal, AnHourIsAboutAHundredAndFiftyKilobytes)
{
    // Per second: a tick, an HR, a speed, a location, a distance, a cadence.
    const size_t perSecond = sizeOf(Type::Tick) + sizeOf(Type::Hr) + sizeOf(Type::Speed) +
                             sizeOf(Type::Loc) + sizeOf(Type::Dist) + sizeOf(Type::Cadence);
    EXPECT_LT(perSecond * 3600u, 400u * 1024u);
}
