/**
 ******************************************************************************
 * @file    Day.cpp
 * @brief   Naps, rest, raised heart rate at rest, the day's resting rate.
 ******************************************************************************
 */

#include "Day.hpp"

#include "Sleep.hpp"

namespace XEnergy
{

namespace
{
bool outsideNight(const Label* labels, size_t i)
{
    return labels == nullptr || (labels[i] != Label::Asleep && labels[i] != Label::AwakeInNight);
}
} // namespace

size_t findSpells(const Minute* m, size_t n, const uint8_t* worn, const uint8_t* inactive, const Label* labels,
                  uint8_t sleepingHr, uint8_t dayRestingHr, Spell* out, size_t cap, const DayParams& p)
{
    if (m == nullptr || worn == nullptr || inactive == nullptr || out == nullptr || cap == 0) {
        return 0;
    }
    size_t found = 0;
    size_t i = 0;
    while (i < n && found < cap) {
        const bool startOk = worn[i] == kWearOn && isStill(m[i]) && outsideNight(labels, i);
        if (!startOk) {
            ++i;
            continue;
        }
        // Grow the spell: still worn free minutes, allowing p.gapAllow moving minutes in a row.
        size_t last = i;
        size_t j = i;
        uint16_t moving = 0;
        while (j + 1 < n && consecutive(m[j], m[j + 1]) && worn[j + 1] == kWearOn && outsideNight(labels, j + 1)) {
            ++j;
            if (isStill(m[j])) {
                last = j;
                moving = 0;
            } else if (++moving > p.gapAllow) {
                break;
            }
        }
        const uint16_t minutes = static_cast<uint16_t>((m[last].utc + 60u - m[i].utc) / 60u);
        if (minutes >= p.spellMin) {
            uint32_t still = 0;
            uint32_t inact = 0;
            uint32_t hrSum = 0;
            uint32_t hrN = 0;
            for (size_t k = i; k <= last; ++k) {
                if (isStill(m[k])) {
                    ++still;
                }
                inact += inactive[k];
                if (m[k].hrGood > 0) {
                    hrSum += m[k].hrGood;
                    ++hrN;
                }
            }
            const uint32_t rows = static_cast<uint32_t>(last - i + 1);
            if (hrN * 100u >= rows * p.hrCoveragePct) {
                const uint8_t hr = static_cast<uint8_t>((hrSum + hrN / 2u) / hrN);
                Spell s;
                s.first = i;
                s.last = last;
                s.minutes = minutes;
                s.hr = hr;
                bool keep = false;
                if (sleepingHr > 0 && inact >= p.napMin && inact * 100u >= rows * p.napInactivePct &&
                    hr <= static_cast<uint32_t>(sleepingHr) + p.napAboveSleep) {
                    s.kind = SpellKind::Nap;
                    keep = true;
                } else if (dayRestingHr > 0 && hr <= static_cast<uint32_t>(dayRestingHr) + p.restAbove) {
                    s.kind = SpellKind::Rest;
                    keep = true;
                } else if (dayRestingHr > 0 && hr >= static_cast<uint32_t>(dayRestingHr) + p.raisedAbove) {
                    s.kind = SpellKind::RaisedRest;
                    keep = true;
                }
                if (keep) {
                    out[found++] = s;
                }
            }
        }
        i = last + 1;
    }
    return found;
}

void labelSpells(const Spell* s, size_t count, const Label* in, Label* labels)
{
    if (s == nullptr || labels == nullptr) {
        return;
    }
    for (size_t k = 0; k < count; ++k) {
        const Label l = s[k].kind == SpellKind::Nap ? Label::Nap
                        : (s[k].kind == SpellKind::Rest ? Label::Rest : Label::RaisedRest);
        for (size_t i = s[k].first; i <= s[k].last; ++i) {
            const Label cur = in != nullptr ? in[i] : labels[i];
            if (cur == Label::Awake) {
                labels[i] = l;
            }
        }
    }
}

uint16_t dayRestingHrX10(const Minute* m, size_t n, const uint8_t* worn, const Label* labels)
{
    if (m == nullptr || worn == nullptr) {
        return 0;
    }
    // A histogram of whole bpm: no heap, no sort.
    uint16_t hist[256] = {};
    uint32_t total = 0;
    for (size_t i = 0; i < n; ++i) {
        if (worn[i] != kWearOn || !isStill(m[i]) || m[i].hrGood == 0) {
            continue;
        }
        if (labels != nullptr && labels[i] != Label::Awake && labels[i] != Label::Rest &&
            labels[i] != Label::RaisedRest) {
            continue;
        }
        if (hist[m[i].hrGood] < 0xFFFF) {
            ++hist[m[i].hrGood];
        }
        ++total;
    }
    if (total < 30) {
        return 0;
    }
    const uint32_t target = (total + 3u) / 4u;   // the 25th percentile
    uint32_t seen = 0;
    for (uint16_t b = 0; b < 256; ++b) {
        seen += hist[b];
        if (seen >= target) {
            return static_cast<uint16_t>(b * 10u);
        }
    }
    return 0;
}

} // namespace XEnergy
