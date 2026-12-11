/**
 ******************************************************************************
 * @file    RunJournal.hpp
 * @brief   HybridX Run: the journal behind "Resume later" (docs/NOTES.md,
 *          "Resume later").
 *
 * A run's totals live in SDK counters whose state cannot be saved, so a parked
 * run is kept as what fed them: every sensor sample the service acted on, the
 * once-a-second ticks, and the pause, resume and lap events, each with the
 * watch's millisecond clock. On reopening, the service feeds them back through
 * the same code, so every total, VO2max window and lap rebuilds exactly.
 *
 * File: a Header (kHeaderBytes), then records back to back. A record is
 *   type u8, ms u32, then that type's payload (kinds below), little-endian.
 * A torn last record (power loss) is simply not read. Floats travel as their
 * raw 32 bits. Integers only otherwise; no heap; pure C++ (no SDK).
 ******************************************************************************
 */

#ifndef RUN_JOURNAL_HPP
#define RUN_JOURNAL_HPP

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace RunVo2::Journal
{

enum class Type : uint8_t {
    Tick     = 1,   ///< utc
    Pause    = 2,   ///< utc
    Resume   = 3,   ///< utc
    Lap      = 4,   ///< utc, b[0] = the lap trigger (a manual lap)
    Loc      = 5,   ///< utc = the fix time, f = lat, lon, alt, b[0] = fix
    Speed    = 6,   ///< f = m/s, b[0] = valid, b[1] = dead reckoning
    Grade    = 7,   ///< f = percent, b[0] = valid
    Dist     = 8,   ///< utc = the sample time, f = metres
    Pressure = 9,   ///< f = pressure, p0 (the sensor's sea-level reference)
    Hr       = 10,  ///< f = bpm, trust, b = source, optical, external
    Cadence  = 11,  ///< f = steps/min, b[0] = valid
    Battery  = 12,  ///< f = percent
    BatteryV = 13,  ///< f = volts
};

struct Event {
    Type     type = Type::Tick;
    uint32_t ms   = 0;       ///< the watch's wrapping millisecond clock
    uint32_t utc  = 0;
    float    f[3] = {};
    uint8_t  b[3] = {};
};

/// Payload bytes after the 5-byte prefix: the utc, then floats, then bytes.
struct Layout { bool utc; uint8_t floats; uint8_t bytes; };

constexpr Layout layoutOf(Type t)
{
    switch (t) {
    case Type::Tick:     return {true,  0, 0};
    case Type::Pause:    return {true,  0, 0};
    case Type::Resume:   return {true,  0, 0};
    case Type::Lap:      return {true,  0, 1};
    case Type::Loc:      return {true,  3, 1};
    case Type::Speed:    return {false, 1, 2};
    case Type::Grade:    return {false, 1, 1};
    case Type::Dist:     return {true,  1, 0};
    case Type::Pressure: return {false, 2, 0};
    case Type::Hr:       return {false, 2, 3};
    case Type::Cadence:  return {false, 1, 1};
    case Type::Battery:  return {false, 1, 0};
    case Type::BatteryV: return {false, 1, 0};
    }
    return {false, 0, 0};
}

constexpr bool known(uint8_t t) { return t >= 1 && t <= 13; }

constexpr size_t kPrefixBytes = 5;
constexpr size_t kMaxRecordBytes = kPrefixBytes + 4 + 3 * 4 + 3;

constexpr size_t sizeOf(Type t)
{
    const Layout l = layoutOf(t);
    return kPrefixBytes + (l.utc ? 4u : 0u) + 4u * l.floats + l.bytes;
}

namespace detail
{
inline void put32(uint8_t* p, uint32_t v)
{
    p[0] = static_cast<uint8_t>(v);
    p[1] = static_cast<uint8_t>(v >> 8);
    p[2] = static_cast<uint8_t>(v >> 16);
    p[3] = static_cast<uint8_t>(v >> 24);
}
inline uint32_t get32(const uint8_t* p)
{
    return static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8) |
           (static_cast<uint32_t>(p[2]) << 16) | (static_cast<uint32_t>(p[3]) << 24);
}
inline void putF(uint8_t* p, float v)
{
    uint32_t u;
    std::memcpy(&u, &v, 4);
    put32(p, u);
}
inline float getF(const uint8_t* p)
{
    const uint32_t u = get32(p);
    float v;
    std::memcpy(&v, &u, 4);
    return v;
}
}  // namespace detail

/// Write @p e at @p out. Returns the bytes written, 0 if @p cap is too small.
inline size_t encode(const Event& e, uint8_t* out, size_t cap)
{
    const size_t n = sizeOf(e.type);
    if (cap < n) {
        return 0;
    }
    const Layout l = layoutOf(e.type);
    out[0] = static_cast<uint8_t>(e.type);
    detail::put32(out + 1, e.ms);
    size_t o = kPrefixBytes;
    if (l.utc) {
        detail::put32(out + o, e.utc);
        o += 4;
    }
    for (uint8_t i = 0; i < l.floats; ++i, o += 4) {
        detail::putF(out + o, e.f[i]);
    }
    for (uint8_t i = 0; i < l.bytes; ++i, ++o) {
        out[o] = e.b[i];
    }
    return n;
}

