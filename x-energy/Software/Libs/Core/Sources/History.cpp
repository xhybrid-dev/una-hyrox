/**
 ******************************************************************************
 * @file    History.cpp
 * @brief   Four weeks of nights and days, and their CSV lines (see the header).
 ******************************************************************************
 */

#include "History.hpp"

#include <cstdarg>
#include <cstdio>

#include "CivilDate.hpp"

namespace XEnergy
{

const char* const kNightsCsvHeader =
    "date,found,asleep,woke,asleep_min,waso_min,awakenings,efficiency_pct,sleep_hr_x10,lowest30_x10,"
    "floor_min,temp_x10,off_wrist_min,missing_min,energy_bed,energy_wake,readiness,driver,debt7_min,"
    "baseline_sleep_x10,resting_used,motion\n";

const char* const kDaysCsvHeader =
    "date,resting_x10,energy_min,energy_max,energy_end,nap_min,rest_min,raised_min,spells\n";

namespace
{

/// Appends to a fixed buffer; once anything does not fit, the whole line is refused.
class Line
{
public:
    Line(char* out, size_t cap) : mOut(out), mCap(out != nullptr ? cap : 0)
    {
        if (mCap > 0) {
            mOut[0] = '\0';
        }
    }

    void add(const char* fmt, ...)
    {
        if (!mOk || mCap == 0) {
            mOk = false;
            return;
        }
        va_list args;
        va_start(args, fmt);
        const int n = std::vsnprintf(mOut + mLen, mCap - mLen, fmt, args);
        va_end(args);
        if (n < 0 || static_cast<size_t>(n) >= mCap - mLen) {
            mOk = false;
            return;
        }
        mLen += static_cast<size_t>(n);
    }

