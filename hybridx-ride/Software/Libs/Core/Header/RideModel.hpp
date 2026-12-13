/**
 ******************************************************************************
 * @file    RideModel.hpp
 * @brief   A ride as a run of laps, with heart-rate zones and calories as
 *          the SDK's Workout example keeps them, and (outdoors) distance,
 *          climb and top speed from GPS. Pure C++, header-only, no heap, with
 *          the clock passed in. (HybridX Workout's model, plus the motion.)
 *
 * Time. The clock is the kernel's wrapping 32-bit millisecond count: every
 * difference is an unsigned subtraction. "Active" time excludes pauses;
 * "elapsed" is wall time from the start to now (or to the stop). The model
 * only moves when it is called, so callers pass the same clock to every call.
 * A reading older than the last one (a caller that read the clock, then let
 * something else call in with a later reading) adds nothing: on its own the
 * unsigned difference would wrap to about 49.7 days (Jon's ride, 12 December
 * 2026: an auto-resume did it, and every time showed 99:59:59). A real step
 * forward is never half the clock's range (24.8 days), so a difference that
 * large is a step back.
 *
 * Samples arrive about once a second (addSample): heart rate in bpm (0: none),
 * and outdoors the motion since the last sample (Motion: distance, climb and
 * the current speed, from the GPS sensors; none indoors). Active time goes to
 * the zone of the latest sample (HrZones.hpp), so a second's time counts in the
 * zone known when it began. Calories are worked out from the time in each zone
 * and the weight, per lap and for the session. Motion counts only while
 * running, so a pause adds no distance.
 *
 * Units. Distance and climb are centimetres, speed is millimetres a second:
 * integers, so nothing here needs a float, and they are FIT's own scales.
 *
 * Auto lap (the example's "time alert"): with RideConfig::autoLapMs set, a
 * sample that finds the lap's active time at or past it ends the lap there.
 * Outdoors, RideConfig::autoLapDistCm (the Cycling example's distance alert:
 * 1 to 25 km) does the same on the lap's distance; the lap that ends keeps the
 * sample that took it past, so the next starts at the following one.
 *
 * Plans (indoor intervals, RidePlan.hpp, run by PlanRunner): each lap carries
 * its step (kind and round), and a timed step ends its lap with lapTimed().
 *
 * Bounds. At most kMaxLaps laps; the next lap is refused (LapResult::Full)
 * and nothing changes. Sums are 32 or 64 bit and counters saturate.
 *
 * Size. The laps make the model about 4.4 KB: keep one in static storage, not
 * on a stack.
 ******************************************************************************
 */

#ifndef RIDE_RIDE_MODEL_HPP
#define RIDE_RIDE_MODEL_HPP

#include <cstdint>

#include "HrZones.hpp"

namespace Ride {

constexpr uint8_t kMaxLaps = 64;

enum class RunState : uint8_t { Idle = 0, Running, Paused, Stopped };
enum class LapResult : uint8_t { Ok = 0, NotRunning, Full };

/// The Workout example's auto-lap choices, in minutes (0: off).
constexpr uint8_t kAutoLapCount = 7;
constexpr uint8_t kAutoLapMinutes[kAutoLapCount] = {0, 1, 5, 10, 15, 20, 30};
/// The Cycling example's distance alerts, km (0: off); outdoors only.
constexpr uint8_t kAutoLapKmCount = 7;
constexpr uint8_t kAutoLapKm[kAutoLapKmCount] = {0, 1, 5, 10, 15, 20, 25};

struct RideConfig {
    HrZones  zones;
    uint32_t weightG = kDefaultWeightG;
    uint32_t autoLapMs = 0;           ///< 0: off
    uint32_t autoLapDistCm = 0;       ///< 0: off; outdoors only
    bool     outdoor = false;         ///< GPS ride (true) or indoor, heart rate only (false)
};

/// What the GPS sensors saw since the last sample. All zero indoors.
struct Motion {
    uint32_t distCm = 0;              ///< Distance since the last sample
    uint32_t ascentCm = 0;            ///< Climbed since the last sample
    uint32_t descentCm = 0;           ///< Descended since the last sample
    uint32_t speedMmS = 0;            ///< Speed now (0 when still, or not known)
};

/// One lap.
struct LapStats {
    uint32_t activeMs = 0;
    uint32_t pausedMs = 0;            ///< Wall time spent paused inside this lap
    uint32_t hrSum = 0;
    uint32_t hrCount = 0;
    uint16_t hrMax = 0;
    bool     autoEnded = false;       ///< Ended by time or distance (the auto lap, a timed step), not the button
    bool     byDistance = false;      ///< Ended by the distance auto lap
    uint8_t  kind = 0;                ///< StepKind (RidePlan.hpp); 0 Work for a free ride
    uint8_t  round = 0;               ///< The plan's round, from 1; 0 for a free ride
    uint32_t zoneMs[kZoneCount] = {}; ///< Active time in each zone (0: below zone 1 or no HR)
    uint32_t distCm = 0;
    uint32_t ascentCm = 0;
    uint32_t descentCm = 0;
    uint32_t maxSpeedMmS = 0;

