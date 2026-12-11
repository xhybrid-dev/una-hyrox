/**
 ******************************************************************************
 * @file    Morning.cpp
 * @brief   Readiness, debt, regularity (see the header).
 ******************************************************************************
 */

#include "Morning.hpp"

#include <cmath>

namespace XEnergy
{

namespace
{
uint8_t clampPct(int32_t v)
{
    return static_cast<uint8_t>(v < 0 ? 0 : (v > 100 ? 100 : v));
}
} // namespace

Readiness readiness(const ReadinessInput& in, const ReadinessWeights& w)
{
    Readiness r;
    if (!in.night || in.needMin == 0) {
        r.driver = Driver::NoNight;
        return r;
    }
    r.valid = true;
    r.sleepPart = clampPct(static_cast<int32_t>(in.asleepMin) * 100 / in.needMin);
    r.heartKnown = in.lowest30X10 > 0 && in.baselineX10 > 0;
    if (r.heartKnown) {
        const int32_t overX10 = static_cast<int32_t>(in.lowest30X10) - static_cast<int32_t>(in.baselineX10);
        const int32_t off = overX10 > 0 ? (overX10 * w.heartPerBpm + 5) / 10 : 0;
        r.heartPart = clampPct(100 - off);
    }
    r.debtPart = clampPct(100 - (in.debt7Min > 0 ? in.debt7Min / (w.debtPerPoint ? w.debtPerPoint : 1) : 0));

    int32_t sum = static_cast<int32_t>(r.sleepPart) * w.sleep + static_cast<int32_t>(r.debtPart) * w.debt;
    int32_t weights = w.sleep + w.debt;
    if (r.heartKnown) {
        sum += static_cast<int32_t>(r.heartPart) * w.heart;
        weights += w.heart;
    }
    r.score = weights > 0 ? clampPct((sum + weights / 2) / weights) : 0;

    // The driver: the lowest part, if it is low enough to matter.
    uint8_t low = 101;
    if (r.sleepPart < w.driverBelow && r.sleepPart < low) {
        low = r.sleepPart;
        r.driver = Driver::ShortNight;
    }
    if (r.heartKnown && r.heartPart < w.driverBelow && r.heartPart < low) {
        low = r.heartPart;
        r.driver = Driver::HeartUp;
    }
    if (r.debtPart < w.driverBelow && r.debtPart < low) {
        r.driver = Driver::SleepDebt;
    }
    return r;
}

int32_t sleepDebt(const uint16_t* asleepMin, size_t nights, uint16_t needMin)
{
    if (asleepMin == nullptr) {
        return 0;
    }
    int32_t debt = 0;
    for (size_t i = 0; i < nights; ++i) {
        debt += static_cast<int32_t>(needMin) - static_cast<int32_t>(asleepMin[i]);
    }
    return debt > 0 ? debt : 0;
}

int16_t sleepRegularityIndex(const uint8_t* states, size_t days)
{
    if (states == nullptr || days < 2) {
        return INT16_MIN;
    }
    SriSum sum;
    for (size_t d = 0; d + 1 < days; ++d) {
        sriAddDays(states + d * 1440u, states + (d + 1) * 1440u, sum);
    }
    return sriValue(sum);
}

void sriAddDays(const uint8_t* dayA, const uint8_t* dayB, SriSum& sum)
{
    if (dayA == nullptr || dayB == nullptr) {
        return;
    }
    for (size_t i = 0; i < 1440u; ++i) {
        const uint8_t a = dayA[i];
        const uint8_t b = dayB[i];
        if (a == kStateUnknown || b == kStateUnknown) {
            continue;
        }
        ++sum.pairs;
        if (a == b) {
            ++sum.same;
        }
    }
}

int16_t sriValue(const SriSum& sum)
{
    if (sum.pairs < 720) {
        return INT16_MIN;
    }
    // Phillips 2017: SRI = -100 + 200 x (agreements / pairs).
    const int32_t sri = -100 + static_cast<int32_t>((200u * sum.same + sum.pairs / 2u) / sum.pairs);
    return static_cast<int16_t>(sri);
}

bool maskSparseDay(uint8_t* states)
{
    if (states == nullptr) {
        return false;
    }
    uint32_t known = 0;
    for (size_t k = 0; k < 1440u; ++k) {
        known += states[k] != kStateUnknown ? 1u : 0u;
    }
    if (known >= kKnownDayMinutes) {
        return true;
    }
    for (size_t k = 0; k < 1440u; ++k) {
        states[k] = kStateUnknown;
    }
    return false;
}

uint16_t clockSpreadMin(const uint16_t* minuteOfDay, size_t n)
{
    if (minuteOfDay == nullptr || n < 2) {
        return 0;
    }
    // Shift by 12 hours so the night's times are continuous across midnight.
    double sum = 0;
    for (size_t i = 0; i < n; ++i) {
        sum += static_cast<double>((minuteOfDay[i] + 720u) % 1440u);
    }
    const double mean = sum / static_cast<double>(n);
    double sq = 0;
    for (size_t i = 0; i < n; ++i) {
        const double d = static_cast<double>((minuteOfDay[i] + 720u) % 1440u) - mean;
        sq += d * d;
    }
    return static_cast<uint16_t>(std::sqrt(sq / static_cast<double>(n - 1)) + 0.5);
}

uint16_t clockMeanMin(const uint16_t* minuteOfDay, size_t n)
{
    if (minuteOfDay == nullptr || n == 0) {
        return kNone16;
    }
    uint32_t sum = 0;
    for (size_t i = 0; i < n; ++i) {
        sum += (minuteOfDay[i] % 1440u + 720u) % 1440u;
    }
    const uint32_t mean = (sum + static_cast<uint32_t>(n / 2)) / static_cast<uint32_t>(n);
    return static_cast<uint16_t>((mean + 720u) % 1440u);
}

} // namespace XEnergy
