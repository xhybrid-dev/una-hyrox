/**
 ******************************************************************************
 * @file    FaceView.hpp
 * @brief   What Hybrid Clock's screen shows, as plain data the service fills and
 *          the GUI draws. Header-only and free of the SDK: the GUI process links no
 *          library source (Trail Quest NOTES, "Toolchain notes").
 *
 * The face is one screen on a 240 px disc, in the HybridX brand:
 *   - the rim: the week, Monday at twelve o'clock. Each day is a training bar graded
 *     none / low / high by its width, brightness and length together (so it still
 *     reads if the panel's colours blur), plus a hairline of the watch's own
 *     all-day movement just inside it;
 *   - the time, large; its colon is the HybridX blade X once a session has counted today;
 *   - one headline (Anton, set once) and one line under it, which say something only
 *     when a rule fires (FaceMood.hpp);
 *   - a form band and the VO2max with its trend;
 *   - if X Energy is on the watch, an Energy gauge at six o'clock, and on a morning, in the VO2max
 *     row's place, readiness, time asleep and the night's shortfall against the sleep need (F5).
 * Every text is made by FaceText.cpp and measured in the host tests to fit the disc.
 ******************************************************************************
 */

#ifndef HYBRID_CLOCK_FACE_VIEW_HPP
#define HYBRID_CLOCK_FACE_VIEW_HPP

#include <climits>
#include <cstdint>

namespace HybridClock
{

/// The days on the rim, and the points of the VO2max trend (X Run keeps ten runs).
inline constexpr uint8_t kDays     = 7;
inline constexpr uint8_t kTrendMax = 10;

/// The longest headline and line, the NUL included. The headline is Anton 24 (it was 32 until 0.1.2): about 11 px a capital
/// at most, so 13 characters (195 px) is the widest that clears the disc where it sits. The line is
/// Space Grotesk Medium 16, about 8 px a character, on a chord of about 150 px.
inline constexpr uint8_t kHeadChars = 14;
inline constexpr uint8_t kLineChars = 26;

/// A day's training, graded (ActivityScore.hpp): width, brightness and length of its bar.
enum class Level : uint8_t { None = 0, Low = 1, High = 2 };

/// The headline's colour, named for what it means (the GUI maps each to the watch's grid).
enum class Tone : uint8_t { White = 0, Yellow = 1, Orange = 2, Red = 3, Green = 4, Cyan = 5, Grey = 6 };

/// The rule that spoke (FaceMood.hpp); Silent when none did.
enum class Mood : uint8_t {
    Silent = 0, Charging, LowBattery, RaceWindow, EaseOff, Engine, WeekClosed, Done, PlanToday, StillOn, RestUp,
    ToGo, FreshLegs, FirstX, Status,
    Rest,   ///< F5: Energy is drained (X Energy); appended so the other values keep theirs
};

/// What the bottom row shows: the VO2max with its trend, or the morning's sleep (F5).
enum class BottomRow : uint8_t { Vo2 = 0, Morning = 1 };

/// No figure, for the one-byte fields below.
inline constexpr uint8_t kNoByte = 255;
/// No shortfall (the need is not known).
inline constexpr int16_t kNoShort = INT16_MIN;

/// Form against fitness, in four zones (the family's thresholds: LoadMath::wordFor): ease off below -30%,
/// building to -10%, steady within 10%, fresh above +10%.
enum class FormZone : int8_t { Unknown = -1, EaseOff = 0, Building = 1, Steady = 2, Fresh = 3 };

struct FaceView {
    uint8_t level[kDays] = {};     ///< Level, Monday first
    uint8_t fill[kDays]  = {};     ///< 0..100: how much of its segment a day's bar covers (its score over "high")
    uint8_t move[kDays]  = {};     ///< 0..100: the inner hairline's length (active minutes over an hour)
    uint8_t planned      = 0;      ///< bit i: a session is planned for day i and still to come
    int8_t  today        = -1;     ///< 0 (Monday) to 6, or -1 while the clock is unset
    uint8_t trained      = 0;      ///< a session has counted today: the colon is the X
    uint8_t night        = 0;      ///< 22:00 to 06:00: every colour drops a level
    uint8_t mood         = 0;      ///< Mood
    uint8_t tone         = 0;      ///< Tone of the headline
    char    head[kHeadChars] = {}; ///< the headline, capitals, or empty
    char    line[kLineChars] = {}; ///< the line under it, or the plan's session, or empty
    int8_t  formZone     = -1;     ///< FormZone
    uint8_t formMarker   = 0;      ///< 0..100 across the band
    uint8_t pad0         = 0;      ///< explicit, so no byte of a view is padding: the service compares views bytewise
    int16_t vo2x10       = 0;      ///< VO2max x 10; 0 = none
    int16_t vo2delta10   = 0;      ///< its change since the run before, x 10
    uint8_t trendCount   = 0;
    uint8_t trend[kTrendMax] = {}; ///< bar heights 2..20, oldest first
    uint8_t battery      = 255;    ///< percent, 255 = not known
    uint8_t charging     = 0;
    // X Energy (F5): all absent when its file is missing or stale.
    uint8_t energy       = kNoByte; ///< Energy now, 0..100; kNoByte = no gauge at all
    uint8_t energyShown  = 0;       ///< 0: the gauge's track only (charging, off the wrist, no data)
    uint8_t bottom       = 0;       ///< BottomRow
    uint8_t readiness    = kNoByte; ///< this morning's readiness, 0..100
    uint16_t asleepMin   = 0;       ///< last night's time asleep, minutes; 0 = no night
    int16_t shortMin     = kNoShort; ///< the need minus time asleep, minutes (negative: over the need)
    uint16_t morningUntil = 0;      ///< local minute of the day the morning row ends (the GUI's own clock ends it)
    uint16_t energyUntil  = 0;      ///< local minute of the day the file stops being fresh (1440: the day's end)
};
static_assert(sizeof(FaceView) == 100, "FaceView has no hidden padding (see pad0): update this if a field is added");

/// The local time, pushed by the service (and kept by the GUI itself in between: FaceClock.hpp).
struct ClockData {
    uint8_t hour      = 0;
    uint8_t minute    = 0;
    uint8_t second    = 0;
    uint8_t wday      = 0;      ///< Monday 0
    uint8_t mday      = 1;
    uint8_t month     = 1;      ///< 1 to 12
    uint8_t is12h     = 0;
    uint8_t monthFirst = 0;     ///< the date reads month before day
    uint8_t valid     = 0;      ///< 0 while the watch has no date
    uint8_t pad[3]    = {};
    int32_t day       = 0;      ///< local day number, days since 1970-01-01
};

} // namespace HybridClock

#endif // HYBRID_CLOCK_FACE_VIEW_HPP