enum class Decode : uint8_t {
    Ok,        ///< one record read
    NeedMore,  ///< the data ends inside a record: a torn tail, read no further
    Bad,       ///< an unknown type: the rest cannot be trusted
};

/// Read one record from @p p (@p n bytes left). On Ok, @p used is its size.
inline Decode decode(const uint8_t* p, size_t n, Event& e, size_t& used)
{
    used = 0;
    if (n == 0) {
        return Decode::NeedMore;
    }
    if (!known(p[0])) {
        return Decode::Bad;
    }
    const Type t = static_cast<Type>(p[0]);
    const size_t need = sizeOf(t);
    if (n < need) {
        return Decode::NeedMore;
    }
    e = Event{};
    e.type = t;
    e.ms = detail::get32(p + 1);
    const Layout l = layoutOf(t);
    size_t o = kPrefixBytes;
    if (l.utc) {
        e.utc = detail::get32(p + o);
        o += 4;
    }
    for (uint8_t i = 0; i < l.floats; ++i, o += 4) {
        e.f[i] = detail::getF(p + o);
    }
    for (uint8_t i = 0; i < l.bytes; ++i, ++o) {
        e.b[i] = p[o];
    }
    used = need;
    return Decode::Ok;
}

// ---------------------------------------------------------------------------
// The header: what a replay must be given to give the same run again.
// ---------------------------------------------------------------------------

constexpr uint32_t kMagic     = 0x31524A58u;   // "XJR1"
constexpr uint8_t  kVersion   = 1;
constexpr size_t   kHeaderBytes = 32;

/// A parked run is only offered for this long; after it, Save or Discard.
constexpr uint32_t kResumeWindowSec = 24u * 3600u;

/// No Energy or readiness (the link's kEnergyFieldNone; FIT's invalid uint8).
constexpr uint8_t kNoEnergy = 0xFF;

struct Header {
    uint32_t startUtc     = 0;   ///< the start startTrack was given (names the .fit)
    uint32_t parkedUtc    = 0;   ///< when it was parked; 0 = still being recorded
    uint32_t settingsHash = 0;   ///< what changes the pipeline; a change refuses a resume
    bool     treadmill    = false;
    /// X Energy's Energy and this morning's readiness at the start (0 to 100, or kNoEnergy), so a
    /// resumed run keeps its start's figures (hybridx-link "Energy in the FIT files").
    uint8_t  energyStart  = kNoEnergy;
    uint8_t  readiness    = kNoEnergy;
};

namespace detail
{
/// 0 to 100 travel as 1 to 101, so 0 (a journal written before these bytes were used) is none.
constexpr uint8_t putPoints(uint8_t v) { return v <= 100u ? static_cast<uint8_t>(v + 1u) : 0u; }
constexpr uint8_t getPoints(uint8_t b) { return b >= 1u && b <= 101u ? static_cast<uint8_t>(b - 1u) : kNoEnergy; }
}  // namespace detail

inline void encodeHeader(const Header& h, uint8_t out[kHeaderBytes])
{
    std::memset(out, 0, kHeaderBytes);
    detail::put32(out, kMagic);
    out[4] = kVersion;
    out[5] = h.treadmill ? 1u : 0u;
    detail::put32(out + 8, h.startUtc);
    detail::put32(out + 12, h.parkedUtc);
    detail::put32(out + 16, h.settingsHash);
    out[20] = detail::putPoints(h.energyStart);
    out[21] = detail::putPoints(h.readiness);
}

inline bool decodeHeader(const uint8_t* p, size_t n, Header& h)
{
    if (n < kHeaderBytes || detail::get32(p) != kMagic || p[4] != kVersion) {
        return false;
    }
    h.treadmill    = (p[5] & 1u) != 0;
    h.startUtc     = detail::get32(p + 8);
    h.parkedUtc    = detail::get32(p + 12);
    h.settingsHash = detail::get32(p + 16);
    h.energyStart  = detail::getPoints(p[20]);
    h.readiness    = detail::getPoints(p[21]);
    return true;
}

/// Can a run parked at @p parkedUtc still be resumed at @p nowUtc? A clock that
/// went backwards (a reset watch) is not resumable either.
constexpr bool resumable(uint32_t parkedUtc, uint32_t nowUtc)
{
    return parkedUtc != 0 && nowUtc >= parkedUtc && nowUtc - parkedUtc <= kResumeWindowSec;
}

/// FNV-1a over a few words, for Header::settingsHash.
inline uint32_t hashWords(const uint32_t* w, size_t n)
{
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < n; ++i) {
        for (int s = 0; s < 32; s += 8) {
            h ^= (w[i] >> s) & 0xFFu;
            h *= 16777619u;
        }
    }
    return h;
}

}  // namespace RunVo2::Journal

#endif  // RUN_JOURNAL_HPP
