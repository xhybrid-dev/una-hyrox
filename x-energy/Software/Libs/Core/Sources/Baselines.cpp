/**
 ******************************************************************************
 * @file    Baselines.cpp
 * @brief   Your normal (see the header).
 ******************************************************************************
 */

#include "Baselines.hpp"

#include "Minute.hpp"

namespace XEnergy
{

void Baselines::push(uint16_t* ring, uint8_t& count, uint8_t& head, uint16_t v)
{
    ring[head] = v;
    head = static_cast<uint8_t>((head + 1) % kDays);
    if (count < kDays) {
        ++count;
    }
}

uint16_t Baselines::median(const uint16_t* ring, uint8_t count)
{
    if (count < kMinDays) {
        return 0;
    }
    uint16_t v[kDays];
    for (uint8_t i = 0; i < count; ++i) {
        v[i] = ring[i];
    }
    // Insertion sort: at most 14 values.
    for (uint8_t i = 1; i < count; ++i) {
        const uint16_t x = v[i];
        int j = i - 1;
        while (j >= 0 && v[j] > x) {
            v[j + 1] = v[j];
            --j;
        }
        v[j + 1] = x;
    }
    return count % 2 ? v[count / 2] : static_cast<uint16_t>((v[count / 2 - 1] + v[count / 2] + 1u) / 2u);
}

void Baselines::addNight(uint16_t lowest30X10, uint16_t asleepMin, int16_t tempX10)
{
    if (lowest30X10 > 0) {
        push(mSleepHr, mSleepN, mSleepH, lowest30X10);
    }
    if (asleepMin > 0) {
        push(mAsleep, mAsleepN, mAsleepH, asleepMin);
    }
    if (tempX10 != kNoTemp && tempX10 > -1000 && tempX10 < 1000) {
        push(mTemp, mTempN, mTempH, static_cast<uint16_t>(tempX10 + 1000));
    }
}

void Baselines::addDay(uint16_t restingX10)
{
    if (restingX10 > 0) {
        push(mRest, mRestN, mRestH, restingX10);
    }
}

uint8_t Baselines::sleepingHr() const
{
    const uint16_t v = sleepingHrX10();
    return static_cast<uint8_t>((v + 5u) / 10u);
}

uint8_t Baselines::restingHr() const
{
    const uint16_t v = restingHrX10();
    return static_cast<uint8_t>((v + 5u) / 10u);
}

int16_t Baselines::nightTempX10() const
{
    const uint16_t v = median(mTemp, mTempN);
    return v == 0 ? kNoTemp : static_cast<int16_t>(static_cast<int32_t>(v) - 1000);
}

namespace
{
void saveSeries(ByteWriter& w, const uint16_t* ring, uint8_t count, uint8_t head)
{
    w.u8(count);
    w.u8(head);
    for (uint8_t i = 0; i < Baselines::kDays; ++i) {
        w.u16(ring[i]);
    }
}

bool loadSeries(ByteReader& r, uint16_t* ring, uint8_t& count, uint8_t& head)
{
    count = r.u8();
    head = r.u8();
    for (uint8_t i = 0; i < Baselines::kDays; ++i) {
        ring[i] = r.u16();
    }
    return r.ok() && count <= Baselines::kDays && head < Baselines::kDays;
}
} // namespace

void Baselines::save(ByteWriter& w) const
{
    saveSeries(w, mSleepHr, mSleepN, mSleepH);
    saveSeries(w, mAsleep, mAsleepN, mAsleepH);
    saveSeries(w, mTemp, mTempN, mTempH);
    saveSeries(w, mRest, mRestN, mRestH);
}

bool Baselines::load(ByteReader& r)
{
    const bool ok = loadSeries(r, mSleepHr, mSleepN, mSleepH) && loadSeries(r, mAsleep, mAsleepN, mAsleepH) &&
                    loadSeries(r, mTemp, mTempN, mTempH) && loadSeries(r, mRest, mRestN, mRestH);
    if (!ok) {
        *this = Baselines{};
    }
    return ok;
}

} // namespace XEnergy
