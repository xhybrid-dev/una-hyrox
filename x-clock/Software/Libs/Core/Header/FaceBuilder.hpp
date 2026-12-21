/**
 ******************************************************************************
 * @file    FaceBuilder.hpp
 * @brief   From what the service has read to the FaceView the GUI draws: grades the week, finds today's
 *          plan, form and VO2max, and lets the voice (FaceMood) speak. Pure: the service gathers the
 *          files and passes the decoded results, so every decision here is host-tested.
 ******************************************************************************
 */

#ifndef HYBRID_CLOCK_FACE_BUILDER_HPP
#define HYBRID_CLOCK_FACE_BUILDER_HPP

#include <cstddef>
#include <cstdint>

#include "ActivityLink.hpp"
#include "DayHistory.hpp"
#include "EnergyNow.hpp"
#include "FaceConfig.hpp"
#include "FaceMood.hpp"
#include "FaceView.hpp"
#include "GlanceView.hpp"
#include "LoadHistory.hpp"
#include "StreakNow.hpp"
#include "TodayFile.hpp"

namespace HybridClock
{

struct FaceInputs {
    ClockData clock;
    FaceConfig cfg;

    /// Every entry of every app's act_*.json (the six slots), in any order.
    const HybridXLink::Entry* entries = nullptr;
    size_t                    entryCount = 0;

    /// Streak's week as StreakProjector gives it, and its figures; the minimum minutes and scope decide
    /// which of today's sessions count (Streak's own rule).
    HybridXLink::StreakLine streak;
    bool                    hasFigures = false;
    Streak::LoadFigures     figures;
    uint8_t                 minMinutes = 0;
    uint8_t                 scope      = HybridXLink::kScopeAny;

    /// X Training's plan, or null.
    const XTraining::TodayData* plan = nullptr;

    /// X Run's VO2max, and how long ago its latest run ended (kNever when not known).
    bool                  vo2Ok = false;
    RunVo2::Glance::View  vo2;
    uint32_t              vo2AgeSec = kNever;

    const DayHistory* history = nullptr;   ///< required

    /// X Energy's energy_now.json, or null (F5). Used only while fresh at @c nowUtc (HybridXLink::energyFresh).
    const HybridXLink::EnergyNow* energy = nullptr;
    uint32_t                      nowUtc = 0;   ///< the watch's UTC, 0 if not set

    uint8_t battery  = 255;
    bool    charging = false;
};

FaceView buildFace(const FaceInputs& in);

/// F5: the minute of the day the morning row ends for a wake at @p wakeMinute: @p morningHour or three hours
/// after waking, whichever is later, and never after kMorningLastHour.
uint16_t morningEnd(uint16_t wakeMinute, uint8_t morningHour);

/// The "utc" of X Run's vo2max.json (its latest run's end), 0 if absent. A plain scan: the file is X Run's own.
bool vo2RunUtc(const char* text, size_t len, uint32_t& utc);

/// Seconds from @p thenUtc to @p nowUtc, or kNever when either is unknown or it is in the future.
uint32_t ageSeconds(uint32_t nowUtc, uint32_t thenUtc);

} // namespace HybridClock

#endif // HYBRID_CLOCK_FACE_BUILDER_HPP
