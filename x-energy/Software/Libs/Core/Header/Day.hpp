/**
 ******************************************************************************
 * @file    Day.hpp
 * @brief   The daytime: naps, rest and raised heart rate at rest, and the day's
 *          resting heart rate (x-energy/docs/NOTES.md, "SL1"). Our rules, from
 *          the probe week; the numbers are in DayParams.
 *
 * - a nap: 20 or more inactive minutes, worn, good heart rate at most 8 above the
 *   sleeping baseline;
 * - rest: 10 or more still minutes awake, heart rate at most 10 above the daytime
 *   resting baseline;
 * - raised heart rate at rest: the same, 15 or more above it. Never called stress: the
 *   watch cannot tell worry from coffee, heat or illness.
 ******************************************************************************
 */

#ifndef XENERGY_DAY_HPP
#define XENERGY_DAY_HPP

#include <cstddef>
#include <cstdint>

#include "Minute.hpp"

namespace XEnergy
{

struct DayParams {
    uint16_t spellMin        = 10;   ///< still minutes for a rest spell
    uint16_t napMin          = 20;   ///< inactive minutes for a nap
    uint8_t  napInactivePct  = 80;
    uint16_t gapAllow        = 2;    ///< moving minutes a spell may contain in a row
    uint8_t  napAboveSleep   = 8;
    uint8_t  restAbove       = 10;
    uint8_t  raisedAbove     = 15;
    uint8_t  hrCoveragePct   = 50;   ///< of the spell's minutes with a good reading
};

enum class SpellKind : uint8_t { Nap, Rest, RaisedRest };

struct Spell {
    SpellKind kind    = SpellKind::Rest;
    size_t    first   = 0;
    size_t    last    = 0;
    uint16_t  minutes = 0;   ///< by the clock
    uint8_t   hr      = 0;   ///< mean good heart rate
};

/// Spells in the span, outside minutes already labelled Asleep or AwakeInNight. Returns how
/// many went into @p out (at most @p cap). Baselines of 0 mean not known: no spell of that kind.
size_t findSpells(const Minute* m, size_t n, const uint8_t* worn, const uint8_t* inactive, const Label* labels,
                  uint8_t sleepingHr, uint8_t dayRestingHr, Spell* out, size_t cap,
                  const DayParams& p = DayParams{});

/// Writes the spells' labels (Nap, Rest, RaisedRest) over Awake minutes.
void labelSpells(const Spell* s, size_t count, const Label* in, Label* labels);

/// The day's resting heart rate: the 25th percentile of good heart rate over still, worn,
/// awake minutes (at least 30 of them), in tenths of a bpm; 0 if too few.
uint16_t dayRestingHrX10(const Minute* m, size_t n, const uint8_t* worn, const Label* labels);

/// The same, a minute at a time: the resident app adds each minute once it is settled, so the
/// day's rate needs none of its minutes kept (Tracker). 512 bytes.
class RestingHistogram
{
public:
    static constexpr uint32_t kMinMinutes = 30;

    void clear();
    /// Counts the minute if it is worn, still, has good heart rate and is labelled awake, rest
    /// or raised heart rate at rest.
    void add(const Minute& m, uint8_t worn, Label label);
    /// Tenths of a bpm; 0 with fewer than kMinMinutes.
    uint16_t valueX10() const;
    uint32_t total() const { return mTotal; }

    uint16_t bin(uint8_t bpm) const { return mHist[bpm]; }
    /// For a reload: sets one bin and keeps the total in step.
    void setBin(uint8_t bpm, uint16_t count);

private:
    uint16_t mHist[256] {};
    uint32_t mTotal = 0;
};

} // namespace XEnergy

#endif // XENERGY_DAY_HPP
