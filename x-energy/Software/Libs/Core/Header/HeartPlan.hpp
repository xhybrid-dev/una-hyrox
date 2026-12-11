/**
 ******************************************************************************
 * @file    HeartPlan.hpp
 * @brief   Battery saver (Jon, 5 December 2026): when the heart-rate sensor runs.
 *
 * Off (the default), heart rate runs every second, day and night. On, it runs
 * one minute in five, but only by day (10:00 to 20:00 local), and stays on every
 * second while the arm is still, so naps and rest keep their readings:
 * - five still minutes in a row hold it on;
 * - three moving minutes in a row let it go back to one in five.
 * At night it always runs: sleep needs it. Effort's zone carries over the minutes
 * in between (Tracker, TrackerParams::zoneCarry). What it saves is unmeasured
 * until Gate SL2 (SL0 left movement's and heart rate's shares open).
 *
 * Pure, header-only, no heap.
 ******************************************************************************
 */

#ifndef XENERGY_HEART_PLAN_HPP
#define XENERGY_HEART_PLAN_HPP

#include <cstdint>

#include "Minute.hpp"

namespace XEnergy
{

struct HeartPlanParams {
    uint16_t dayFrom = 10 * 60;   ///< local minute of day the saving starts
    uint16_t dayTo   = 20 * 60;   ///< and ends
    uint8_t  every   = 5;         ///< one minute in this many
    uint8_t  holdStill = 5;       ///< still minutes in a row that hold it on
    uint8_t  releaseMoving = 3;   ///< moving minutes in a row that let it go
};

class HeartPlan
{
public:
    explicit HeartPlan(const HeartPlanParams& p = HeartPlanParams{}) : mP(p) {}

    /// After each minute: what it was. A minute with no movement data changes nothing.
    void observe(const Minute& m)
    {
        if (!m.hasMotion()) {
            return;
        }
        if (isStill(m)) {
            mStill = mStill < 255 ? static_cast<uint8_t>(mStill + 1) : mStill;
            mMoving = 0;
        } else {
            mMoving = mMoving < 255 ? static_cast<uint8_t>(mMoving + 1) : mMoving;
            mStill = 0;
        }
        if (mStill >= mP.holdStill) {
            mHold = true;
        }
        if (mMoving >= mP.releaseMoving) {
            mHold = false;
        }
    }

    /// Heart rate on for the minute starting at local @p minuteOfDay?
    bool heartOn(bool saver, uint16_t minuteOfDay) const
    {
        if (!saver || minuteOfDay < mP.dayFrom || minuteOfDay >= mP.dayTo || mHold) {
            return true;
        }
        const uint8_t every = mP.every > 0 ? mP.every : 1;
        return minuteOfDay % every == 0;
    }

    bool holding() const { return mHold; }

private:
    HeartPlanParams mP;
    uint8_t mStill  = 0;
    uint8_t mMoving = 0;
    bool    mHold   = false;
};

} // namespace XEnergy

#endif // XENERGY_HEART_PLAN_HPP
