/**
 ******************************************************************************
 * @file    Tracker.hpp
 * @brief   X Energy live: the SL1 rules run a minute at a time, as the resident
 *          app runs them, with the same answers as the batch replay
 *          (x-energy/docs/NOTES.md, "SL2").
 *
 * The minutes not yet final sit in an open span, from the frontier F to now, in
 * the caller's buffers (TrackerStorage). Each new minute re-runs the rules over
 * the span: wear, inactive, the open night's window (provisional), the settled
 * windows still in the span, each local day's naps and rest, and Energy from its
 * value at F. So the screens always show the core's own answer for the data so far.
 *
 * F moves only to a cut nothing can straddle: the minute before it is not
 * consecutive with it, or the three before it are neither still nor frozen. Then
 * no frozen run, inactive run or spell (which allows two moving minutes inside)
 * crosses it, and every minute behind it has its final label. F never passes
 * 18:00 while that evening's night is open, and trails now by ten minutes.
 *
 * Night d (18:00 d to 14:00 d+1) is settled at 14:00 d+1, or earlier once it is
 * 06:40 and the window's last block ended 100 minutes ago (or cannot be the night):
 * a later block could neither join it (an hour's gap, plus a 30-minute stretch,
 * plus a frozen run's ten minutes) nor touch the small hours. Day d is settled
 * with it, in the replay's order: the night with the resting baseline through day
 * d-1; the day's spells with the sleeping baseline through night d-1; then both
 * into the baselines; then Energy again, as day d+1 rests on day d's rate.
 *
 * If the span fills (the watch left still for a day), its oldest minutes are
 * settled as they stand and the sink is told. Pure, no heap.
 ******************************************************************************
 */

#ifndef XENERGY_TRACKER_HPP
#define XENERGY_TRACKER_HPP

#include <cstddef>
#include <cstdint>

#include "Baselines.hpp"
#include "Day.hpp"
#include "Energy.hpp"
#include "Minute.hpp"
#include "Morning.hpp"
#include "Sleep.hpp"

namespace XEnergy
{

constexpr size_t kDaySpells  = 32;   ///< a day's naps, rest and raised heart rate (the replay's cap)
constexpr size_t kSpanSpells = 96;   ///< in the open span (at most three local days)

/// A spell as a day keeps it once its minutes are gone.
struct DaySpell {
    uint32_t  startUtc    = 0;
    uint16_t  startMinute = 0;   ///< local minute of day
    uint16_t  minutes     = 0;
    SpellKind kind        = SpellKind::Rest;
    uint8_t   hr          = 0;
};

struct NightRecord {
    int32_t     day              = 0;   ///< the evening's date
    NightReport report;
    Readiness   readiness;
    uint16_t    baselineSleepX10 = 0;   ///< the sleeping normal it was judged against
    uint8_t     restingUsed      = 0;   ///< the daytime resting normal (its heart-rate guard)
    int32_t     debt7            = 0;   ///< minutes, over the last seven nights found
    uint8_t     energyBed        = 0;
    uint8_t     energyWake       = 0;
    bool        motion           = false;   ///< movement data in the small hours at all
    bool        provisional      = false;   ///< "So far": not settled yet
};

struct DayRecord {
    int32_t  day        = 0;
    uint16_t restingX10 = 0;
    bool     any        = false;   ///< a minute with a known label
    uint8_t  energyMin  = 0;
    uint8_t  energyMax  = 0;
    uint8_t  energyEnd  = 0;
    uint16_t napMin     = 0;
    uint16_t restMin    = 0;
    uint16_t raisedMin  = 0;
    uint8_t  spellCount = 0;
    DaySpell spells[kDaySpells];
    bool     provisional = false;
};

/// What the tracker reports as minutes, nights and days become final.
class TrackerSink
{
public:
    virtual ~TrackerSink() = default;
    /// In order of time, each minute once: its final label and Energy (thousandths).
    virtual void minuteSettled(const Minute& m, Label label, int32_t energy) = 0;
    virtual void nightSettled(const NightRecord& r) = 0;
    /// Straight after its night.
    virtual void daySettled(const DayRecord& r) = 0;
    /// The span was full: minutes from @p fromUtc to @p toUtc were settled as they stood.
    virtual void forced(uint32_t fromUtc, uint32_t toUtc) = 0;
};

/// The caller's span: a day of minutes and their working arrays (24 bytes a minute).
struct TrackerSpan {
    Minute*  minutes  = nullptr;
    uint8_t* worn     = nullptr;
    uint8_t* inactive = nullptr;
    Label*   labels   = nullptr;
    uint8_t* energy   = nullptr;   ///< whole points after each minute
    size_t   capacity = 0;
};

template <size_t N>
struct TrackerStorage {
    Minute  minutes[N];
    uint8_t worn[N];
    uint8_t inactive[N];
    Label   labels[N];
    uint8_t energy[N];

