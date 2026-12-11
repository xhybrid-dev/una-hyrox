/**
 ******************************************************************************
 * @file    StateCodec.cpp
 * @brief   X Energy's state.bin (see the header).
 ******************************************************************************
 */

#include "StateCodec.hpp"

#include "Bytes.hpp"

namespace XEnergy
{

namespace
{
constexpr uint32_t kHeaderBytes = 12;   ///< magic, version, reserved, payload length

void putTracker(ByteWriter& w, const TrackerState& t)
{
    w.u8(t.started ? 1 : 0);
    w.i32(t.openDay);
    w.u32(t.frontierUtc);
    w.u32(t.lastUtc);
    w.i32(t.lastDay);
    w.u8(t.haveBefore ? 1 : 0);
    w.i32(t.energyF);
    w.u8(t.carryZone);
    w.u8(t.carryLeft);
    t.base.save(w);
    for (const DayBase& b : t.bases) {
        w.i32(b.day);
        w.u8(b.sleepHr);
        w.u8(b.restHr);
        w.u16(b.sleepX10);
        w.u8(b.spellsBefore);
    }
    for (const SettledWindow& s : t.windows) {
        w.i32(s.day);
        w.u8(s.found ? 1 : 0);
        w.u32(s.startUtc);
        w.u32(s.endUtc);
    }
    w.u8(t.asleepN);
    for (uint16_t v : t.asleep) {
        w.u16(v);
    }
    // The day's histogram, only its filled bins.
    uint16_t bins = 0;
    for (uint16_t b = 0; b < 256; ++b) {
        bins = static_cast<uint16_t>(bins + (t.hist.bin(static_cast<uint8_t>(b)) > 0 ? 1 : 0));
    }
    w.u16(bins);
    for (uint16_t b = 0; b < 256; ++b) {
        const uint16_t c = t.hist.bin(static_cast<uint8_t>(b));
        if (c > 0) {
            w.u8(static_cast<uint8_t>(b));
            w.u16(c);
        }
    }
    w.u8(t.spellCount);
    for (uint8_t k = 0; k < t.spellCount && k < kDaySpells; ++k) {
        const DaySpell& s = t.spells[k];
        w.u32(s.startUtc);
        w.u16(s.startMinute);
        w.u16(s.minutes);
        w.u8(static_cast<uint8_t>(s.kind));
        w.u8(s.hr);
    }
    w.u8(t.dayAny ? 1 : 0);
    w.u8(t.dayMin);
    w.u8(t.dayMax);
    w.u8(t.dayEnd);
}

bool getTracker(ByteReader& r, TrackerState& t)
{
    t = TrackerState{};
    t.started = r.u8() != 0;
    t.openDay = r.i32();
    t.frontierUtc = r.u32();
    t.lastUtc = r.u32();
    t.lastDay = r.i32();
    t.haveBefore = r.u8() != 0;
    t.energyF = r.i32();
    t.carryZone = r.u8();
    t.carryLeft = r.u8();
    if (!t.base.load(r)) {
        return false;
    }
    for (DayBase& b : t.bases) {
        b.day = r.i32();
        b.sleepHr = r.u8();
        b.restHr = r.u8();
        b.sleepX10 = r.u16();
        b.spellsBefore = r.u8();
    }
    for (SettledWindow& s : t.windows) {
        s.day = r.i32();
        s.found = r.u8() != 0;
        s.startUtc = r.u32();
        s.endUtc = r.u32();
    }
    t.asleepN = r.u8();
    for (uint16_t& v : t.asleep) {
        v = r.u16();
    }
    const uint16_t bins = r.u16();
    if (bins > 256) {
        return false;
    }
    for (uint16_t k = 0; k < bins; ++k) {
        const uint8_t bpm = r.u8();
        const uint16_t c = r.u16();
        t.hist.setBin(bpm, c);
    }
    t.spellCount = r.u8();
    if (t.spellCount > kDaySpells) {
        return false;
    }
    for (uint8_t k = 0; k < t.spellCount; ++k) {
        DaySpell& s = t.spells[k];
        s.startUtc = r.u32();
        s.startMinute = r.u16();
        s.minutes = r.u16();
        const uint8_t kind = r.u8();
        if (kind > static_cast<uint8_t>(SpellKind::RaisedRest)) {
            return false;
        }
        s.kind = static_cast<SpellKind>(kind);
        s.hr = r.u8();
    }
    t.dayAny = r.u8() != 0;
    t.dayMin = r.u8();
    t.dayMax = r.u8();
    t.dayEnd = r.u8();
    return r.ok() && t.asleepN <= TrackerState::kDebt && t.energyF >= 0 && t.energyF <= EnergyModel::kMax &&
           t.dayMin <= 100 && t.dayMax <= 100 && t.dayEnd <= 100;
}

void putNight(ByteWriter& w, const NightBrief& b)
{
    w.i32(b.day);
    w.u16(b.startMinute);
    w.u16(b.endMinute);
    w.u16(b.asleepMin);
    w.u16(b.wasoMin);
    w.u16(b.sleepHrX10);
    w.u16(b.lowest30X10);
    w.u16(b.baselineSleepX10);
    w.u16(b.floorMin);
    w.i16(b.tempX10);
    w.i16(b.debt7);
    w.u8(b.awakenings);
    w.u8(b.efficiencyPct);
    w.u8(b.readiness);
    w.u8(b.driver);
    w.u8(b.energyBed);
    w.u8(b.energyWake);
    w.u8(b.flags);
}

void getNight(ByteReader& r, NightBrief& b)
{
    b.day = r.i32();
    b.startMinute = r.u16();
    b.endMinute = r.u16();
    b.asleepMin = r.u16();
    b.wasoMin = r.u16();
    b.sleepHrX10 = r.u16();
    b.lowest30X10 = r.u16();
    b.baselineSleepX10 = r.u16();
    b.floorMin = r.u16();
    b.tempX10 = r.i16();
    b.debt7 = r.i16();
    b.awakenings = r.u8();
    b.efficiencyPct = r.u8();
    b.readiness = r.u8();
    b.driver = r.u8();
    b.energyBed = r.u8();
    b.energyWake = r.u8();
    b.flags = r.u8();
}

void putDay(ByteWriter& w, const DayBrief& b)
{
    w.i32(b.day);
    w.u16(b.restingX10);
    w.u16(b.napMin);
    w.u16(b.restMin);
    w.u16(b.raisedMin);
    w.u8(b.energyMin);
    w.u8(b.energyMax);
    w.u8(b.energyEnd);
    w.u8(b.naps);
    w.u8(b.flags);
}

void getDay(ByteReader& r, DayBrief& b)
{
    b.day = r.i32();
    b.restingX10 = r.u16();
    b.napMin = r.u16();
    b.restMin = r.u16();
    b.raisedMin = r.u16();
    b.energyMin = r.u8();
    b.energyMax = r.u8();
    b.energyEnd = r.u8();
    b.naps = r.u8();
    b.flags = r.u8();
}

uint32_t readU32(const uint8_t* p)
{
    return static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8) | (static_cast<uint32_t>(p[2]) << 16) |
           (static_cast<uint32_t>(p[3]) << 24);
}
} // namespace

