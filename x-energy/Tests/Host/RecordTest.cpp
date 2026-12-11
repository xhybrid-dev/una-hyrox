// The 16-byte minute record and the ring (Record.hpp): what the watch keeps must replay exactly.
#include <gtest/gtest.h>

#include <cstring>
#include <fstream>
#include <sstream>

#include "Bytes.hpp"
#include "Record.hpp"
#include "Replay.hpp"

using namespace XEnergy;

namespace
{

Minute sample()
{
    Minute m;
    m.utc = 1764025200u;          // 2025-11-24T23:00:00Z
    m.day = static_cast<int32_t>(m.utc / 86400u);
    m.minuteOfDay = 23 * 60;
    m.maxStepX10 = 37;
    m.changeX10 = 112;
    m.hrGood = 47;
    m.hrGoodMin = 44;
    m.hrAny = 48;
    m.flags = kFlagHasMotion | kFlagHasHeart;
    m.tempX10 = 302;
    return m;
}

} // namespace

TEST(Record, RoundTrip)
{
    Stored s;
    s.minute = sample();
    s.label = Label::Asleep;
    s.energy = 63;
    s.settled = true;
    uint8_t buf[kRecordBytes];
    encodeRecord(s, buf);
    Stored back;
    ASSERT_TRUE(decodeRecord(buf, back));
    EXPECT_EQ(back.minute.utc, s.minute.utc);
    EXPECT_EQ(back.minute.day, s.minute.day);
    EXPECT_EQ(back.minute.minuteOfDay, s.minute.minuteOfDay);
    EXPECT_EQ(back.minute.maxStepX10, 37);
    EXPECT_EQ(back.minute.changeX10, 112);
    EXPECT_EQ(back.minute.hrGood, 47);
    EXPECT_EQ(back.minute.hrGoodMin, 44);
    EXPECT_EQ(back.minute.hrAny, 48);
    EXPECT_EQ(back.minute.flags, s.minute.flags);
    EXPECT_EQ(back.minute.tempX10, 302);
    EXPECT_EQ(back.label, Label::Asleep);
    EXPECT_EQ(back.energy, 63);
    EXPECT_TRUE(back.settled);
}

TEST(Record, LocalTimeFromTheOffset)
{
    // British Summer Time: 23:30 local is 22:30 UTC; the local date is the UTC one.
    Minute m = sample();
    m.utc = 1751409000u;   // 2025-07-01T22:30:00Z
    m.day = static_cast<int32_t>(m.utc / 86400u);
    m.minuteOfDay = 23 * 60 + 30;
    EXPECT_EQ(tzOffsetMin(m), 60);
    // A minute keyed a few seconds late (the first after a start) keeps its local minute.
    m.utc += 37;
    Stored s;
    s.minute = m;
    uint8_t buf[kRecordBytes];
    encodeRecord(s, buf);
    Stored back;
    ASSERT_TRUE(decodeRecord(buf, back));
    EXPECT_EQ(back.minute.utc, m.utc);
    EXPECT_EQ(back.minute.day, m.day);
    EXPECT_EQ(back.minute.minuteOfDay, m.minuteOfDay);
    // West of Greenwich, across midnight: 19:00 local on the 1st is 00:00 UTC on the 2nd.
    Minute w = sample();
    w.utc = 1751414400u;   // 2025-07-02T00:00:00Z
    w.day = static_cast<int32_t>(w.utc / 86400u) - 1;
    w.minuteOfDay = 19 * 60;
    EXPECT_EQ(tzOffsetMin(w), -300);
    s.minute = w;
    encodeRecord(s, buf);
    ASSERT_TRUE(decodeRecord(buf, back));
    EXPECT_EQ(back.minute.day, w.day);
    EXPECT_EQ(back.minute.minuteOfDay, w.minuteOfDay);
}

TEST(Record, CapsKeepWhatTheRulesRead)
{
    Stored s;
    s.minute = sample();
    s.minute.maxStepX10 = 900;    // 90 degrees: moving, capped
    s.minute.changeX10 = 4000;
    uint8_t buf[kRecordBytes];
    encodeRecord(s, buf);
    Stored back;
    ASSERT_TRUE(decodeRecord(buf, back));
    EXPECT_EQ(back.minute.maxStepX10, 255);
    EXPECT_EQ(back.minute.changeX10, 255);
    EXPECT_FALSE(isStill(back.minute));
    // No movement: the motion fields read as none.
    s.minute.flags = kFlagHasHeart;
    s.minute.maxStepX10 = kNone16;
    s.minute.changeX10 = kNone16;
    encodeRecord(s, buf);
    ASSERT_TRUE(decodeRecord(buf, back));
    EXPECT_FALSE(back.minute.hasMotion());
    EXPECT_EQ(back.minute.maxStepX10, kNone16);
    EXPECT_EQ(back.minute.changeX10, kNone16);
    EXPECT_EQ(back.energy, kNoEnergy);
}

