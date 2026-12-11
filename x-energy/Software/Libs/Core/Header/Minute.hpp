/**
 ******************************************************************************
 * @file    Minute.hpp
 * @brief   X Energy's minute: what the sensors said in one minute, trimmed to
 *          what the sleep, nap, wear and Energy rules use (x-energy/docs/NOTES.md,
 *          "SL1"), and the label each minute ends up with.
 *
 * Pure data, header-only, no heap. The service builds one a minute
 * (MinuteBuilder); the host tools build them from the Energy Probe's CSV rows.
 ******************************************************************************
 */

#ifndef XENERGY_MINUTE_HPP
#define XENERGY_MINUTE_HPP

#include <cstdint>

namespace XEnergy
{

constexpr uint16_t kNone16 = 0xFFFF;
constexpr int16_t  kNoTemp = INT16_MIN;

enum MinuteFlag : uint8_t {
    kFlagCharging  = 1u << 0,   ///< on the charger: never worn
    kFlagHasMotion = 1u << 1,   ///< the accelerometer delivered this minute
    kFlagHasHeart  = 1u << 2,   ///< some heart rate arrived (any trust)
    kFlagHeartOff  = 1u << 3,   ///< Battery saver had heart rate off this minute (HeartPlan)
    kFlagMask      = 0x0F,
};

/// 20 bytes: the resident app holds up to a day of them (Tracker), so only what a rule reads
/// is kept (SL2 dropped ENMO, the sample counts and significant motion, which none used).
struct Minute {
    uint32_t utc         = 0;        ///< the minute's start, UTC seconds
    int32_t  day         = 0;        ///< local date, days since 1970-01-01
    uint16_t minuteOfDay = 0;        ///< local, 0 to 1439
    uint16_t maxStepX10  = kNone16;  ///< largest change between 5-second arm angles, tenths of a degree
    uint16_t changeX10   = kNone16;  ///< the minute's summed angle change, tenths of a degree
    uint8_t  hrGood      = 0;        ///< mean heart rate of samples at trust 2 or more; 0 none
    uint8_t  hrGoodMin   = 0;        ///< their lowest; 0 none
    uint8_t  hrAny       = 0;        ///< mean at trust 1 to 3 (Race's gate), for effort; 0 none
    uint8_t  flags       = 0;        ///< MinuteFlag
    int16_t  tempX10     = kNoTemp;  ///< the watch's temperature, tenths of a degree C

    bool hasMotion() const { return (flags & kFlagHasMotion) != 0 && maxStepX10 != kNone16; }
    bool charging() const { return (flags & kFlagCharging) != 0; }
    bool heartOff() const { return (flags & kFlagHeartOff) != 0; }
};

static_assert(sizeof(Minute) == 20, "the Tracker's span is sized on a 20-byte minute");

/// What a minute turned out to be, once its night and day are worked out.
enum class Label : uint8_t {
    Unknown = 0,     ///< no movement data (a gap, or nothing recorded)
    OffWrist,        ///< charging, or the arm frozen for 10 minutes or more
    Asleep,          ///< in the main sleep window, inactive
    AwakeInNight,    ///< in the main sleep window, not inactive
    Nap,             ///< a daytime nap
    Rest,            ///< still, awake, heart rate near resting
    RaisedRest,      ///< still, awake, heart rate well above resting
    Awake,           ///< everything else
};

inline const char* labelCode(Label l)
{
    switch (l) {
        case Label::Unknown:      return "unknown";
        case Label::OffWrist:     return "off";
        case Label::Asleep:       return "asleep";
        case Label::AwakeInNight: return "awake_night";
        case Label::Nap:          return "nap";
        case Label::Rest:         return "rest";
        case Label::RaisedRest:   return "raised";
        case Label::Awake:        return "awake";
    }
    return "?";
}

/// Still: no 5-second step over 5 degrees (van Hees et al. 2015: "no change in arm angle
/// greater than 5 degrees").
constexpr uint16_t kStillStepX10 = 50;

inline bool isStill(const Minute& m)
{
    return m.hasMotion() && m.maxStepX10 <= kStillStepX10;
}

/// Two minutes are consecutive when their starts are one minute apart (give or take
/// the row-closing jitter).
inline bool consecutive(const Minute& a, const Minute& b)
{
    return b.utc > a.utc && b.utc - a.utc <= 90u;
}

} // namespace XEnergy

#endif // XENERGY_MINUTE_HPP
