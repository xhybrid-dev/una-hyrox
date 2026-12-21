/**
 ******************************************************************************
 * @file    FaceMood.hpp
 * @brief   The voice: one headline at most, from the first rule that fires (x-clock/docs/DESIGN.md).
 *
 * The order is the decision: looking after the wearer first (night, battery), then what is coming (a
 * race), then **what X Training has due today** (Jon, 2 December: a threshold run on the plan must not
 * be called "ease off" by the face; the form band still shows the fatigue), then looking after the body
 * (ease off), then what they have earned (engine, week closed, done), then rest and sessions to go, a
 * good-news word (fresh legs), the first word of a new watch, and last a **status** from whatever data
 * there is (the week's count and form) so the face has something to say without X Training. At night it
 * says nothing. **There is no rule for a missed day, so a miss never gets a word.**
 * British English; every headline is at most 13 capitals (Anton 24 on the disc) and every line at most
 * 25 characters (Space Grotesk Medium 16), both measured against the real fonts in the audit.
 ******************************************************************************
 */

#ifndef HYBRID_CLOCK_FACE_MOOD_HPP
#define HYBRID_CLOCK_FACE_MOOD_HPP

#include <cstddef>
#include <cstdint>

#include "FaceClock.hpp"
#include "FaceView.hpp"
#include "LoadHistory.hpp"
#include "StreakNow.hpp"
#include "TodayFile.hpp"

namespace HybridClock
{

/// A session still to do by this hour reads "STILL ON".
inline constexpr uint8_t kStillOnHour = 19;
/// The battery at or below which the face says so.
inline constexpr uint8_t kLowBattery = 15;
/// TIME FOR REST under this Energy (X Energy's Drained level, HybridXLink::energyLevel 0).
inline constexpr uint8_t kRestEnergy = 20;
/// A VO2max that rose within this long is news.
inline constexpr uint32_t kEngineWindowSec = 86400;
/// A plan that ends within this many days is a race window.
inline constexpr int16_t kRaceWindowDays = 7;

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
    bool     hasForm      = false;     ///< Streak has saved a load window (its figures are known)
    Streak::FormWord formWord = Streak::FormWord::Learning;
    uint16_t historyDays  = 0;         ///< days since Streak began keeping loads
    uint8_t  weekSessions = 0;         ///< sessions this week so far, from the apps' own files
    bool     trainedToday = false;
    bool     anySessions  = false;
    XTraining::TodayFile::State planState = XTraining::TodayFile::State::NoFile;
    const XTraining::TodayDay*  planToday = nullptr;
    const XTraining::TodayDay*  planNext  = nullptr;
    int16_t  raceDays   = -1;         ///< days to the plan's last day, 0..kRaceWindowDays, or -1
    /// X Energy (F5): Energy now in whole points, kNoByte with no fresh file or while it is not shown
    /// (charging, off the wrist); and whether the wearer is asleep or napping now.
    uint8_t  energy     = kNoByte;
    bool     sleeping   = false;
};

struct MoodResult {
    Mood    mood = Mood::Silent;
    Tone    tone = Tone::White;
    char    head[kHeadChars] = {};
    char    line[kLineChars] = {};
};

MoodResult decideMood(const MoodContext& c);

/// The longest plan line (the session and its pace) shown: wider ones show the session alone. About 8 px a character at
/// Space Grotesk Medium 16, on the chord the line sits in (the audit, docs/experiments/audit.sh, measures the real fonts).
inline constexpr size_t kPlanLineChars = 21;

/// "20 min 4:16/km": a plan row's own words, or just the session when both are longer than kPlanLineChars.
void planLine(const XTraining::TodayDay& d, char* out, size_t cap);

/// A short name for the log ("done", "ease_off").
const char* moodName(Mood m);

/// The headline for a kind of session ("TEMPO", "LONG RUN"), and the word for "Next: Thu Tempo".
const char* kindHead(XTraining::Kind k);
const char* kindWord(XTraining::Kind k);

} // namespace HybridClock

#endif // HYBRID_CLOCK_FACE_MOOD_HPP
