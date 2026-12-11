/**
 ******************************************************************************
 * @file    Sleep.cpp
 * @brief   Worn, inactive, the main sleep window and the night (see the header).
 ******************************************************************************
 */

#include "Sleep.hpp"

namespace XEnergy
{

namespace
{
constexpr size_t kMaxBlocks = 48;

struct Block {
    size_t a;
    size_t b;
};

/// Seconds from minute i's start to minute j's end.
uint32_t spanSec(const Minute* m, size_t i, size_t j)
{
    return m[j].utc + 60u - m[i].utc;
}
} // namespace

void markWear(const Minute* m, size_t n, uint8_t* worn, const SleepParams& p)
{
    if (m == nullptr || worn == nullptr) {
        return;
    }
    for (size_t i = 0; i < n; ++i) {
        if (m[i].charging()) {
            worn[i] = kWearOff;
        } else if (!m[i].hasMotion() || m[i].changeX10 == kNone16) {
            worn[i] = kWearUnknown;
        } else {
            worn[i] = kWearOn;
        }
    }
    // Frozen runs: the arm does not move at all, as no living wrist does for 10 minutes.
    size_t i = 0;
    while (i < n) {
        const bool frozen = m[i].hasMotion() && m[i].changeX10 != kNone16 && m[i].changeX10 < p.frozenChangeX10;
        if (!frozen) {
            ++i;
            continue;
        }
        size_t j = i;
        while (j + 1 < n && consecutive(m[j], m[j + 1]) && m[j + 1].hasMotion() &&
               m[j + 1].changeX10 != kNone16 && m[j + 1].changeX10 < p.frozenChangeX10) {
            ++j;
        }
        if (j - i + 1 >= p.frozenRun) {
            for (size_t k = i; k <= j; ++k) {
                worn[k] = kWearOff;
            }
        }
        i = j + 1;
    }
}

void markInactive(const Minute* m, size_t n, const uint8_t* worn, uint8_t* inactive, const SleepParams& p)
{
    if (m == nullptr || worn == nullptr || inactive == nullptr) {
        return;
    }
    for (size_t i = 0; i < n; ++i) {
        inactive[i] = 0;
    }
    size_t i = 0;
    while (i < n) {
        if (!(worn[i] == kWearOn && isStill(m[i]))) {
            ++i;
            continue;
        }
        size_t j = i;
        while (j + 1 < n && consecutive(m[j], m[j + 1]) && worn[j + 1] == kWearOn && isStill(m[j + 1])) {
            ++j;
        }
        if (j - i + 1 >= p.inactiveRun) {
            for (size_t k = i; k <= j; ++k) {
                inactive[k] = 1;
            }
        }
        i = j + 1;
    }
}

SleepWindow findMainSleep(const Minute* m, size_t n, const uint8_t* worn, const uint8_t* inactive,
                          uint8_t dayRestingHr, const SleepParams& p, WindowInfo* info)
{
    SleepWindow best;
    if (info != nullptr) {
        *info = WindowInfo{};
    }
    if (m == nullptr || worn == nullptr || inactive == nullptr || n < p.window || p.window == 0) {
        return best;
    }
    // 1. Candidate stretches: p.window minutes in a row (by the clock), p.windowNeed still and worn.
    auto stillWorn = [&](size_t k) -> uint32_t { return (worn[k] == kWearOn && isStill(m[k])) ? 1u : 0u; };
    Block blocks[kMaxBlocks];
    size_t nb = 0;
    uint32_t count = 0;
    for (size_t k = 0; k < p.window; ++k) {
        count += stillWorn(k);
    }
    const uint32_t maxSpan = static_cast<uint32_t>(p.window) * 60u + 90u;
    for (size_t i = 0; i + p.window <= n; ++i) {
        if (i > 0) {
            count -= stillWorn(i - 1);
            count += stillWorn(i + p.window - 1);
        }
        const size_t j = i + p.window - 1;
        if (count < p.windowNeed || spanSec(m, i, j) > maxSpan) {
            continue;
        }
        if (nb > 0 && i <= blocks[nb - 1].b + 1) {
            if (j > blocks[nb - 1].b) {
                blocks[nb - 1].b = j;
            }
        } else if (nb < kMaxBlocks) {
            blocks[nb++] = Block{i, j};
        }
    }
    if (nb == 0) {
        return best;
    }
    // 2. Join blocks across short gaps.
    size_t merged = 0;
    for (size_t k = 1; k < nb; ++k) {
        Block& cur = blocks[merged];
        const Block& next = blocks[k];
        const uint32_t gap = m[next.a].utc > m[cur.b].utc + 60u ? m[next.a].utc - (m[cur.b].utc + 60u) : 0u;
        if (gap <= static_cast<uint32_t>(p.mergeGap) * 60u) {
            cur.b = next.b;
        } else {
            blocks[++merged] = next;
        }
    }
    nb = merged + 1;
    if (info != nullptr) {
        info->anyBlock = true;
        info->lastEndUtc = m[blocks[nb - 1].b].utc + 60u;
    }
    // 3. The heart-rate guard, then the longest.
    uint32_t bestSec = 0;
    for (size_t k = 0; k < nb; ++k) {
        size_t a = blocks[k].a;
        size_t b = blocks[k].b;
        while (a < b && !inactive[a]) {
            ++a;
        }
        while (b > a && !inactive[b]) {
            --b;
        }
        if (!inactive[a]) {
            continue;
        }
        bool core = false;
        for (size_t i = a; i <= b && !core; ++i) {
            core = m[i].minuteOfDay >= p.coreFrom && m[i].minuteOfDay < p.coreTo;
        }
        if (info != nullptr && k + 1 == nb) {
            info->lastMayMatter = core;
        }
        if (!core) {
            continue;   // a daytime block: a nap, not the night
        }
        if (dayRestingHr > 0) {
            uint32_t sum = 0;
            uint32_t cnt = 0;
            for (size_t i = a; i <= b; ++i) {
                if (inactive[i] && m[i].hrGood > 0) {
                    sum += m[i].hrGood;
                    ++cnt;
                }
            }
            if (cnt >= 20 && sum > (static_cast<uint32_t>(dayRestingHr) + p.hrGuardAbove) * cnt) {
                continue;   // still, but the heart says awake (or not worn)
            }
        }
        const uint32_t sec = spanSec(m, a, b);
        if (sec > bestSec) {
            bestSec = sec;
            best.found = true;
            best.first = a;
            best.last = b;
        }
    }
    return best;
}

NightReport reportNight(const Minute* m, size_t n, const uint8_t* worn, const uint8_t* inactive, const SleepWindow& w,
                        const SleepParams& p)
{
    NightReport r;
    if (!w.found || m == nullptr || worn == nullptr || inactive == nullptr || w.last >= n || w.first > w.last) {
        return r;
    }
    r.found = true;
    r.startUtc = m[w.first].utc;
    r.endUtc = m[w.last].utc + 60u;
    r.startDay = m[w.first].day;
    r.startMinute = m[w.first].minuteOfDay;
    const uint32_t endMin = m[w.last].minuteOfDay + 1u;
    r.endDay = m[w.last].day + (endMin >= 1440u ? 1 : 0);
    r.endMinute = static_cast<uint16_t>(endMin % 1440u);
    r.windowMin = static_cast<uint16_t>((r.endUtc - r.startUtc) / 60u);

    uint32_t rows = 0;
    uint32_t hrSum = 0;
    uint32_t hrN = 0;
    int32_t  tSum = 0;
    uint32_t tN = 0;
    uint32_t wakeRun = 0;
    for (size_t i = w.first; i <= w.last; ++i) {
        ++rows;
        if (worn[i] != kWearOn) {
            ++r.offWristMin;
            wakeRun = 0;
            continue;
        }
        if (!isStill(m[i])) {
            ++r.restlessMin;
        }
        if (inactive[i]) {
            ++r.asleepMin;
            if (wakeRun >= p.wakingRun && r.awakenings < 255) {
                ++r.awakenings;
            }
            wakeRun = 0;
            if (m[i].hrGood > 0) {
                hrSum += m[i].hrGood;
                ++hrN;
            }
            if (m[i].hrGoodMin > 0 && m[i].hrGoodMin <= p.hrFloor) {
                ++r.floorMin;
            }
            if (m[i].tempX10 != kNoTemp) {
                tSum += m[i].tempX10;
                ++tN;
            }
        } else {
            ++r.wasoMin;
            ++wakeRun;
        }
    }
    r.missingMin = r.windowMin > rows ? static_cast<uint16_t>(r.windowMin - rows) : 0;
    const uint32_t awake = r.asleepMin + r.wasoMin;
    r.efficiencyPct = awake > 0 ? static_cast<uint8_t>((r.asleepMin * 100u + awake / 2u) / awake) : 0;
    if (hrN > 0) {
        r.sleepHrX10 = static_cast<uint16_t>((hrSum * 10u + hrN / 2u) / hrN);
    }
    if (tN > 0) {
        r.tempX10 = static_cast<int16_t>(tSum / static_cast<int32_t>(tN));
    }
    // The lowest 30 minutes in a row (by index, gaps allowed) with 20 or more good readings asleep.
    if (w.last - w.first + 1 >= 30) {
        uint32_t sum = 0;
        uint32_t cnt = 0;
        uint32_t bestX10 = 0;
        for (size_t i = w.first; i <= w.last; ++i) {
            if (inactive[i] && m[i].hrGood > 0) {
                sum += m[i].hrGood;
                ++cnt;
            }
            if (i >= w.first + 30) {
                const size_t o = i - 30;
                if (inactive[o] && m[o].hrGood > 0) {
                    sum -= m[o].hrGood;
                    --cnt;
                }
            }
            if (i + 1 >= w.first + 30 && cnt >= 20) {
                const uint32_t meanX10 = (sum * 10u + cnt / 2u) / cnt;
                if (bestX10 == 0 || meanX10 < bestX10) {
                    bestX10 = meanX10;
                }
            }
        }
        r.lowest30X10 = static_cast<uint16_t>(bestX10);
    }
    return r;
}

void labelBase(size_t n, const uint8_t* worn, Label* labels)
{
    if (worn == nullptr || labels == nullptr) {
        return;
    }
    for (size_t i = 0; i < n; ++i) {
        labels[i] = worn[i] == kWearOff ? Label::OffWrist : (worn[i] == kWearUnknown ? Label::Unknown : Label::Awake);
    }
}

void labelNight(const Minute* m, size_t n, const uint8_t* worn, const uint8_t* inactive, const SleepWindow& w,
                Label* labels)
{
    (void)m;
    if (!w.found || worn == nullptr || inactive == nullptr || labels == nullptr || w.last >= n) {
        return;
    }
    for (size_t i = w.first; i <= w.last; ++i) {
        if (worn[i] != kWearOn) {
            continue;
        }
        labels[i] = inactive[i] ? Label::Asleep : Label::AwakeInNight;
    }
}

} // namespace XEnergy