    /// Mean speed over the active time, mm/s; 0 with none.
    uint32_t avgSpeedMmS() const
    {
        return activeMs == 0 ? 0u
                             : static_cast<uint32_t>((static_cast<uint64_t>(distCm) * 10000u) / activeMs);
    }

    /// Mean heart rate, rounded; 0 with no samples.
    uint16_t hrAvg() const
    {
        return hrCount == 0 ? 0 : static_cast<uint16_t>((hrSum + hrCount / 2) / hrCount);
    }
};

/// The whole ride at a glance, for the summary screen.
struct SessionSummary {
    uint8_t  laps = 0;
    uint16_t hrAvg = 0;               ///< Over every sample in the session
    uint16_t hrMax = 0;
    uint32_t zoneMs[kZoneCount] = {};
    uint32_t kcalX10 = 0;             ///< Calories, tenths of a kcal
    uint32_t restingKcalX10 = 0;      ///< The resting part of kcalX10
    uint32_t distCm = 0;
    uint32_t ascentCm = 0;
    uint32_t descentCm = 0;
    uint32_t maxSpeedMmS = 0;
    uint32_t avgSpeedMmS = 0;         ///< Over the active time
};

class RideModel {
public:
    RideModel() = default;

    /// Begin a ride at @p nowMs: running, in lap 1.
    void start(uint32_t nowMs, const RideConfig &config)
    {
        // Field by field, not `*this = RideModel()`: that would build a
        // second copy (about 3.6 KB of laps) on the service's small stack.
        mCfg      = config;
        mState    = RunState::Running;
        mStartMs  = nowMs;
        mLastMs   = nowMs;
        mStopMs   = 0;
        mPausedAt = 0;
        mActiveMs = 0;
        mZone     = 0;
        mHrSum    = 0;
        mHrCount  = 0;
        mHrMax    = 0;
        mDistCm   = 0;
        mAscentCm = 0;
        mDescentCm = 0;
        mMaxSpeed = 0;
        mLapCount = 1;
        mLaps[0]  = LapStats();
    }

    /// End this lap and begin the next. Refused when not running, or at kMaxLaps.
    LapResult lap(uint32_t nowMs)
    {
        return endLap(nowMs, false);
    }

    /// End this lap by time (a timed step of a plan) and begin the next.
    LapResult lapTimed(uint32_t nowMs)
    {
        return endLap(nowMs, true);
    }

    /// Mark the current lap as ended by time (a timed plan's last step).
    void markLapTimed()
    {
        if (mLapCount > 0) {
            mLaps[mLapCount - 1].autoEnded = true;
        }
    }

    /// Label the current lap with the plan step it records (@p station is unused on a bike).
    void setLapInfo(uint8_t kind, uint8_t round, uint8_t station = 0)
    {
        (void)station;
        if (mLapCount == 0) {
            return;
        }
        mLaps[mLapCount - 1].kind  = kind;
        mLaps[mLapCount - 1].round = round;
    }

    bool pause(uint32_t nowMs)
    {
        if (mState != RunState::Running) {
            return false;
        }
        advance(nowMs);
        mState    = RunState::Paused;
        mPausedAt = nowMs;
        return true;
    }

    bool resume(uint32_t nowMs)
    {
        if (mState != RunState::Paused) {
            return false;
        }
        LapStats &cur = mLaps[mLapCount - 1];
        cur.pausedMs  = sat(cur.pausedMs, since(nowMs, mPausedAt));
        if (!before(nowMs, mLastMs)) {
            mLastMs = nowMs;   // else the last reading stays the latest
        }
        mState  = RunState::Running;
        return true;
    }