size_t encodeState(const TrackerState& t, const History& h, const AppExtras& x, uint8_t* out, size_t cap)
{
    if (out == nullptr || cap < kHeaderBytes + 4) {
        return 0;
    }
    ByteWriter w(out + kHeaderBytes, cap - kHeaderBytes - 4);
    putTracker(w, t);
    w.u8(static_cast<uint8_t>(h.nights()));
    for (size_t back = h.nights(); back-- > 0;) {
        putNight(w, h.night(back));
    }
    w.u8(static_cast<uint8_t>(h.days()));
    for (size_t back = h.days(); back-- > 0;) {
        putDay(w, h.day(back));
    }
    w.u32(x.lastCheckIn.utc);
    w.u8(x.lastCheckIn.feel);
    w.u8(x.lastCheckIn.tags);
    w.u32(x.firstUtc);
    w.u16(x.starts);
    for (uint8_t z : x.zones) {
        w.u8(z);
    }
    if (!w.ok()) {
        return 0;
    }
    const uint32_t payload = static_cast<uint32_t>(w.size());
    ByteWriter head(out, kHeaderBytes);
    head.u8('X');
    head.u8('E');
    head.u8('S');
    head.u8('T');
    head.u16(kStateVersion);
    head.u16(0);
    head.u32(payload);
    const size_t body = kHeaderBytes + payload;
    ByteWriter tail(out + body, 4);
    tail.u32(crc32(out, body));
    return body + 4;
}

StateLoad decodeState(const uint8_t* in, size_t len, TrackerState& t, History& h, AppExtras& x)
{
    t = TrackerState{};
    h.clear();
    x = AppExtras{};
    if (in == nullptr || len == 0) {
        return StateLoad::Empty;
    }
    if (len < kHeaderBytes + 4) {
        return StateLoad::Corrupt;
    }
    ByteReader head(in, kHeaderBytes);
    if (!(head.u8() == 'X' && head.u8() == 'E' && head.u8() == 'S' && head.u8() == 'T')) {
        return StateLoad::NotOurs;
    }
    const uint16_t version = head.u16();
    head.u16();
    const uint32_t payload = head.u32();
    if (version != kStateVersion) {
        return StateLoad::OtherVersion;
    }
    if (payload > len - kHeaderBytes - 4 || crc32(in, kHeaderBytes + payload) != readU32(in + kHeaderBytes + payload)) {
        return StateLoad::Corrupt;
    }
    ByteReader r(in + kHeaderBytes, payload);
    bool ok = getTracker(r, t);
    const uint8_t nights = ok ? r.u8() : 0;
    ok = ok && nights <= History::kKeep;
    for (uint8_t k = 0; ok && k < nights; ++k) {
        NightBrief b;
        getNight(r, b);
        h.add(b);
    }
    const uint8_t days = ok ? r.u8() : 0;
    ok = ok && days <= History::kKeep;
    for (uint8_t k = 0; ok && k < days; ++k) {
        DayBrief b;
        getDay(r, b);
        h.add(b);
    }
    if (ok) {
        x.lastCheckIn.utc = r.u32();
        x.lastCheckIn.feel = r.u8();
        x.lastCheckIn.tags = r.u8();
        x.firstUtc = r.u32();
        x.starts = r.u16();
        for (uint8_t& z : x.zones) {
            z = r.u8();
        }
    }
    if (!ok || !r.ok() || r.pos() != payload || x.lastCheckIn.feel > 5) {
        t = TrackerState{};
        h.clear();
        x = AppExtras{};
        return StateLoad::Corrupt;
    }
    return StateLoad::Ok;
}

} // namespace XEnergy
