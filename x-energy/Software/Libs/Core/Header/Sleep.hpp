/**
 ******************************************************************************
 * @file    Sleep.hpp
 * @brief   Worn or not, still and inactive minutes, the main sleep window and
 *          the night's numbers (x-energy/docs/NOTES.md, "SL1").
 *
 * Every function works on the caller's span of minutes (in time order, gaps
 * allowed) and the caller's arrays of the same length: no heap, O(n).
 *
 * Sources and our own choices:
 * - still: no 5-second step over 5 degrees (van Hees et al. 2015);
 * - inactive: in a run of 5 or more still minutes (van Hees 2015, "5 minutes or more");
 * - off the wrist: 10 or more minutes with the arm angle changing under 0.2 degrees, or
 *   charging: ours, from the probe week (NOTES "Off the wrist");
 * - the window: 30-minute stretches at least 80 % still, merged across gaps of an hour or
 *   less, touching the small hours (00:00-06:00), not far above resting heart rate, the
 *   longest kept: ours, tuned on Jon's probe nights. HDCZA (van Hees 2018) is the published
 *   method of this kind; its exact parameters could not be fetched from here.
 ******************************************************************************
 */

#ifndef XENERGY_SLEEP_HPP
#define XENERGY_SLEEP_HPP

#include <cstddef>
#include <cstdint>

#include "Minute.hpp"

namespace XEnergy
{

enum Wear : uint8_t {
    kWearOff     = 0,
    kWearOn      = 1,
    kWearUnknown = 2,   ///< no movement data
};

struct SleepParams {
    uint16_t frozenChangeX10 = 2;    ///< under 0.2 degrees in a minute: frozen
    uint16_t frozenRun       = 10;   ///< frozen minutes in a row that mean off the wrist
    uint16_t inactiveRun     = 5;    ///< still minutes in a row that make them inactive
    uint16_t window          = 30;   ///< minutes in a candidate stretch
    uint16_t windowNeed      = 24;   ///< of which still (80 %)
    uint16_t mergeGap        = 60;   ///< minutes between blocks that still join them
    uint8_t  hrGuardAbove    = 15;   ///< a block's HR may sit at most this far above daytime resting
    uint16_t coreFrom        = 0;    ///< the main sleep must touch this stretch of the clock
    uint16_t coreTo          = 360;  ///< (local minutes: 00:00 to 06:00)
    uint8_t  hrFloor         = 40;   ///< the watch's heart rate seems not to go below this (SL0)
    uint16_t wakingRun       = 3;    ///< non-inactive minutes in a row that count as a waking
};

/// worn[i] for each minute: kWearOff, kWearOn or kWearUnknown.
void markWear(const Minute* m, size_t n, uint8_t* worn, const SleepParams& p = SleepParams{});

/// inactive[i]: 1 when minute i is still, worn and in a run of p.inactiveRun or more such
/// minutes in a row.
void markInactive(const Minute* m, size_t n, const uint8_t* worn, uint8_t* inactive,
                  const SleepParams& p = SleepParams{});

struct SleepWindow {
    bool   found = false;
    size_t first = 0;   ///< the first inactive minute of the night
    size_t last  = 0;   ///< the last inactive minute (inclusive)
};

/// What the resident app needs to know before it calls a night final (Tracker): only the last
/// block can still grow, and only into later minutes.
struct WindowInfo {
    bool     anyBlock      = false;
    uint32_t lastEndUtc    = 0;       ///< the end of the last joined block's last minute
    bool     lastMayMatter = false;   ///< it touches the small hours, so it is, or could become, the night
};

/// The main sleep in the span: the longest qualifying block. @p dayRestingHr is the
/// daytime resting baseline (0 if not known yet: no heart-rate guard). @p info, if given,
/// describes the last block.
SleepWindow findMainSleep(const Minute* m, size_t n, const uint8_t* worn, const uint8_t* inactive,
                          uint8_t dayRestingHr, const SleepParams& p = SleepParams{}, WindowInfo* info = nullptr);

struct NightReport {
    bool     found          = false;
    uint32_t startUtc       = 0;    ///< asleep from (the first inactive minute)
    uint32_t endUtc         = 0;    ///< awake at (the end of the last inactive minute)
    int32_t  startDay       = 0;
    uint16_t startMinute    = 0;    ///< local minute of day
    int32_t  endDay         = 0;
    uint16_t endMinute      = 0;
    uint16_t windowMin      = 0;    ///< minutes from start to end, by the clock
    uint16_t asleepMin      = 0;
    uint16_t wasoMin        = 0;    ///< awake in the night (worn, not inactive)
    uint16_t offWristMin    = 0;
    uint16_t missingMin     = 0;    ///< minutes with no record
    uint8_t  awakenings     = 0;
    uint16_t restlessMin    = 0;    ///< minutes inside with a step over 5 degrees
    uint8_t  efficiencyPct  = 0;    ///< asleep / (asleep + awake)
    uint16_t sleepHrX10     = 0;    ///< mean good heart rate asleep; 0 none
    uint16_t lowest30X10    = 0;    ///< the lowest 30 minutes of it; 0 none
    uint16_t floorMin       = 0;    ///< asleep minutes whose lowest reading sat on the floor
    int16_t  tempX10        = kNoTemp;
};

NightReport reportNight(const Minute* m, size_t n, const uint8_t* worn, const uint8_t* inactive,
                        const SleepWindow& w, const SleepParams& p = SleepParams{});

/// Labels: OffWrist, Unknown or Awake for every minute from @p worn, then Asleep and
/// AwakeInNight inside the window.
void labelBase(size_t n, const uint8_t* worn, Label* labels);
void labelNight(const Minute* m, size_t n, const uint8_t* worn, const uint8_t* inactive, const SleepWindow& w,
                Label* labels);

} // namespace XEnergy

#endif // XENERGY_SLEEP_HPP
