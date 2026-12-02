/**
 ******************************************************************************
 * @file    LightLog.hpp
 * @brief   What the probe did about each wrist raise today: lights sent, and each
 *          reason for not sending one. Counts start again each local day; the time
 *          of the last light or control sample does not (a debounce across midnight
 *          is harmless).
 ******************************************************************************
 */

#ifndef HYBRID_CLOCK_LIGHT_LOG_HPP
#define HYBRID_CLOCK_LIGHT_LOG_HPP

// Forked from the Clock Probe's header of the same name (x-clock/Tools/Probe, 2 December 2026): the probe is
// frozen, so this copy is the face's own and is not drift-checked.

#include <cstdint>

#include "LightPolicy.hpp"

namespace HybridClock
{

class LightLog
{
public:
    /// One wrist raise was decided as @p d.
    void count(LightDecision d)
    {
        const uint8_t k = static_cast<uint8_t>(d);
        if (k < kLightDecisionCount) {
            ++mToday[k];
        }
    }

    /// A light was sent, or a control sample began, at @p nowMs: the debounce counts from here.
    void markLight(uint32_t nowMs)
    {
        mLast = nowMs;
        mHave = true;
    }

    void countControl() { ++mControlToday; }

    /// Milliseconds since the last light or control sample; kNever if none yet.
    uint32_t sinceLastMs(uint32_t nowMs) const { return mHave ? static_cast<uint32_t>(nowMs - mLast) : kNever; }

    uint32_t sent() const { return mToday[static_cast<uint8_t>(LightDecision::Send)]; }
    uint32_t of(LightDecision d) const
    {
        const uint8_t k = static_cast<uint8_t>(d);
        return k < kLightDecisionCount ? mToday[k] : 0;
    }
    /// Every raise decided today, whatever the outcome.
    uint32_t decided() const
    {
        uint32_t n = 0;
        for (uint8_t k = 0; k < kLightDecisionCount; ++k) {
            n += mToday[k];
        }
        return n;
    }
    /// Raises that were skipped for any reason.
    uint32_t skipped() const { return decided() - sent(); }
    uint32_t controls() const { return mControlToday; }

    void newDay()
    {
        for (uint8_t k = 0; k < kLightDecisionCount; ++k) {
            mToday[k] = 0;
        }
        mControlToday = 0;
    }

private:
    uint32_t mToday[kLightDecisionCount] = {};
    uint32_t mControlToday = 0;
    uint32_t mLast = 0;
    bool     mHave = false;
};

} // namespace HybridClock

#endif // HYBRID_CLOCK_LIGHT_LOG_HPP