    TrackerSpan span() { return TrackerSpan{minutes, worn, inactive, labels, energy, N}; }
};

struct TrackerParams {
    uint16_t trail          = 10;    ///< F stays this many minutes behind now
    uint16_t minAdvance     = 30;    ///< and moves only this far at a time (fewer rewrites)
    uint16_t earliestSettle = 400;   ///< 06:40: coreTo + window + frozenRun
    uint16_t settleAfter    = 100;   ///< minutes after the last block: mergeGap + window + frozenRun
    uint16_t nightFrom      = 18 * 60;
    uint16_t nightTo        = 14 * 60;   ///< the next day's
    uint16_t forceChunk     = 60;    ///< minutes settled at once when the span is full
    uint8_t  zoneCarry      = 4;     ///< minutes a zone carries over Battery saver's gaps
    bool     earlySettle    = true;  ///< off: every night waits for 14:00 (a test)
};

/// The window of a settled night, kept while its minutes may still be in the span.
struct SettledWindow {
    int32_t  day      = INT32_MIN;
    bool     found    = false;
    uint32_t startUtc = 0;   ///< the first inactive minute
    uint32_t endUtc   = 0;   ///< the end of the last
};

/// The baselines a day was judged with: those before its night and itself were added.
struct DayBase {
    int32_t  day          = INT32_MIN;
    uint8_t  sleepHr      = 0;   ///< whole bpm, nights through day-1
    uint8_t  restHr       = 0;   ///< whole bpm, days through day-1 (also Energy's)
    uint16_t sleepX10     = 0;
    uint8_t  spellsBefore = 0;   ///< its spells already behind F (the day's cap is shared)
};

struct EnergyPin {
    int32_t  day    = INT32_MIN;
    uint16_t minute = 0;
    int32_t  value  = 0;
};

/// Everything the tracker needs to carry on after a restart, beside the span's minutes
/// (which the app reloads from its ring). StateCodec writes it.
struct TrackerState {
    static constexpr size_t kBases   = 4;
    static constexpr size_t kWindows = 2;
    static constexpr size_t kDebt    = 7;

    bool      started     = false;
    int32_t   openDay     = 0;     ///< the night (and day) not settled yet
    uint32_t  frontierUtc = 0;     ///< minutes before this are final
    uint32_t  lastUtc     = 0;     ///< the last minute added
    int32_t   lastDay     = 0;     ///< its local day
    bool      haveBefore  = false; ///< a minute was settled before F
    int32_t   energyF     = 50000; ///< Energy at F, thousandths
    uint8_t   carryZone   = 0;
    uint8_t   carryLeft   = 0;
    Baselines base;
    DayBase   bases[kBases];
    SettledWindow windows[kWindows];
    uint16_t  asleep[kDebt] = {};  ///< the last nights found, minutes asleep (oldest first)
    uint8_t   asleepN     = 0;
    // The open day so far, behind F.
    RestingHistogram hist;
    DaySpell  spells[kDaySpells];
    uint8_t   spellCount  = 0;
    bool      dayAny      = false;
    uint8_t   dayMin      = 0;
    uint8_t   dayMax      = 0;
    uint8_t   dayEnd      = 0;
};

class Tracker
{
public:
    Tracker(const TrackerSpan& span, TrackerSink* sink, const EnergyConstants& c = EnergyConstants{},
            const TrackerParams& p = TrackerParams{}, const SleepParams& sp = SleepParams{},
            const DayParams& dp = DayParams{});

