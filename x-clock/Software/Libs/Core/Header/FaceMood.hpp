/**
 ******************************************************************************
 * @file    FaceMood.hpp
 * @brief   The voice: one headline at most, from the first rule that fires (x-clock/docs/DESIGN.md).
 *
 * The order is the decision: looking after the wearer first (night, battery), then what is coming
 * (a race), then looking after the body (ease off), then what they have earned (engine, week closed,
 * banked), then what is due (the plan, rest, sessions to go), then a good-news word (fresh legs) and the
 * first word of a new watch. **There is no rule for a missed day, so a miss never gets a word.**
 * British English; every headline is at most 13 capitals (Anton 32 on the disc) and every line at most
 * 25 characters (Space Grotesk Medium 16), both measured against the real fonts in the audit.
 ******************************************************************************
 */

#ifndef HYBRID_CLOCK_FACE_MOOD_HPP
#define HYBRID_CLOCK_FACE_MOOD_HPP

#include <cstddef>
#include <cstdint>

#include "FaceView.hpp"
#include "StreakNow.hpp"
#include "TodayFile.hpp"

namespace HybridClock
{

/// The hour the night starts and ends: the voice is silent and every colour drops a level in between.
inline constexpr uint8_t kNightFrom  = 22;
inline constexpr uint8_t kNightTo    = 6;
/// A session still to do by this hour reads "STILL ON".
inline constexpr uint8_t kStillOnHour = 19;
/// The battery at or below which the face says so.
inline constexpr uint8_t kLowBattery = 15;
/// A VO2max that rose within this long is news.
inline constexpr uint32_t kEngineWindowSec = 86400;
/// A plan that ends within this many days is a race window.
inline constexpr int16_t kRaceWindowDays = 7;

inline constexpr bool isNight(uint8_t hour) { return hour >= kNightFrom || hour < kNightTo; }

struct MoodContext {
    bool     clockValid = false;
    uint8_t  hour       = 12;
    uint8_t  wday       = 0;          ///< Monday 0
    bool     charging   = false;
    uint8_t  battery    = 255;        ///< percent, 255 unknown
    FormZone zone       = FormZone::Unknown;
    int16_t  form       = 0;          ///< whole points
    bool     engineRose = false;
    int16_t  engineDelta10 = 0;
    HybridXLink::StreakLine streak;   ///< Streak's line for this week (show false: Streak has not saved)
    bool     trainedToday = false;
    bool     anySessions  = false;
    XTraining::TodayFile::State planState = XTraining::TodayFile::State::NoFile;
    const XTraining::TodayDay*  planToday = nullptr;
    const XTraining::TodayDay*  planNext  = nullptr;
    int16_t  raceDays   = -1;         ///< days to the plan's last day, 0..kRaceWindowDays, or -1
};

struct MoodResult {
    Mood    mood = Mood::Silent;
    Tone    tone = Tone::White;
    char    head[kHeadChars] = {};
    char    line[kLineChars] = {};
};

MoodResult decideMood(const MoodContext& c);

/// "20 min 4:16/km": a plan row's own words, or just what when both do not fit @p cap.
void planLine(const XTraining::TodayDay& d, char* out, size_t cap);

/// The headline for a kind of session ("TEMPO", "LONG RUN"), and the word for "Next: Thu Tempo".
const char* kindHead(XTraining::Kind k);
const char* kindWord(XTraining::Kind k);

} // namespace HybridClock

#endif // HYBRID_CLOCK_FACE_MOOD_HPP
