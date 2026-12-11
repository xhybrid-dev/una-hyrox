/**
 ******************************************************************************
 * @file    Text.hpp
 * @brief   X Energy's words and number formats, for the screens.
 *
 * British English. A wellness app: no word here claims to detect anything, the
 * score is "Energy" (never Garmin's name for theirs), and raised heart rate at
 * rest is called just that, never stress (the watch cannot tell worry from
 * coffee, heat or illness). Every string's fit on the round face is checked by
 * the GUI's audit (docs/experiments/audit.sh).
 *
 * Header-only (the GUI process links no core sources), integer formatting
 * (no %f), no heap.
 ******************************************************************************
 */

#ifndef XENERGY_TEXT_HPP
#define XENERGY_TEXT_HPP

#include <cstddef>
#include <cstdint>
#include <cstdio>

#include "CheckIn.hpp"
#include "EnergyNow.hpp"
#include "Day.hpp"
#include "Minute.hpp"
#include "Morning.hpp"

namespace XEnergy
{
namespace Text
{

/// "07:12". Returns the length (0 if it does not fit).
inline size_t clock(uint16_t minuteOfDay, char* out, size_t cap)
{
    if (out == nullptr || cap == 0) {
        return 0;
    }
    const int n = std::snprintf(out, cap, "%02u:%02u", static_cast<unsigned>((minuteOfDay / 60u) % 24u),
                                static_cast<unsigned>(minuteOfDay % 60u));
    return n > 0 && static_cast<size_t>(n) < cap ? static_cast<size_t>(n) : 0;
}

/// "7h 32m", "7h", "45m".
inline size_t duration(uint32_t minutes, char* out, size_t cap)
{
    if (out == nullptr || cap == 0) {
        return 0;
    }
    const unsigned h = static_cast<unsigned>(minutes / 60u);
    const unsigned m = static_cast<unsigned>(minutes % 60u);
    int n = 0;
    if (h == 0) {
        n = std::snprintf(out, cap, "%um", m);
    } else if (m == 0) {
        n = std::snprintf(out, cap, "%uh", h);
    } else {
        n = std::snprintf(out, cap, "%uh %02um", h, m);
    }
    return n > 0 && static_cast<size_t>(n) < cap ? static_cast<size_t>(n) : 0;
}

/// The same, with whole hours from 10 hours on ("7h 32m", "12h"): for sleep debt, where minutes
/// past ten hours mean nothing.
inline size_t roughDuration(uint32_t minutes, char* out, size_t cap)
{
    if (minutes < 600u) {
        return duration(minutes, out, cap);
    }
    if (out == nullptr || cap == 0) {
        return 0;
    }
    const int n = std::snprintf(out, cap, "%uh", static_cast<unsigned>((minutes + 30u) / 60u));
    return n > 0 && static_cast<size_t>(n) < cap ? static_cast<size_t>(n) : 0;
}

/// The same, compact, for a narrow column: "45m", "1h05", "23h59".
inline size_t shortDuration(uint32_t minutes, char* out, size_t cap)
{
    if (out == nullptr || cap == 0) {
        return 0;
    }
    const unsigned h = static_cast<unsigned>(minutes / 60u);
    const unsigned m = static_cast<unsigned>(minutes % 60u);
    const int n = h == 0 ? std::snprintf(out, cap, "%um", m) : std::snprintf(out, cap, "%uh%02u", h, m);
    return n > 0 && static_cast<size_t>(n) < cap ? static_cast<size_t>(n) : 0;
}

/// Tenths rounded to a whole number: 523 is "52" (heart rate in a sentence).
inline size_t wholeOfTenths(uint32_t x10, char* out, size_t cap)
{
    if (out == nullptr || cap == 0) {
        return 0;
    }
    const int n = std::snprintf(out, cap, "%u", static_cast<unsigned>((x10 + 5u) / 10u));
    return n > 0 && static_cast<size_t>(n) < cap ? static_cast<size_t>(n) : 0;
}

/// Tenths as "47.3" (or "-0.4").
inline size_t tenths(int32_t x10, char* out, size_t cap)
{
    if (out == nullptr || cap == 0) {
        return 0;
    }
    const bool neg = x10 < 0;
    const unsigned a = static_cast<unsigned>(neg ? -x10 : x10);
    const int n = std::snprintf(out, cap, "%s%u.%u", neg ? "-" : "", a / 10u, a % 10u);
    return n > 0 && static_cast<size_t>(n) < cap ? static_cast<size_t>(n) : 0;
}

/// A whole-number difference with its sign: "+3", "-2", "0".
inline size_t signedWhole(int32_t v, char* out, size_t cap)
{
    if (out == nullptr || cap == 0) {
        return 0;
    }
    const int n = v > 0 ? std::snprintf(out, cap, "+%d", static_cast<int>(v))
                        : std::snprintf(out, cap, "%d", static_cast<int>(v));
    return n > 0 && static_cast<size_t>(n) < cap ? static_cast<size_t>(n) : 0;
}

/// What the wearer is doing now, from the minute's label.
inline const char* stateWord(Label l, bool charging)
{
    if (charging) {
        return "Charging";
    }
    switch (l) {
        case Label::Unknown:      return "No data";
        case Label::OffWrist:     return "Off the wrist";
        case Label::Asleep:       return "Asleep";
        case Label::AwakeInNight: return "Awake in the night";
        case Label::Nap:          return "Napping";
        case Label::Rest:         return "Resting";
        case Label::RaisedRest:   return "Still, heart rate up";
        case Label::Awake:        return "Awake";
    }
    return "";
}

/// Energy in a word, beside the number: the family's five levels (Drained, Low, Balanced,
/// Energised, Fully charged; hybridx-link's EnergyNow.hpp), so the app, its glance and Streak agree.
inline const char* energyWord(uint8_t energy)
{
    return HybridXLink::energyLevelWord(energy);
}

/// What pulled readiness down most.
inline const char* driverWord(Driver d)
{
    switch (d) {
        case Driver::None:       return "";
        case Driver::NoNight:    return "No night found";
        case Driver::ShortNight: return "Short night";
        case Driver::HeartUp:    return "Sleep heart rate up";
        case Driver::SleepDebt:  return "Sleep debt";
    }
    return "";
}

inline const char* spellWord(SpellKind k)
{
    switch (k) {
        case SpellKind::Nap:        return "Nap";
        case SpellKind::Rest:       return "Rest";
        case SpellKind::RaisedRest: return "Raised HR at rest";
    }
    return "";
}

inline const char* tagWord(uint8_t tag)
{
    switch (tag) {
        case kTagCaffeine: return "Caffeine";
        case kTagAlcohol:  return "Alcohol";
        case kTagLateMeal: return "Late meal";
        case kTagUnwell:   return "Unwell";
    }
    return "";
}

/// While the baselines fill (three nights): "Learning: night 1 of 3".
inline size_t learning(uint8_t nightsKnown, uint8_t need, char* out, size_t cap)
{
    if (out == nullptr || cap == 0) {
        return 0;
    }
    const unsigned night = static_cast<unsigned>(nightsKnown < need ? nightsKnown + 1 : need);
    const int n = std::snprintf(out, cap, "Learning: night %u of %u", night, static_cast<unsigned>(need));
    return n > 0 && static_cast<size_t>(n) < cap ? static_cast<size_t>(n) : 0;
}

/// The same, short, for Home's bottom line: "Learning 1 of 3".
inline size_t learningShort(uint8_t nightsKnown, uint8_t need, char* out, size_t cap)
{
    if (out == nullptr || cap == 0) {
        return 0;
    }
    const unsigned night = static_cast<unsigned>(nightsKnown < need ? nightsKnown + 1 : need);
    const int n = std::snprintf(out, cap, "Learning %u of %u", night, static_cast<unsigned>(need));
    return n > 0 && static_cast<size_t>(n) < cap ? static_cast<size_t>(n) : 0;
}

/// "Thu 4 Dec" from a weekday (0 Monday) and a date.
inline const char* weekdayShort(uint8_t weekdayMon0)
{
    static const char* const kNames[7] = {"Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"};
    return weekdayMon0 < 7 ? kNames[weekdayMon0] : "";
}

/// Monday 0 from days since 1970-01-01 (a Thursday).
inline uint8_t weekdayOf(int32_t day)
{
    const int32_t w = (day + 3) % 7;
    return static_cast<uint8_t>(w < 0 ? w + 7 : w);
}

} // namespace Text
} // namespace XEnergy

#endif // XENERGY_TEXT_HPP
