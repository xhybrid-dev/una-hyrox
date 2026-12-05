/**
 ******************************************************************************
 * @file    Baselines.hpp
 * @brief   Your normal: the medians of the last 14 nights' lowest sleeping
 *          heart rate, temperature and time asleep, and of the last 14 days'
 *          resting heart rate. None until 3 values exist (x-energy/docs/NOTES.md, "SL1").
 *
 * Pure, fixed-size. Values are tenths (bpm x10, degrees x10) or minutes.
 ******************************************************************************
 */

#ifndef XENERGY_BASELINES_HPP
#define XENERGY_BASELINES_HPP

#include <cstdint>

#include "Bytes.hpp"

namespace XEnergy
{

class Baselines
{
public:
    static constexpr uint8_t kDays = 14;
    static constexpr uint8_t kMinDays = 3;

    /// A night's values; 0 (or kNoTemp for temperature) leaves that series alone.
    void addNight(uint16_t lowest30X10, uint16_t asleepMin, int16_t tempX10);
    /// A day's resting heart rate (tenths); 0 leaves it alone.
    void addDay(uint16_t restingX10);

    /// Whole bpm, 0 if not known yet.
    uint8_t sleepingHr() const;
    uint8_t restingHr() const;
    uint16_t sleepingHrX10() const { return median(mSleepHr, mSleepN); }
    uint16_t restingHrX10() const { return median(mRest, mRestN); }
    uint16_t asleepMin() const { return median(mAsleep, mAsleepN); }
    /// Tenths of a degree; INT16_MIN if not known.
    int16_t nightTempX10() const;

    uint8_t nights() const { return mSleepN; }

    /// For X Energy's state file (StateCodec): every series as it stands.
    void save(ByteWriter& w) const;
    /// False (and the baselines empty) if what is read cannot be ours.
    bool load(ByteReader& r);

private:
    static void push(uint16_t* ring, uint8_t& count, uint8_t& head, uint16_t v);
    static uint16_t median(const uint16_t* ring, uint8_t count);

    uint16_t mSleepHr[kDays] {};
    uint16_t mAsleep[kDays] {};
    uint16_t mTemp[kDays] {};    ///< stored + 1000 to stay positive
    uint16_t mRest[kDays] {};
    uint8_t  mSleepN = 0, mSleepH = 0;
    uint8_t  mAsleepN = 0, mAsleepH = 0;
    uint8_t  mTempN = 0, mTempH = 0;
    uint8_t  mRestN = 0, mRestH = 0;
};

} // namespace XEnergy

#endif // XENERGY_BASELINES_HPP
