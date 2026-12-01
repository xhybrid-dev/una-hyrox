/**
 ******************************************************************************
 * @file    LightPolicy.hpp
 * @brief   When the probe asks the kernel to light the screen on a wrist raise
 *          (Gate F0b, x-clock/docs/NOTES.md "The backlight on a raise").
 *
 * The SDK's own apps do this in their service on every WRIST_MOTION: a
 * RequestBacklightSet at full brightness for five seconds. A face cannot do that
 * blindly. The wrist event also fires about nine times an hour asleep, the face
 * is often NOT the app in front, and a backlight draws 20 to 50 mA against a
 * quiet face's 0.6 mA. So the probe asks only when all of these hold, and logs
 * why it did not when one does not:
 *
 *   - today's light mode is on (Auto alternates by local day; light.txt pins it);
 *   - the clock is set, so quiet hours mean something;
 *   - the watch is not charging (it is off the wrist);
 *   - the hour is not in the quiet hours (22:00 to 06:00 by default);
 *   - the face is in front: its GUI reported within the last 8 seconds (a GUI
 *     that is not on screen is not ticked, so it does not report);
 *   - the last light, or control sample, was at least 10 seconds ago.
 *
 * Everything here is pure: the caller passes the numbers in. Times are the OS
 * millisecond tick, so every difference is unsigned and the wrap at about 49 days
 * is harmless.
 *
 * light.txt (put in the probe's own folder over USB; read at start and at midnight):
 *     on|off|auto  [timeoutMs  [quietFromHour  [quietToHour]]]
 * e.g. "on 3000 22 6". Anything else is Auto with the defaults; a number that does
 * not parse, or an hour above 23, ends the line and the rest keep their defaults.
 ******************************************************************************
 */

#ifndef HYBRID_CLOCK_LIGHT_POLICY_HPP
#define HYBRID_CLOCK_LIGHT_POLICY_HPP

// Forked from the Clock Probe's header of the same name (x-clock/Tools/Probe, 2 December 2026): the probe is
// frozen, so this copy is the face's own and is not drift-checked.

#include <cstddef>
#include <cstdint>

