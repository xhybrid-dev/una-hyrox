/**
 ******************************************************************************
 * @file    EnergyNow.hpp
 * @brief   X Energy's figures for the family: Energy now, this morning's
 *          readiness and last night, which X Energy leaves for its glance, for
 *          the X apps' FIT files and for Streak's Your numbers (X Energy NOTES
 *          "SL3").
 *
 * X Energy writes ../SharedData/HybridX/energy_now.json (its only writer) when a
 * figure it holds changes, and at least every 30 minutes while it runs, so a
 * reader can tell a fresh file from one left when it stopped. Integers only,
 * none negative:
 *   {"v":1,"utc":1796900400,"day":20797,"min":905,"e":683,"lab":5,"chg":0,"ln":3,
 *    "n":[20796,1369,441,359,810,1],"r":[20797,63,2,0]}
 *   utc  the UTC second the last minute started
 *   day, min  its local day (days since 1970-01-01) and minute of the day
 *   e    Energy then, tenths (0 to 1000)
 *   lab  that minute's state (EnergyState: X Energy's Label codes)
 *   chg  the watch was charging (0/1)
 *   ln   nights the normals are from (0 to 3; 3 learnt)
 * and, optional:
 *   need the wearer's sleep need, minutes (180 to 720; X Energy's setting, 6 to 10 hours), so a
 *        reader can set last night against it (Hybrid Clock F5, 21 December 2026). Older readers
 *        ignore it; a reader of an older file has no need

 *   n    last night: [evening's day, bed and wake (local minutes of the day),
 *        minutes asleep, Energy on waking (tenths), settled 0/1]
 *   r    readiness: [the morning's day, readiness 0 to 100, its driver
 *        (EnergyDriver), so far 0/1 (the night is not settled yet)]
 *
 * A reader takes the file as it stands only while it is fresh (energyFresh): a
 * file older than kEnergyNowMaxAgeSec, or from a clock that has moved backwards,
 * says nothing about now. Readiness counts only on its own morning.
 * Pure C++, no file I/O, no heap.
 ******************************************************************************
 */

#ifndef HYBRIDX_LINK_ENERGY_NOW_HPP
#define HYBRIDX_LINK_ENERGY_NOW_HPP

#include <cstddef>
#include <cstdint>