    size_t done()
    {
        if (!mOk) {
            if (mCap > 0) {
                mOut[0] = '\0';
            }
            return 0;
        }
        return mLen;
    }

private:
    char*  mOut;
    size_t mCap;
    size_t mLen = 0;
    bool   mOk  = true;
};

void addDate(Line& l, int32_t day)
{
    const CivilDate c = civilFromDays(day);
    l.add("%04d-%02u-%02u", static_cast<int>(c.year), static_cast<unsigned>(c.month), static_cast<unsigned>(c.day));
}

void addStamp(Line& l, int32_t day, uint16_t minuteOfDay)
{
    addDate(l, day);
    l.add("T%02u:%02u", static_cast<unsigned>(minuteOfDay / 60u), static_cast<unsigned>(minuteOfDay % 60u));
}

const char* driverCode(Driver d)
{
    switch (d) {
        case Driver::None:       return "";
        case Driver::NoNight:    return "no_night";
        case Driver::ShortNight: return "short_night";
        case Driver::HeartUp:    return "heart_up";
        case Driver::SleepDebt:  return "sleep_debt";
    }
    return "";
}

const char* spellCode(SpellKind k)
{
    switch (k) {
        case SpellKind::Nap:        return "nap";
        case SpellKind::Rest:       return "rest";
        case SpellKind::RaisedRest: return "raised";
    }
    return "";
}

int16_t clamp16(int32_t v)
{
    return static_cast<int16_t>(v < -32767 ? -32767 : (v > 32767 ? 32767 : v));
}

} // namespace

size_t formatDate(int32_t day, char* out, size_t cap)
{
    Line l(out, cap);
    addDate(l, day);
    return l.done();
}

NightBrief briefOf(const NightRecord& r)
{
    NightBrief b;
    b.day = r.day;
    const NightReport& rp = r.report;
    if (rp.found) {
        b.flags |= kBriefFound;
        b.startMinute = rp.startMinute;
        b.endMinute = rp.endMinute;
        b.asleepMin = rp.asleepMin;
        b.wasoMin = rp.wasoMin;
        b.sleepHrX10 = rp.sleepHrX10;
        b.lowest30X10 = rp.lowest30X10;
        b.floorMin = rp.floorMin;
        b.tempX10 = rp.tempX10;
        b.awakenings = rp.awakenings;
        b.efficiencyPct = rp.efficiencyPct;
        b.energyBed = r.energyBed;
        b.energyWake = r.energyWake;
    }
    b.baselineSleepX10 = r.baselineSleepX10;
    b.debt7 = clamp16(r.debt7);
    if (r.readiness.valid) {
        b.flags |= kBriefReadiness;
        b.readiness = r.readiness.score;
    }
    if (r.readiness.heartKnown) {
        b.flags |= kBriefHeartKnown;
    }
    if (r.motion) {
        b.flags |= kBriefMotion;
    }
    b.driver = static_cast<uint8_t>(r.readiness.driver);
    return b;
}

DayBrief briefOf(const DayRecord& r)
{
    DayBrief b;
    b.day = r.day;
    b.restingX10 = r.restingX10;
    b.napMin = r.napMin;
    b.restMin = r.restMin;
    b.raisedMin = r.raisedMin;
    if (r.any) {
        b.flags |= kBriefFound;
        b.energyMin = r.energyMin;
        b.energyMax = r.energyMax;
        b.energyEnd = r.energyEnd;
    }
    for (uint8_t k = 0; k < r.spellCount; ++k) {
        if (r.spells[k].kind == SpellKind::Nap && b.naps < 255) {
            ++b.naps;
        }
    }
    return b;
}

void History::clear()
{
    mNightN = mNightHead = 0;
    mDayN = mDayHead = 0;
}

void History::add(const NightBrief& b)
{
    mNights[mNightHead] = b;
    mNightHead = (mNightHead + 1) % kKeep;
    if (mNightN < kKeep) {
        ++mNightN;
    }
}

void History::add(const DayBrief& b)
{
    mDays[mDayHead] = b;
    mDayHead = (mDayHead + 1) % kKeep;
    if (mDayN < kKeep) {
        ++mDayN;
    }
}

const NightBrief& History::night(size_t back) const
{
    static const NightBrief kNone;
    if (back >= mNightN) {
        return kNone;
    }
    return mNights[(mNightHead + kKeep - 1 - back) % kKeep];
}

const DayBrief& History::day(size_t back) const
{
    static const DayBrief kNone;
    if (back >= mDayN) {
        return kNone;
    }
    return mDays[(mDayHead + kKeep - 1 - back) % kKeep];
}

size_t History::asleepMinutes(size_t last, uint16_t* out, size_t cap) const
{
    if (out == nullptr) {
        return 0;
    }
    const size_t span = last < mNightN ? last : mNightN;
    size_t n = 0;
    for (size_t back = span; back-- > 0;) {
        const NightBrief& b = night(back);
        if (b.found() && n < cap) {
            out[n++] = b.asleepMin;
        }
    }
    return n;
}

size_t nightCsvLine(const NightRecord& r, char* out, size_t cap)
{
    Line l(out, cap);
    const NightReport& rp = r.report;
    addDate(l, r.day);
    l.add(",%u,", rp.found ? 1u : 0u);
    if (rp.found) {
        addStamp(l, rp.startDay, rp.startMinute);
        l.add(",");
        addStamp(l, rp.endDay, rp.endMinute);
        l.add(",%u,%u,%u,%u,%u,%u,%u,", static_cast<unsigned>(rp.asleepMin), static_cast<unsigned>(rp.wasoMin),
              static_cast<unsigned>(rp.awakenings), static_cast<unsigned>(rp.efficiencyPct),
              static_cast<unsigned>(rp.sleepHrX10), static_cast<unsigned>(rp.lowest30X10),
              static_cast<unsigned>(rp.floorMin));
        if (rp.tempX10 != kNoTemp) {
            l.add("%d", static_cast<int>(rp.tempX10));
        }
        l.add(",%u,%u,%u,%u,", static_cast<unsigned>(rp.offWristMin), static_cast<unsigned>(rp.missingMin),
              static_cast<unsigned>(r.energyBed), static_cast<unsigned>(r.energyWake));
    } else {
        l.add(",,,,,,,,,,,,,,");
    }
    if (r.readiness.valid) {
        l.add("%u", static_cast<unsigned>(r.readiness.score));
    }
    l.add(",%s,%d,%u,%u,%u\n", driverCode(r.readiness.driver), static_cast<int>(r.debt7),
          static_cast<unsigned>(r.baselineSleepX10), static_cast<unsigned>(r.restingUsed), r.motion ? 1u : 0u);
    return l.done();
}

size_t dayCsvLine(const DayRecord& r, char* out, size_t cap)
{
    Line l(out, cap);
    addDate(l, r.day);
    l.add(",%u,", static_cast<unsigned>(r.restingX10));
    if (r.any) {
        l.add("%u,%u,%u", static_cast<unsigned>(r.energyMin), static_cast<unsigned>(r.energyMax),
              static_cast<unsigned>(r.energyEnd));
    } else {
        l.add(",,");
    }
    l.add(",%u,%u,%u,", static_cast<unsigned>(r.napMin), static_cast<unsigned>(r.restMin),
          static_cast<unsigned>(r.raisedMin));
    for (uint8_t k = 0; k < r.spellCount; ++k) {
        const DaySpell& s = r.spells[k];
        l.add("%s%s@%02u:%02u/%u/%u", k > 0 ? ";" : "", spellCode(s.kind), static_cast<unsigned>(s.startMinute / 60u),
              static_cast<unsigned>(s.startMinute % 60u), static_cast<unsigned>(s.minutes),
              static_cast<unsigned>(s.hr));
    }
    l.add("\n");
    return l.done();
}

} // namespace XEnergy
