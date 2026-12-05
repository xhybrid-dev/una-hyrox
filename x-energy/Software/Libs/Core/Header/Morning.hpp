/**
 ******************************************************************************
 * @file    Morning.hpp
 * @brief   The morning's verdicts: readiness, sleep debt, the Sleep Regularity
 *          Index and the spread of bed and wake times (x-energy/docs/NOTES.md, "SL1").
 *
 * - Readiness is ours: sleep against need, sleeping heart rate against its normal, and
 *   the week's debt, weighted 45/35/20 (provisional, Jon's to tune); form from X Streak
 *   joins in SL3. Parts with no data drop out and the rest are reweighted.
 * - The Sleep Regularity Index: Phillips et al. 2017, the chance of the same state
 *   (asleep or awake) 24 hours apart, on their scale from -100 to 100: 100 for the
 *   same times every day, 0 for random.
 * Pure, integer, no heap.
 ******************************************************************************
 */

#ifndef XENERGY_MORNING_HPP
#define XENERGY_MORNING_HPP

#include <cstddef>
#include <cstdint>

#include "Minute.hpp"

namespace XEnergy
{

enum class Driver : uint8_t { None = 0, NoNight, ShortNight, HeartUp, SleepDebt };

struct ReadinessInput {
    bool     night          = false;   ///< a main sleep was found
    uint16_t asleepMin      = 0;
    uint16_t needMin        = 480;     ///< the wearer's need (8 hours by default, Jon 5 December 2026)
    uint16_t lowest30X10    = 0;       ///< tonight's lowest 30 minutes of heart rate
    uint16_t baselineX10    = 0;       ///< its normal (Baselines::sleepingHrX10), 0 unknown
    int32_t  debt7Min       = 0;       ///< the last 7 nights' debt (sleepDebt)
};

struct Readiness {
    bool    valid     = false;
    uint8_t score     = 0;
    uint8_t sleepPart = 0;
    uint8_t heartPart = 0;   ///< 0 also when unknown (see heartKnown)
    uint8_t debtPart  = 0;
    bool    heartKnown = false;
    Driver  driver    = Driver::None;
};

struct ReadinessWeights {
    uint8_t sleep = 45;
    uint8_t heart = 35;
    uint8_t debt  = 20;
    uint8_t heartPerBpm = 10;    ///< points off for each bpm over the normal
    uint8_t debtPerPoint = 6;    ///< minutes of debt that cost a point
    uint8_t driverBelow = 80;    ///< a part below this can be named the driver
};

Readiness readiness(const ReadinessInput& in, const ReadinessWeights& w = ReadinessWeights{});

/// Sleep debt over the nights given (minutes asleep each), against @p needMin: what is short,
/// less what is over, never below 0.
int32_t sleepDebt(const uint16_t* asleepMin, size_t nights, uint16_t needMin);

/// Minute states for the regularity index.
enum State : uint8_t { kAwake = 0, kAsleep = 1, kStateUnknown = 2 };

/// A minute's state from its label: asleep or napping is asleep; off the wrist or no data is
/// unknown; everything else, awake in the night included, is awake.
inline uint8_t stateOf(Label l)
{
    switch (l) {
        case Label::Asleep:
        case Label::Nap:
            return kAsleep;
        case Label::Unknown:
        case Label::OffWrist:
            return kStateUnknown;
        default:
            return kAwake;
    }
}

/// The Sleep Regularity Index over @p days whole local days of minute states (1440 a day,
/// starting at midnight): -100 to 100, or INT16_MIN with fewer than 720 known pairs.
int16_t sleepRegularityIndex(const uint8_t* states, size_t days);

/// The same, two days at a time (the app reads its ring a day at a time): the pairs of each
/// minute of @p dayA with the same minute of the next day, @p dayB.
struct SriSum {
    uint32_t pairs = 0;
    uint32_t same  = 0;
};
void sriAddDays(const uint8_t* dayA, const uint8_t* dayB, SriSum& sum);
/// -100 to 100, or INT16_MIN with fewer than 720 pairs.
int16_t sriValue(const SriSum& sum);

/// A day counts towards regularity only with 80 % of its minutes known: otherwise a day with
/// its night missing compares mostly awake minutes and looks perfectly regular. Sets the whole
/// day unknown and returns false when it falls short.
constexpr uint16_t kKnownDayMinutes = 1152;
bool maskSparseDay(uint8_t* states);

/// The spread (standard deviation, in minutes) of clock times of day, taken around noon so
/// that 23:50 and 00:10 are 20 minutes apart. 0 with fewer than 2.
uint16_t clockSpreadMin(const uint16_t* minuteOfDay, size_t n);

/// Their mean clock time, taken the same way (23:50 and 00:10 average to 00:00); kNone16 with
/// none.
uint16_t clockMeanMin(const uint16_t* minuteOfDay, size_t n);

} // namespace XEnergy

#endif // XENERGY_MORNING_HPP
