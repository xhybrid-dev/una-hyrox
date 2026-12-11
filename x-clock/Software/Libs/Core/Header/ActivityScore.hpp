/**
 ******************************************************************************
 * @file    ActivityScore.hpp
 * @brief   The activity-level rule Jon agreed (2 December 2026): how hard a day was, graded none,
 *          low or high for the rim.
 *
 * A session scores max(its heart-rate load, minutes x a floor), the floor 0 for runs, trail, rides
 * and the like, and 1.5 points a minute for X Workout's kinds (Strength, Workout, Hybrid), because
 * lifting's load is not in the heart rate: Jon's Saturday gym was 97 minutes at an average of 91 bpm,
 * a load of 58, and the legs and back said otherwise. A day is the sum of its sessions.
 *
 * The bars are fitness-relative so they rise as the wearer gets fitter: "high" is highX100/100 times
 * Streak's fitness figure and "low" lowX100/100 times (FaceConfig.hpp, adjustable). A new watch with no
 * fitness figure yet uses 20, so a first week still draws. Below "low" is "none": a day with no session
 * of any size shows only its hairline.
 *
 * Pure, integer only.
 ******************************************************************************
 */

#ifndef HYBRID_CLOCK_ACTIVITY_SCORE_HPP
#define HYBRID_CLOCK_ACTIVITY_SCORE_HPP

#include <cstddef>
#include <cstdint>

#include "ActivityLink.hpp"
#include "FaceConfig.hpp"
#include "FaceView.hpp"

namespace HybridClock
{

/// The fitness used when Streak has none (a new watch), hundredths.
inline constexpr uint32_t kFitnessFloorX100 = 2000;

/// A bar never draws shorter than this share of its segment, so a low day is seen.
inline constexpr uint8_t kMinFill = 12;

/// Does this kind of session count at the gym floor (the heart rate understates it)?
bool isGymSport(HybridXLink::Sport s);

/// One session's score, in training-load points.
uint32_t sessionScore(const HybridXLink::Entry& e, const FaceConfig& cfg);

/// The local day number (days since 1970-01-01) a session belongs to.
int32_t localDay(const HybridXLink::Entry& e);

/// The sum of the scores of the entries that fall on @p day.
uint32_t dayScore(const HybridXLink::Entry* entries, size_t count, int32_t day, const FaceConfig& cfg);

struct Thresholds {
    uint32_t low  = 0;   ///< a day at or above this is at least "low", in points
    uint32_t high = 0;   ///< at or above this is "high"
};

/// From Streak's fitness (hundredths; 0 = unknown).
Thresholds thresholds(uint32_t fitnessX100, const FaceConfig& cfg);

struct Grade {
    Level   level = Level::None;
    uint8_t fill  = 0;   ///< 0..100: the bar's share of its segment (score over "high"), at least kMinFill when graded
};

Grade gradeDay(uint32_t score, const Thresholds& t);

} // namespace HybridClock

#endif // HYBRID_CLOCK_ACTIVITY_SCORE_HPP