namespace HybridClock
{

enum class LightSetting : uint8_t { Auto = 0, On = 1, Off = 2 };

inline constexpr uint16_t kLightTimeoutDefaultMs = 3000;
inline constexpr uint16_t kLightTimeoutMinMs     = 1000;
inline constexpr uint16_t kLightTimeoutMaxMs     = 10000;
inline constexpr uint8_t  kQuietFromDefault      = 22;
inline constexpr uint8_t  kQuietToDefault        = 6;
/// A light, or a control sample, is at least this long after the last one.
inline constexpr uint32_t kLightDebounceMs       = 10000;
/// The face counts as in front if its GUI reported within this long (it reports every five seconds).
inline constexpr uint32_t kLightHiddenAfterMs    = 8000;
inline constexpr uint32_t kNever                 = 0xFFFFFFFFu;

struct LightConfig {
    LightSetting setting   = LightSetting::Auto;
    uint16_t     timeoutMs = kLightTimeoutDefaultMs;
    uint8_t      quietFrom = kQuietFromDefault;   ///< hour 0..23; equal to quietTo means no quiet hours
    uint8_t      quietTo   = kQuietToDefault;
};

/// Is the light on for the local day @p dayNumber (days since 1970-01-01)? Auto is on for an odd day, so the
/// wrist's own alternation (even days) and this one together keep the wrist subscription on every day.
constexpr bool lightOn(LightSetting setting, int32_t dayNumber)
{
    return setting == LightSetting::On || (setting == LightSetting::Auto && (dayNumber % 2 != 0));
}

/// Is @p hour (0..23) inside the quiet hours [from, to)? They wrap midnight when from is after to; from == to is none.
constexpr bool inQuietHours(uint8_t hour, uint8_t from, uint8_t to)
{
    if (from == to) {
        return false;
    }
    return from < to ? (hour >= from && hour < to) : (hour >= from || hour < to);
}

/// Read light.txt's text. Never throws a surprise: junk is Auto and the defaults.
inline LightConfig parseLightText(const char* text, size_t len)
{
    LightConfig c;
    if (text == nullptr) {
        return c;
    }
    size_t i = 0;
    auto space = [&](char ch) {
        return ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n' || ch == '\0';
    };
    auto skip = [&]() {
        while (i < len && space(text[i])) {
            ++i;
        }
    };
    auto lower = [](char ch) { return (ch >= 'A' && ch <= 'Z') ? static_cast<char>(ch + 32) : ch; };
    // The next whitespace-separated token as [from, i).
    auto token = [&](size_t& from) {
        skip();
        from = i;
        while (i < len && !space(text[i])) {
            ++i;
        }
        return i > from;
    };
    auto isWord = [&](size_t from, const char* w) {
        size_t k = 0;
        while (w[k] != '\0') {
            if (from + k >= i || lower(text[from + k]) != w[k]) {
                return false;
            }
            ++k;
        }
        return from + k == i;   // the token ends exactly there
    };
    // A token of digits only, at most five of them (so no overflow); false if it is anything else.
    auto number = [&](uint32_t& v) {
        size_t from = 0;
        if (!token(from) || i - from > 5) {
            return false;
        }
        uint32_t n = 0;
        for (size_t k = from; k < i; ++k) {
            if (text[k] < '0' || text[k] > '9') {
                return false;
            }
            n = n * 10u + static_cast<uint32_t>(text[k] - '0');
        }
        v = n;
        return true;
    };

    size_t from = 0;
    if (!token(from)) {
        return c;
    }
    if (isWord(from, "on")) {
        c.setting = LightSetting::On;
    } else if (isWord(from, "off")) {
        c.setting = LightSetting::Off;
    } else if (isWord(from, "auto")) {
        c.setting = LightSetting::Auto;
    } else {
        return c;   // not a word we know: all defaults
    }

    uint32_t v = 0;
    if (!number(v)) {
        return c;
    }
    c.timeoutMs = static_cast<uint16_t>(v < kLightTimeoutMinMs ? kLightTimeoutMinMs
                                                               : (v > kLightTimeoutMaxMs ? kLightTimeoutMaxMs : v));
    if (!number(v) || v > 23u) {
        return c;
    }
    c.quietFrom = static_cast<uint8_t>(v);
    if (!number(v) || v > 23u) {
        return c;
    }
    c.quietTo = static_cast<uint8_t>(v);
    return c;
}

inline const char* lightSettingName(LightSetting s)
{
    return s == LightSetting::On ? "on" : (s == LightSetting::Off ? "off" : "auto");
}

// ---- the decision ---------------------------------------------------------------------------

enum class LightDecision : uint8_t {
    Send = 0,
    SkipOff,        ///< today's light mode is off
    SkipNoClock,    ///< the watch has no real date or time yet
    SkipCharging,   ///< on the charger, so off the wrist
    SkipQuiet,      ///< inside the quiet hours
    SkipHidden,     ///< another app is in front: the GUI is not reporting
    SkipDebounce,   ///< a light, or a control sample, a moment ago
};
inline constexpr uint8_t kLightDecisionCount = 7;

struct LightInput {
    bool     lightToday     = false;   ///< lightOn(setting, today)
    bool     clockValid     = false;
    bool     charging       = false;
    uint8_t  hour           = 0;       ///< local hour 0..23
    uint32_t guiReportAgeMs = kNever;  ///< ms since the GUI last reported; kNever if it has not
    uint32_t sinceLastMs    = kNever;  ///< ms since the last light or control sample; kNever if none
};

/// What to do with a wrist raise. The first rule that applies wins, in the order of the enum.
inline LightDecision decideLight(const LightConfig& cfg, const LightInput& in)
{
    if (!in.lightToday) {
        return LightDecision::SkipOff;
    }
    if (!in.clockValid) {
        return LightDecision::SkipNoClock;
    }
    if (in.charging) {
        return LightDecision::SkipCharging;
    }
    if (inQuietHours(in.hour, cfg.quietFrom, cfg.quietTo)) {
        return LightDecision::SkipQuiet;
    }
    if (in.guiReportAgeMs == kNever || in.guiReportAgeMs > kLightHiddenAfterMs) {
        return LightDecision::SkipHidden;
    }
    if (in.sinceLastMs != kNever && in.sinceLastMs < kLightDebounceMs) {
        return LightDecision::SkipDebounce;
    }
    return LightDecision::Send;
}

/// A raise the light would have lit, had today's mode been on: the control sample's trigger. A light-off day takes
/// a few of these to see whether the kernel lights the screen on a raise by itself.
inline bool isControlRaise(const LightConfig& cfg, LightInput in)
{
    if (in.lightToday) {
        return false;
    }
    in.lightToday = true;
    return decideLight(cfg, in) == LightDecision::Send;
}

inline const char* lightDecisionName(LightDecision d)
{
    switch (d) {
        case LightDecision::Send:         return "sent";
        case LightDecision::SkipOff:      return "off";
        case LightDecision::SkipNoClock:  return "noclock";
        case LightDecision::SkipCharging: return "charging";
        case LightDecision::SkipQuiet:    return "quiet";
        case LightDecision::SkipHidden:   return "hidden";
        case LightDecision::SkipDebounce: return "debounce";
    }
    return "?";
}

} // namespace HybridClock

#endif // HYBRID_CLOCK_LIGHT_POLICY_HPP
