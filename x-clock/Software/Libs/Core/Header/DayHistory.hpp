/**
 ******************************************************************************
 * @file    DayHistory.hpp
 * @brief   The watch's own all-day movement, a day at a time, for the rim's inner hairline.
 *
 * The daily sensors give only today's figure (Energy NOTES), so the face keeps its own fortnight.
 * Active minutes are the measure (a walking day is not a sofa day); the hairline fills at an hour.
 *
 * Midnight is the trap, seen in Jon's days.csv: steps go to 0 at midnight, but **active minutes keep
 * yesterday's value until their first change** (hour 0 of Saturday: 0 steps, 128 active minutes, then 0
 * an hour later). So the first reading of a new day that still equals yesterday's final one is not
 * today's, and is left out until the figure changes. A real day that ends on the same figure as the
 * day before has, for a while, no hairline: harmless.
 *
 * Saved as text, "day,active" a line (history.txt), so a restart does not lose the fortnight.
 ******************************************************************************
 */

#ifndef HYBRID_CLOCK_DAY_HISTORY_HPP
#define HYBRID_CLOCK_DAY_HISTORY_HPP

#include <cstddef>
#include <cstdint>

namespace HybridClock
{

class DayHistory
{
public:
    static constexpr uint8_t kDays       = 14;
    static constexpr uint8_t kFullActive = 60;   ///< minutes that fill the hairline

    void clear();

    /// The watch's figures for @p today (local day number): steps and active minutes, -1 for "no reading".
    void onSensors(int32_t today, int32_t steps, int32_t activeMin);

    /// Active minutes recorded for @p day, 0 if unknown.
    uint8_t activeOn(int32_t day) const;

    /// 0..100: the hairline's length for @p day.
    uint8_t moveFill(int32_t day) const;

    uint8_t count() const { return mCount; }

    /// "day,active" lines. Returns the length written (0 if @p cap is too small for even one).
    size_t toText(char* out, size_t cap) const;
    /// False (and the history cleared) if the text is not lines of "day,active" with the days ascending.
    bool fromText(const char* text, size_t len);

private:
    struct Rec {
        int32_t day    = 0;
        uint8_t active = 0;
    };
    Rec* ensure(int32_t day);

    Rec     mRec[kDays];
    uint8_t mCount = 0;
    int16_t mStale = -1;   ///< yesterday's final active minutes, while today's first reading has not yet changed
};

} // namespace HybridClock

#endif // HYBRID_CLOCK_DAY_HISTORY_HPP
