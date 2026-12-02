/**
 * @file    TargetPace.hpp
 * @brief   A step's target pace for the FIT file's `target_pace` developer field.
 *
 * The UNA app makes a card of every developer field, and a field in every record a
 * line over time (X Sauna NOTES, "Gate SA3"). So each record of a session with pace
 * targets carries the step's target as whole seconds per km: the middle of the band,
 * the mean of its two edges' paces (NOTES "Target pace in the FIT file"). A step with
 * no pace target writes FIT's uint16 invalid value.
 *
 * Pure and header-only; integer maths only.
 */
#ifndef XTRAINING_TARGET_PACE_HPP
#define XTRAINING_TARGET_PACE_HPP

#include <cstdint>

#include "SDK/Workout/WorkoutProgram.hpp"

namespace XTraining {

/// FIT's uint16 invalid value: no target this second.
constexpr uint16_t kTargetPaceNone = 0xFFFFu;

/// The middle of a speed band (mm/s) as whole seconds per km, half up; kTargetPaceNone when
/// either edge is 0 or the pace would not fit below kTargetPaceNone.
inline uint16_t bandMiddleSecPerKm(uint32_t lowMmps, uint32_t highMmps)
{
    if (lowMmps == 0 || highMmps == 0) {
        return kTargetPaceNone;
    }
    // Each edge's pace in ms per km (1e9 / mm/s), then their mean in seconds, half up.
    const uint64_t slowMs = 1000000000ull / lowMmps;
    const uint64_t fastMs = 1000000000ull / highMmps;
    const uint64_t sec    = (slowMs + fastMs + 1000u) / 2000u;
    return sec < kTargetPaceNone ? static_cast<uint16_t>(sec) : kTargetPaceNone;
}

/// A step's target pace: the band's middle for a speed target, else kTargetPaceNone.
inline uint16_t targetPaceSecPerKm(const SDK::Workout::Step& step)
{
    if (step.target != SDK::Workout::Target::Speed) {
        return kTargetPaceNone;
    }
    return bandMiddleSecPerKm(step.speedLowMmps, step.speedHighMmps);
}

/// True when any runnable step has a speed target, so the file is worth the field.
inline bool programHasPaceTarget(const SDK::Workout::Program& program)
{
    for (uint16_t i = 0; i < program.stepCount && i < SDK::Workout::kMaxSteps; ++i) {
        if (targetPaceSecPerKm(program.steps[i]) != kTargetPaceNone) {
            return true;
        }
    }
    return false;
}

} // namespace XTraining

#endif // XTRAINING_TARGET_PACE_HPP
