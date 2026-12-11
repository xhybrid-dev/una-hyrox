/**
 ******************************************************************************
 * @file    GlanceView.hpp
 * @brief   What X Energy's glance has to say, from the family's file and the
 *          watch's clock: pure, host-tested (GlanceTest; NOTES "SL3").
 *
 * X Energy writes ../SharedData/HybridX/energy_now.json (hybridx-link
 * EnergyNow.hpp) and keeps it fresh while it runs. The glance reads it on each
 * look and picks one of:
 *   Morning   this morning's readiness, until noon: "Slept 5h59, ready 63";
 *   Learning  the first three nights: "Learning: night 1 of 3";
 *   Now       the state, and Energy on waking: "Resting, woke on 81";
 *   Stale     a file older than 45 minutes from today: Energy then, "At 14:05";
 *   NotRunning  older than that, or from another day: "Open X Energy";
 *   NoFile    nothing to read (X Energy has never run): "Open X Energy" too;
 *   ClockUnset  the watch has no date.
 * A file that fails any check reads as NoFile, never a crash. No heap.
 ******************************************************************************
 */

#ifndef XENERGY_GLANCE_VIEW_HPP
#define XENERGY_GLANCE_VIEW_HPP

#include <cstddef>
#include <cstdint>

#include "EnergyNow.hpp"

namespace EnergyGlance
{

enum class State : uint8_t { NoFile, ClockUnset, NotRunning, Stale, Learning, Morning, Now };

/// The local clock the glance looks at the file with.
struct Clock {
    uint32_t utc    = 0;   ///< 0: the watch's clock has no date
    int32_t  day    = 0;   ///< local day, days since 1970-01-01
    uint16_t minute = 0;   ///< local minute of the day
};

struct View {
    State    state       = State::NoFile;
    uint8_t  energy      = 0;      ///< whole points (every state with a file)
    uint8_t  energyState = 0;      ///< HybridXLink::EnergyState
    bool     charging    = false;
    uint8_t  learnNights = 0;
    uint16_t atMinute    = 0;      ///< Stale: the file's local minute
    // Morning
    uint16_t asleepMin   = 0;
    uint8_t  readiness   = 0;
    // Now: Energy on waking this morning, if there was a night
    bool     hasWake     = false;
    uint8_t  wakeEnergy  = 0;
};

/// Readiness shows until noon, as X Energy's Home does.
inline constexpr uint16_t kMorningToMin = 12 * 60;

/// The shared file's path, from the glance's own folder, and the most it reads.
inline constexpr const char* kSharedFile   = HybridXLink::kEnergyNowPath;
inline constexpr size_t      kMaxFileBytes = HybridXLink::kEnergyNowMaxBytes;

/// The view for @p now from the file (null: no file).
void makeView(const HybridXLink::EnergyNow* file, const Clock& now, View& out);
/// As makeView, from the file's text; text that does not read is "no file".
void makeView(const char* text, size_t len, const Clock& now, View& out);

}  // namespace EnergyGlance

#endif  // XENERGY_GLANCE_VIEW_HPP