    /// Edwards' thresholds (bpm) from the watch's zones: five, rising.
    void setZones(const uint8_t th[5]);
    void setNeedMin(uint16_t needMin) { mNeedMin = needMin; }
    uint16_t needMin() const { return mNeedMin; }

    /// The next minute. False (and ignored) if it is not in a later UTC minute than the last one.
    bool add(const Minute& m);

    /// The end of the data (a test, or the app being removed): settles every night and day
    /// up to the last minute's, then every minute.
    void settleAll();

    /// Energy set to @p thousandths before the first minute of local @p day at or after
    /// @p minuteOfDay (the replay's 08:00 restart after a night with no movement). Up to 8.
    bool pinEnergy(int32_t day, uint16_t minuteOfDay, int32_t thousandths);

    // The span, for the screens.
    size_t        count() const { return mCount; }
    const Minute& minute(size_t i) const { return mSpan.minutes[i]; }
    Label         label(size_t i) const { return mSpan.labels[i]; }
    uint8_t       energyAt(size_t i) const { return mSpan.energy[i]; }
    uint8_t       wornAt(size_t i) const { return mSpan.worn[i]; }
    /// Energy now, whole points (at F if the span is empty).
    uint8_t energyNow() const;

    /// The open night as it stands (provisional), and the open day so far.
    void openNight(NightRecord& out) const;
    void openDay(DayRecord& out) const;
    /// A day so far: the open day (its settled part included), or a later one, whose minutes are
    /// all in the span (F never passes the open night's start). Provisional.
    void dayRecord(int32_t day, DayRecord& out) const;

    const TrackerState& state() const { return mS; }
    /// After a restart: the state as saved; then add the span's minutes again from the ring.
    void restore(const TrackerState& s);
    const Baselines& baselines() const { return mS.base; }

private:
    struct SpanSpell {
        uint16_t  first   = 0;
        uint16_t  last    = 0;
        uint16_t  minutes = 0;
        SpellKind kind    = SpellKind::Rest;
        uint8_t   hr      = 0;
        int32_t   day     = 0;
    };

    void   recompute();
    void   settle();
    bool   earlySettleOk() const;
    void   advance(size_t minAdvance, bool trailing);
    void   finalize(size_t k);
    bool   safeCut(size_t k) const;
    size_t nightStart() const;   ///< the first span index of the open night
    size_t lowerIndex(int32_t day, uint16_t minuteOfDay) const;
    void   forceRoom();

    DayBase  baseFor(int32_t day) const;
    DayBase* baseEntry(int32_t day);
    void     setBase(int32_t day);

    int32_t stepEnergy(EnergyModel& model, size_t i, uint8_t& carryZone, uint8_t& carryLeft, bool* pinsUsed) const;
    void    buildNight(NightRecord& out, const NightReport& report, bool motion) const;
    void    buildDay(int32_t day, DayRecord& out) const;
    uint8_t energyBefore(uint32_t utc) const;

    TrackerSpan     mSpan;
    TrackerSink*    mSink;
    EnergyConstants mC;
    TrackerParams   mP;
    SleepParams     mSp;
    DayParams       mDp;
    uint8_t         mZones[5] = {};
    bool            mZonesSet = false;
    uint16_t        mNeedMin = 480;

    TrackerState mS;
    size_t       mCount = 0;

    // From the last recompute.
    SleepWindow mOpenWindow;     ///< span indices
    NightReport mOpenReport;
    WindowInfo  mOpenInfo;
    bool        mOpenMotion = false;
    SpanSpell   mSpells[kSpanSpells];
    size_t      mSpellCount = 0;

    EnergyPin mPins[8];
    size_t    mPinCount = 0;

    mutable RestingHistogram mScratch;   ///< a day's rate at its settle
    Spell     mTmp[kDaySpells];          ///< one day's spells as found
};

} // namespace XEnergy

#endif // XENERGY_TRACKER_HPP
