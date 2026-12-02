/**
 ******************************************************************************
 * @file    CurrentBurst.hpp
 * @brief   The battery current for ten seconds after the probe asks for the
 *          light (kind "sent"), or after a raise on a light-off day (kind
 *          "control").
 *
 * An app cannot read the backlight's state on the watch, so whether the kernel
 * honoured the request is read from the battery gauge: a lit backlight draws 20
 * to 50 mA (the SDK's own figure, Docs/architecture-deep-dive.md) against about
 * 0.6 mA for a quiet face, which a gauge reporting once a second cannot miss. The
 * control kind says whether the kernel lights the screen on a raise by itself.
 *
 * The service samples BATTERY_METRICS once a second only inside this window (it
 * is subscribed once a minute the rest of the time), keeps up to ten samples and
 * writes one "burst" event. Pure: the caller passes the millisecond tick and the
 * current as milliamps x 100 (negative is discharge), like the minute rows.
 ******************************************************************************
 */

#ifndef CLOCK_PROBE_CURRENT_BURST_HPP
#define CLOCK_PROBE_CURRENT_BURST_HPP

#include <cstddef>
#include <cstdint>
#include <cstdio>

namespace ClockProbe
{

enum class BurstKind : uint8_t { Sent = 0, Control = 1 };

class CurrentBurst
{
public:
    static constexpr uint32_t kWindowMs    = 10000;
    static constexpr uint8_t  kMaxSamples  = 10;
    static constexpr uint8_t  kSentCap     = 30;   ///< bursts a day after a request
    static constexpr uint8_t  kControlCap  = 10;   ///< bursts a day with no request

    /// Is there no burst running, and is today's cap for @p kind not yet used?
    bool canBegin(BurstKind kind) const
    {
        if (mActive) {
            return false;
        }
        return kind == BurstKind::Sent ? mSentToday < kSentCap : mControlToday < kControlCap;
    }

    /// Start a window at @p nowMs. Does nothing, and returns false, if canBegin() is false.
    bool begin(uint32_t nowMs, BurstKind kind)
    {
        if (!canBegin(kind)) {
            return false;
        }
        mActive  = true;
        mKind    = kind;
        mStartMs = nowMs;
        mCount   = 0;
        mDropped = 0;
        if (kind == BurstKind::Sent) {
            ++mSentToday;
        } else {
            ++mControlToday;
        }
        return true;
    }

    bool active() const { return mActive; }

    /// A current reading, at @p nowMs. Kept if the window is running and there is room; counted as dropped if not.
    /// A reading from before the window opened (a stale one delivered late) is ignored.
    void add(uint32_t nowMs, int32_t maX100)
    {
        if (!mActive) {
            return;
        }
        const uint32_t at = static_cast<uint32_t>(nowMs - mStartMs);
        if (at > kWindowMs + 2000u) {
            return;   // far past the end: the window is closed by finished(), not by this
        }
        if (mCount >= kMaxSamples) {
            ++mDropped;
            return;
        }
        mAt[mCount] = at;
        mMa[mCount] = maX100;
        ++mCount;
    }

    /// Has the window run its ten seconds?
    bool finished(uint32_t nowMs) const
    {
        return mActive && static_cast<uint32_t>(nowMs - mStartMs) >= kWindowMs;
    }

    /// Milliseconds left in the window; 0 if there is none running or it has run out.
    uint32_t remainingMs(uint32_t nowMs) const
    {
        if (!mActive) {
            return 0;
        }
        const uint32_t at = static_cast<uint32_t>(nowMs - mStartMs);
        return at >= kWindowMs ? 0u : kWindowMs - at;
    }

    BurstKind kind() const { return mKind; }
    uint8_t   samples() const { return mCount; }
    uint8_t   dropped() const { return mDropped; }

    /// The most negative reading (the biggest discharge) in the window, as mA x 100; 0 with no samples.
    int32_t peakDischarge() const
    {
        int32_t peak = 0;
        for (uint8_t i = 0; i < mCount; ++i) {
            if (mMa[i] < peak) {
                peak = mMa[i];
            }
        }
        return peak;
    }

    /// The event's detail, integers only: "kind=sent n=8 dropped=0 peak=-4120 s=0/-55;1000/-4120;...", where each
    /// sample is "milliseconds after the start / mA x 100". Always ends in a NUL inside @p cap; returns its length.
    size_t format(char* out, size_t cap) const
    {
        if (out == nullptr || cap == 0) {
            return 0;
        }
        size_t n = 0;
        out[0] = '\0';
        // Both helpers stop at the buffer's end and keep the NUL.
        auto text = [&](const char* s) {
            while (*s != '\0' && n + 1 < cap) {
                out[n++] = *s++;
            }
            out[n] = '\0';
        };
        auto number = [&](long v) {
            char digits[16];
            const int w = std::snprintf(digits, sizeof(digits), "%ld", v);
            if (w > 0) {
                text(digits);
            }
        };
        text(mKind == BurstKind::Sent ? "kind=sent n=" : "kind=control n=");
        number(mCount);
        text(" dropped=");
        number(mDropped);
        text(" peak=");
        number(peakDischarge());
        text(" s=");
        for (uint8_t i = 0; i < mCount; ++i) {
            if (i != 0) {
                text(";");
            }
            number(static_cast<long>(mAt[i]));
            text("/");
            number(static_cast<long>(mMa[i]));
        }
        return n;
    }

    /// The window is over and written: no burst is running.
    void end() { mActive = false; }

    /// A new local day: the caps start again.
    void newDay()
    {
        mSentToday    = 0;
        mControlToday = 0;
    }

    uint8_t sentToday() const { return mSentToday; }
    uint8_t controlToday() const { return mControlToday; }

private:
    bool      mActive       = false;
    BurstKind mKind         = BurstKind::Sent;
    uint32_t  mStartMs      = 0;
    uint8_t   mCount        = 0;
    uint8_t   mDropped      = 0;
    uint8_t   mSentToday    = 0;
    uint8_t   mControlToday = 0;
    uint32_t  mAt[kMaxSamples] = {};
    int32_t   mMa[kMaxSamples] = {};
};

} // namespace ClockProbe

#endif // CLOCK_PROBE_CURRENT_BURST_HPP
