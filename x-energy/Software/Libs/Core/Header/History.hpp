/**
 ******************************************************************************
 * @file    History.hpp
 * @brief   The last four weeks of nights and days, as the screens and trends
 *          need them, and the lines X Energy appends to nights.csv and days.csv.
 *
 * The briefs keep what Last night, Today and Trends show; the CSV files keep
 * everything, as readable text for Jon (and the next tests). Pure, integer
 * formatting (no %f, no 64-bit), no heap.
 ******************************************************************************
 */

#ifndef XENERGY_HISTORY_HPP
#define XENERGY_HISTORY_HPP

#include <cstddef>
#include <cstdint>

#include "Tracker.hpp"

namespace XEnergy
{

enum BriefFlag : uint8_t {
    kBriefFound      = 1u << 0,   ///< a night: a main sleep was found; a day: a known minute
    kBriefReadiness  = 1u << 1,
    kBriefHeartKnown = 1u << 2,
    kBriefMotion     = 1u << 3,
};

struct NightBrief {
    int32_t  day              = 0;   ///< the evening's date
    uint16_t startMinute      = 0;
    uint16_t endMinute        = 0;
    uint16_t asleepMin        = 0;
    uint16_t wasoMin          = 0;
    uint16_t sleepHrX10       = 0;
    uint16_t lowest30X10      = 0;
    uint16_t baselineSleepX10 = 0;
    uint16_t floorMin         = 0;
    int16_t  tempX10          = kNoTemp;
    int16_t  debt7            = 0;
    uint8_t  awakenings       = 0;
    uint8_t  efficiencyPct    = 0;
    uint8_t  readiness        = 0;
    uint8_t  driver           = 0;   ///< Driver
    uint8_t  energyBed        = 0;
    uint8_t  energyWake       = 0;
    uint8_t  flags            = 0;   ///< BriefFlag

    bool found() const { return (flags & kBriefFound) != 0; }
};

struct DayBrief {
    int32_t  day        = 0;
    uint16_t restingX10 = 0;
    uint16_t napMin     = 0;
    uint16_t restMin    = 0;
    uint16_t raisedMin  = 0;
    uint8_t  energyMin  = 0;
    uint8_t  energyMax  = 0;
    uint8_t  energyEnd  = 0;
    uint8_t  naps       = 0;
    uint8_t  flags      = 0;   ///< kBriefFound: a known minute

    bool any() const { return (flags & kBriefFound) != 0; }
};

NightBrief briefOf(const NightRecord& r);
DayBrief   briefOf(const DayRecord& r);

class History
{
public:
    static constexpr size_t kKeep = 28;

    void clear();
    void add(const NightBrief& b);
    void add(const DayBrief& b);

    size_t nights() const { return mNightN; }
    size_t days() const { return mDayN; }
    /// 0 is the newest.
    const NightBrief& night(size_t back) const;
    const DayBrief&   day(size_t back) const;

    /// Nights found among the newest @p last: their minutes asleep, oldest first. Returns how many.
    size_t asleepMinutes(size_t last, uint16_t* out, size_t cap) const;

private:
    NightBrief mNights[kKeep];
    DayBrief   mDays[kKeep];
    size_t     mNightN = 0, mNightHead = 0;   ///< head: where the next goes
    size_t     mDayN = 0, mDayHead = 0;
};

/// The files' first lines.
extern const char* const kNightsCsvHeader;
extern const char* const kDaysCsvHeader;

/// One line (with its newline) for nights.csv and days.csv; returns the length, 0 if @p cap is
/// too small.
size_t nightCsvLine(const NightRecord& r, char* out, size_t cap);
size_t dayCsvLine(const DayRecord& r, char* out, size_t cap);

/// "2026-11-24".
size_t formatDate(int32_t day, char* out, size_t cap);

} // namespace XEnergy

#endif // XENERGY_HISTORY_HPP