namespace HybridXLink
{

inline constexpr const char* kEnergyNowPath = "../SharedData/HybridX/energy_now.json";

/// The file is fresh for 45 minutes: X Energy rewrites it at least every 30 while it runs.
inline constexpr uint32_t kEnergyNowMaxAgeSec   = 45u * 60u;
/// X Energy writes it at least this often, with no change.
inline constexpr uint32_t kEnergyNowRefreshSec  = 30u * 60u;
/// A file up to this far in the future (a minute that has only just started) still reads as now.
inline constexpr uint32_t kEnergyNowAheadSec    = 2u * 60u;
inline constexpr size_t   kEnergyNowMaxBytes    = 192;
/// The sleep need's range in the file (X Energy's own setting is narrower: 360 to 600).
inline constexpr uint16_t kEnergyNeedMinMin     = 180;
inline constexpr uint16_t kEnergyNeedMinMax     = 720;

/// The minute's state: X Energy's XEnergy::Label codes (X Energy checks they agree).
enum class EnergyState : uint8_t {
    Unknown = 0, OffWrist, Asleep, AwakeInNight, Nap, Rest, RaisedRest, Awake,
};
inline constexpr uint8_t kEnergyStateCount = 8;

/// What pulled readiness down most: X Energy's XEnergy::Driver codes.
enum class EnergyDriver : uint8_t { None = 0, NoNight, ShortNight, HeartUp, SleepDebt };
inline constexpr uint8_t kEnergyDriverCount = 5;

struct EnergyNow {
    uint32_t utc       = 0;
    int32_t  day       = 0;
    uint16_t minute    = 0;
    uint16_t energyX10 = 0;
    uint8_t  state     = 0;       ///< EnergyState
    bool     charging  = false;
    uint8_t  learnNights = 0;
    uint16_t needMin   = 0;       ///< the sleep need, minutes; 0 = not in the file
    // Last night (optional).
    bool     hasNight     = false;
    int32_t  nightDay     = 0;    ///< the evening's date
    uint16_t bedMinute    = 0;
    uint16_t wakeMinute   = 0;
    uint16_t asleepMin    = 0;
    uint16_t wakeEnergyX10 = 0;
    bool     nightSettled = false;
    // Readiness (optional).
    bool     hasReadiness = false;
    int32_t  readinessDay = 0;    ///< the morning it is for
    uint8_t  readiness    = 0;
    uint8_t  driver       = 0;    ///< EnergyDriver
    bool     soFar        = false;
};

/// Write the file. Returns the length, or 0 (buf emptied) if a value is out of range or it did not fit.
size_t encodeEnergyNow(const EnergyNow& e, char* buf, size_t cap);
/// Read it. False (and @p out cleared) if it is not a version 1 file with every value in range.
/// A bad "n" or "r" is dropped on its own; the rest still reads.
bool decodeEnergyNow(const char* text, size_t len, EnergyNow& out);

/// The figures differ in anything but the clock (utc, day, minute): what makes X Energy write
/// before its refresh is due.
bool energyNowDiffers(const EnergyNow& a, const EnergyNow& b);

/// The file still speaks for @p nowUtc (see kEnergyNowMaxAgeSec). False with no clock (0).
bool energyFresh(const EnergyNow& e, uint32_t nowUtc);

/// Energy and readiness for an activity's FIT file (energy_start, energy_end, readiness) or a
/// family screen, as at @p nowUtc on local day @p today.
struct EnergyFigures {
    bool    hasEnergy    = false;
    uint8_t energy       = 0;     ///< whole points, 0 to 100
    uint8_t state        = 0;     ///< EnergyState
    bool    charging     = false;
    bool    hasReadiness = false;   ///< this morning's, on @p today
    uint8_t readiness    = 0;
    uint8_t driver       = 0;     ///< EnergyDriver
};
/// Nothing (both flags false) from a file that is not fresh.
EnergyFigures energyFigures(const EnergyNow& e, uint32_t nowUtc, int32_t today);

/// decodeEnergyNow, then energyFigures: nothing from a file that does not read or is not fresh.
EnergyFigures energyFiguresFromText(const char* text, size_t len, uint32_t nowUtc, int32_t today);

/// FIT's invalid value for a UInt8 field: no figure.
inline constexpr uint8_t kEnergyFieldNone = 0xFF;

/// An activity's three session developer fields (energy_start, energy_end, readiness; UInt8,
/// whole points; kEnergyFieldNone with no fresh file). The app reads the file at the first timer
/// start (energyAtStart) and again at save (energyAtEnd).
struct EnergySession {
    uint8_t energyStart = kEnergyFieldNone;
    uint8_t energyEnd   = kEnergyFieldNone;
    uint8_t readiness   = kEnergyFieldNone;
};
/// The first start: Energy then and this morning's readiness. Clears energyEnd.
void energyAtStart(const EnergyFigures& f, EnergySession& s);
/// The save: Energy now; readiness too if the start had none (it was settled since).
void energyAtEnd(const EnergyFigures& f, EnergySession& s);

/// Energy whole points from tenths, rounded.
inline uint8_t energyPoints(uint16_t x10)
{
    return static_cast<uint8_t>(x10 >= 1000 ? 100 : (x10 + 5u) / 10u);
}

/// Energy's five levels, by fifths (Jon, 11 December 2026): 0 Drained (under 20), 1 Low,
/// 2 Balanced, 3 Energised, 4 Fully charged (80 and over). X Energy's screens and glance and
/// Streak's Your numbers say Energy with these words, and colour it by the same levels.
/// Header-only: the GUIs link no library source.
inline constexpr uint8_t kEnergyLevelCount = 5;
inline constexpr uint8_t energyLevel(uint8_t points)
{
    return points >= 80 ? 4 : (points >= 60 ? 3 : (points >= 40 ? 2 : (points >= 20 ? 1 : 0)));
}
/// The level in a word ("Balanced").
inline const char* energyLevelWord(uint8_t points)
{
    static constexpr const char* kWords[kEnergyLevelCount] = {
        "Drained", "Low", "Balanced", "Energised", "Fully charged",
    };
    return kWords[energyLevel(points)];
}
/// Whether the level speaks for now: not while charging, off the wrist or with no data, when
/// Energy is not being measured (the state word says why instead).
inline constexpr bool energyLevelShown(uint8_t state, bool charging)
{
    return !charging && state != static_cast<uint8_t>(EnergyState::Unknown)
           && state != static_cast<uint8_t>(EnergyState::OffWrist) && state < kEnergyStateCount;
}

/// The state in a word, for a short line ("Resting"); never "stress".
const char* energyStateWord(uint8_t state, bool charging);
/// The driver in a few words ("Short night"); "" for none.
const char* energyDriverWord(uint8_t driver);

}  // namespace HybridXLink

#endif  // HYBRIDX_LINK_ENERGY_NOW_HPP