TEST(Record, GarbageIsRefused)
{
    uint8_t zero[kRecordBytes] = {};
    Stored s;
    EXPECT_FALSE(decodeRecord(zero, s));   // an unwritten slot: utc 0
    Stored ok;
    ok.minute = sample();
    uint8_t buf[kRecordBytes];
    encodeRecord(ok, buf);
    uint8_t bad[kRecordBytes];
    std::memcpy(bad, buf, sizeof(bad));
    bad[11] |= 0x80;   // a flag bit we never set
    EXPECT_FALSE(decodeRecord(bad, s));
    std::memcpy(bad, buf, sizeof(bad));
    bad[14] = 9;       // no such label
    EXPECT_FALSE(decodeRecord(bad, s));
    std::memcpy(bad, buf, sizeof(bad));
    bad[15] = 150;     // no such Energy
    EXPECT_FALSE(decodeRecord(bad, s));
}

TEST(Ring, SlotsAndLaps)
{
    const uint32_t t = 1764025200u;
    EXPECT_EQ(Ring::offsetOf(t), Ring::kHeaderBytes + Ring::slotOf(t) * kRecordBytes);
    EXPECT_EQ(Ring::slotOf(t + 60), (Ring::slotOf(t) + 1) % Ring::kSlots);
    // Ten days later the same slot: the older record is not that minute.
    const uint32_t later = t + Ring::kDays * 86400u;
    EXPECT_EQ(Ring::slotOf(later), Ring::slotOf(t));
    Stored s;
    s.minute = sample();
    EXPECT_TRUE(Ring::isMinute(s, t + 59));
    EXPECT_FALSE(Ring::isMinute(s, later));
    EXPECT_EQ(Ring::kFileBytes, 32u + 14400u * 16u);
}

TEST(Ring, Header)
{
    uint8_t h[Ring::kHeaderBytes];
    Ring::writeHeader(h);
    EXPECT_TRUE(Ring::headerOk(h));
    h[4] = 2;   // another version
    EXPECT_FALSE(Ring::headerOk(h));
}

TEST(Bytes, WriterStopsAtTheEndAndCrcIsZlibs)
{
    uint8_t buf[3];
    ByteWriter w(buf, sizeof(buf));
    w.u16(0x1234);
    w.u16(0x5678);
    EXPECT_FALSE(w.ok());
    EXPECT_EQ(buf[0], 0x34);
    EXPECT_EQ(buf[1], 0x12);
    ByteReader r(buf, 2);
    EXPECT_EQ(r.u16(), 0x1234);
    r.u8();
    EXPECT_FALSE(r.ok());
    const char* text = "123456789";
    EXPECT_EQ(crc32(reinterpret_cast<const uint8_t*>(text), 9), 0xCBF43926u);
}

TEST(Record, TheProbeWeekReplaysThroughRecords)
{
    // Every minute of Jon's week encoded and decoded as the watch keeps it: the golden summary
    // must not change by a character.
    XEnergyReplay::Loaded week = XEnergyReplay::loadProbeLogs(XENERGY_FIXTURES);
    ASSERT_GT(week.minutes.size(), 13000u);
    XEnergyReplay::Loaded viaRecords = week;
    for (Minute& m : viaRecords.minutes) {
        Stored s;
        s.minute = m;
        uint8_t buf[kRecordBytes];
        encodeRecord(s, buf);
        Stored back;
        ASSERT_TRUE(decodeRecord(buf, back)) << m.utc;
        ASSERT_EQ(back.minute.day, m.day) << m.utc;
        ASSERT_EQ(back.minute.minuteOfDay, m.minuteOfDay) << m.utc;
        m = back.minute;
    }
    std::ifstream in(std::string(XENERGY_GOLDEN) + "/probe_week.md");
    std::stringstream want;
    want << in.rdbuf();
    EXPECT_EQ(XEnergyReplay::markdown(XEnergyReplay::run(viaRecords)), want.str());
}