    bool stop(uint32_t nowMs)
    {
        if (mState != RunState::Running && mState != RunState::Paused) {
            return false;
        }
        if (mState == RunState::Running) {
            advance(nowMs);
        } else {
            LapStats &cur = mLaps[mLapCount - 1];     // stopped while paused
            cur.pausedMs  = sat(cur.pausedMs, since(nowMs, mPausedAt));
        }
        mState  = RunState::Stopped;
        mStopMs = nowMs;
        return true;
    }

    /**
     * @brief   A sample at @p nowMs: @p hr bpm (0 none) and the @p motion since the
     *          last one. Counts only while running.
     * @return  true when it ended the lap by the auto lap.
     */
    bool addSample(uint32_t nowMs, uint16_t hr, const Motion &motion = Motion())
    {
        if (mState != RunState::Running) {
            return false;
        }
        advance(nowMs);   // the time since the last call, in the zone known then
        mZone = mCfg.zones.zoneOf(hr);

        LapStats &cur = mLaps[mLapCount - 1];
        if (hr != 0) {
            cur.hrSum = sat(cur.hrSum, hr);
            cur.hrCount = sat(cur.hrCount, 1u);
            if (hr > cur.hrMax) {
                cur.hrMax = hr;
            }
            mHrSum = sat(mHrSum, hr);
            mHrCount = sat(mHrCount, 1u);
            if (hr > mHrMax) {
                mHrMax = hr;
            }
        }
        if (mCfg.outdoor) {
            cur.distCm    = sat(cur.distCm, motion.distCm);
            cur.ascentCm  = sat(cur.ascentCm, motion.ascentCm);
            cur.descentCm = sat(cur.descentCm, motion.descentCm);
            mDistCm       = sat(mDistCm, motion.distCm);
            mAscentCm     = sat(mAscentCm, motion.ascentCm);
            mDescentCm    = sat(mDescentCm, motion.descentCm);
            if (motion.speedMmS > cur.maxSpeedMmS) {
                cur.maxSpeedMmS = motion.speedMmS;
            }
            if (motion.speedMmS > mMaxSpeed) {
                mMaxSpeed = motion.speedMmS;
            }
        }
        if (mCfg.autoLapMs > 0 && cur.activeMs >= mCfg.autoLapMs) {
            return endLap(nowMs, true) == LapResult::Ok;
        }
        if (mCfg.outdoor && mCfg.autoLapDistCm > 0 && cur.distCm >= mCfg.autoLapDistCm) {
            if (endLap(nowMs, true) != LapResult::Ok) {
                return false;   // full: the lap goes on
            }
            mLaps[mLapCount - 2].byDistance = true;
            return true;
        }
        return false;
    }

    RunState state() const { return mState; }
    const RideConfig &config() const { return mCfg; }
    /// The zone active time is going to now.
    uint8_t zone() const { return mZone; }

    uint8_t lapCount() const { return mLapCount; }
    /// Lap @p i, from 0; the last one is the current lap. Out of range gives the last.
    const LapStats &lapAt(uint8_t i) const
    {
        return mLaps[i < mLapCount ? i : (mLapCount > 0 ? mLapCount - 1 : 0)];
    }
    const LapStats &current() const { return lapAt(static_cast<uint8_t>(mLapCount > 0 ? mLapCount - 1 : 0)); }

    /// Active time of the ride, pauses excluded.
    uint32_t activeMs(uint32_t nowMs) const
    {
        return sat(mActiveMs, pending(nowMs));
    }
    /// Active time in the current lap.
    uint32_t lapActiveMs(uint32_t nowMs) const
    {
        return mLapCount == 0 ? 0 : sat(current().activeMs, pending(nowMs));
    }
    /// Wall time since the start (to the stop, once stopped).
    uint32_t elapsedMs(uint32_t nowMs) const
    {
        switch (mState) {
        case RunState::Idle:    return 0;
        case RunState::Stopped: return since(mStopMs, mStartMs);
        default:                return since(nowMs, mStartMs);
        }
    }

    /// Distance so far, centimetres (0 indoors).
    uint32_t distCm() const { return mDistCm; }
    uint32_t ascentCm() const { return mAscentCm; }
    uint32_t descentCm() const { return mDescentCm; }

