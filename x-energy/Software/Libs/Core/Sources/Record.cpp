/**
 ******************************************************************************
 * @file    Record.cpp
 * @brief   The 16-byte minute record and the ring's header (see the header).
 ******************************************************************************
 */

#include "Record.hpp"

#include "Bytes.hpp"

namespace XEnergy
{

namespace
{
constexpr uint32_t kSaneUtc   = 1577836800u;   ///< 2020-01-01
constexpr int16_t  kMaxOffset = 18 * 60;

int64_t floorDiv(int64_t a, int64_t b)
{
    const int64_t q = a / b;
    return (a % b != 0 && ((a < 0) != (b < 0))) ? q - 1 : q;
}

uint8_t cap8(uint16_t v)
{
    return v > 255u ? 255u : static_cast<uint8_t>(v);
}
} // namespace

int16_t tzOffsetMin(const Minute& m)
{
    // Whole-minute offsets: from the start of the minute the record is keyed on.
    const int64_t local = static_cast<int64_t>(m.day) * 86400 + static_cast<int64_t>(m.minuteOfDay) * 60;
    const int64_t utc = static_cast<int64_t>(m.utc) - static_cast<int64_t>(m.utc % 60u);
    const int64_t off = floorDiv(local - utc, 60);
    if (off < -kMaxOffset || off > kMaxOffset) {
        return 0;
    }
    return static_cast<int16_t>(off);
}

void encodeRecord(const Stored& s, uint8_t* out)
{
    if (out == nullptr) {
        return;
    }
    const Minute& m = s.minute;
    ByteWriter w(out, kRecordBytes);
    w.u32(m.utc);
    w.i16(tzOffsetMin(m));
    const bool motion = m.hasMotion();
    w.u8(motion ? cap8(m.maxStepX10) : 0);
    w.u8(motion && m.changeX10 != kNone16 ? cap8(m.changeX10) : 0);
    w.u8(m.hrGood);
    w.u8(m.hrGoodMin);
    w.u8(m.hrAny);
    uint8_t flags = static_cast<uint8_t>(m.flags & kFlagMask);
    if (!motion) {
        flags = static_cast<uint8_t>(flags & ~kFlagHasMotion);
    }
    if (s.settled) {
        flags |= kRecordSettled;
    }
    w.u8(flags);
    w.i16(m.tempX10);
    w.u8(static_cast<uint8_t>(s.label));
    w.u8(s.energy > 100 ? kNoEnergy : s.energy);
}

bool decodeRecord(const uint8_t* in, Stored& s)
{
    if (in == nullptr) {
        return false;
    }
    ByteReader r(in, kRecordBytes);
    Stored out;
    Minute& m = out.minute;
    m.utc = r.u32();
    const int16_t tz = r.i16();
    const uint8_t step = r.u8();
    const uint8_t change = r.u8();
    m.hrGood = r.u8();
    m.hrGoodMin = r.u8();
    m.hrAny = r.u8();
    const uint8_t flags = r.u8();
    m.tempX10 = r.i16();
    const uint8_t label = r.u8();
    const uint8_t energy = r.u8();
    if (!r.ok() || m.utc < kSaneUtc || tz < -kMaxOffset || tz > kMaxOffset || (flags & 0xE0u) != 0 ||
        label > static_cast<uint8_t>(Label::Awake) || (energy > 100 && energy != kNoEnergy)) {
        return false;
    }
    const int64_t local = static_cast<int64_t>(m.utc - m.utc % 60u) + static_cast<int64_t>(tz) * 60;
    m.day = static_cast<int32_t>(floorDiv(local, 86400));
    m.minuteOfDay = static_cast<uint16_t>((local - static_cast<int64_t>(m.day) * 86400) / 60);
    m.flags = static_cast<uint8_t>(flags & kFlagMask);
    if ((m.flags & kFlagHasMotion) != 0) {
        m.maxStepX10 = step;
        m.changeX10 = change;
    }
    out.label = static_cast<Label>(label);
    out.energy = energy;
    out.settled = (flags & kRecordSettled) != 0;
    s = out;
    return true;
}

namespace Ring
{

void writeHeader(uint8_t* out)
{
    if (out == nullptr) {
        return;
    }
    ByteWriter w(out, kHeaderBytes);
    w.u8('X');
    w.u8('E');
    w.u8('M');
    w.u8('R');
    w.u8(kVersion);
    w.u8(static_cast<uint8_t>(kRecordBytes));
    w.u16(0);
    w.u32(kSlots);
    while (w.size() < kHeaderBytes) {
        w.u8(0);
    }
}

bool headerOk(const uint8_t* in)
{
    if (in == nullptr) {
        return false;
    }
    ByteReader r(in, kHeaderBytes);
    const bool magic = r.u8() == 'X' && r.u8() == 'E' && r.u8() == 'M' && r.u8() == 'R';
    const uint8_t version = r.u8();
    const uint8_t size = r.u8();
    r.u16();
    const uint32_t slots = r.u32();
    return r.ok() && magic && version == kVersion && size == kRecordBytes && slots == kSlots;
}

} // namespace Ring

} // namespace XEnergy