    /// Calories of lap @p i so far, tenths of a kcal.
    uint32_t lapKcalX10(uint8_t i) const { return caloriesX10(lapAt(i).zoneMs, mCfg.weightG); }
    uint32_t lapRestingKcalX10(uint8_t i) const
    {
        return restingCaloriesX10(lapAt(i).activeMs, mCfg.weightG);
    }

    SessionSummary summary() const
    {
        SessionSummary s;
        s.laps = mLapCount;
        uint32_t active = 0;
        for (uint8_t i = 0; i < mLapCount; ++i) {
            const LapStats &l = mLaps[i];
            for (uint8_t z = 0; z < kZoneCount; ++z) {
                s.zoneMs[z] = sat(s.zoneMs[z], l.zoneMs[z]);
            }
            active = sat(active, l.activeMs);
        }
        s.hrMax          = mHrMax;
        s.hrAvg          = mHrCount == 0 ? 0 : static_cast<uint16_t>((mHrSum + mHrCount / 2) / mHrCount);
        s.kcalX10        = caloriesX10(s.zoneMs, mCfg.weightG);
        s.restingKcalX10 = restingCaloriesX10(active, mCfg.weightG);
        s.distCm         = mDistCm;
        s.ascentCm       = mAscentCm;
        s.descentCm      = mDescentCm;
        s.maxSpeedMmS    = mMaxSpeed;
        s.avgSpeedMmS    = active == 0 ? 0u
                                       : static_cast<uint32_t>((static_cast<uint64_t>(mDistCm) * 10000u) / active);
        return s;
    }

private:
    static uint32_t sat(uint32_t a, uint32_t b)
    {
        return a > UINT32_MAX - b ? UINT32_MAX : a + b;
    }

    /// Whether @p a is earlier than @p b on the wrapping clock (the Time note above).
    static bool before(uint32_t a, uint32_t b)
    {
        return a - b > 0x7FFFFFFFu;
    }

    /// The time from @p then to @p now; 0 when @p now is the earlier.
    static uint32_t since(uint32_t now, uint32_t then)
    {
        return before(now, then) ? 0u : now - then;
    }

    /// Active time since the last call, while running.
    uint32_t pending(uint32_t nowMs) const
    {
        return mState == RunState::Running ? since(nowMs, mLastMs) : 0u;
    }

    /// Bring the active clocks up to @p nowMs (running only).
    void advance(uint32_t nowMs)
    {
        if (mState != RunState::Running || before(nowMs, mLastMs)) {
            return;   // an older reading: nothing to add, and the last stays the latest
        }
        const uint32_t dt = nowMs - mLastMs;
        mActiveMs = sat(mActiveMs, dt);
        LapStats &cur = mLaps[mLapCount - 1];
        cur.activeMs = sat(cur.activeMs, dt);
        cur.zoneMs[mZone < kZoneCount ? mZone : 0] = sat(cur.zoneMs[mZone < kZoneCount ? mZone : 0], dt);
        mLastMs = nowMs;
    }

    LapResult endLap(uint32_t nowMs, bool autoEnded)
    {
        if (mState != RunState::Running) {
            return LapResult::NotRunning;
        }
        if (mLapCount >= kMaxLaps) {
            return LapResult::Full;
        }
        advance(nowMs);
        mLaps[mLapCount - 1].autoEnded = autoEnded;
        mLaps[mLapCount++] = LapStats();
        return LapResult::Ok;
    }

    RideConfig    mCfg;
    RunState      mState = RunState::Idle;
    uint32_t      mStartMs = 0;
    uint32_t      mLastMs = 0;
    uint32_t      mStopMs = 0;
    uint32_t      mPausedAt = 0;
    uint32_t      mActiveMs = 0;
    uint8_t       mZone = 0;

    uint32_t      mHrSum = 0;
    uint32_t      mHrCount = 0;
    uint16_t      mHrMax = 0;

    uint32_t      mDistCm = 0;
    uint32_t      mAscentCm = 0;
    uint32_t      mDescentCm = 0;
    uint32_t      mMaxSpeed = 0;

    uint8_t       mLapCount = 0;
    LapStats      mLaps[kMaxLaps];
};

} // namespace Ride

#endif // RIDE_RIDE_MODEL_HPP
