#include "DayHistory.hpp"

#include <cstdio>

namespace HybridClock
{

void DayHistory::clear()
{
    for (uint8_t i = 0; i < kDays; ++i) {
        mRec[i] = Rec();
    }
    mCount = 0;
    mStale = -1;
}

DayHistory::Rec* DayHistory::ensure(int32_t day)
{
    if (mCount > 0 && mRec[mCount - 1].day == day) {
        return &mRec[mCount - 1];
    }
    if (mCount > 0 && mRec[mCount - 1].day > day) {
        return nullptr;   // the clock went back: never rewrite the past
    }
    const bool consecutive = mCount > 0 && mRec[mCount - 1].day == day - 1;
    const int16_t finalActive = mCount > 0 ? mRec[mCount - 1].active : 0;
    if (mCount == kDays) {
        for (uint8_t i = 0; i + 1 < kDays; ++i) {
            mRec[i] = mRec[i + 1];
        }
        --mCount;
    }
    mRec[mCount]     = Rec();
    mRec[mCount].day = day;
    ++mCount;
    mStale = consecutive ? finalActive : -1;
    return &mRec[mCount - 1];
}

void DayHistory::onSensors(int32_t today, int32_t steps, int32_t activeMin)
{
    (void)steps;   // steps reset cleanly at midnight; only the active minutes need care
    Rec* r = ensure(today);
    if (r == nullptr || activeMin < 0) {
        return;
    }
    if (mStale >= 0) {
        if (activeMin == mStale) {
            return;   // yesterday's figure, kept by the sensor until it first changes
        }
        mStale = -1;
    }
    r->active = static_cast<uint8_t>(activeMin > 255 ? 255 : activeMin);
}

uint8_t DayHistory::activeOn(int32_t day) const
{
    for (uint8_t i = 0; i < mCount; ++i) {
        if (mRec[i].day == day) {
            return mRec[i].active;
        }
    }
    return 0;
}

uint8_t DayHistory::moveFill(int32_t day) const
{
    const uint32_t a = activeOn(day);
    if (a == 0) {
        return 0;
    }
    return a >= kFullActive ? 100 : static_cast<uint8_t>((a * 100u + kFullActive / 2u) / kFullActive);
}

size_t DayHistory::toText(char* out, size_t cap) const
{
    if (out == nullptr || cap == 0) {
        return 0;
    }
    size_t n = 0;
    out[0] = '\0';
    for (uint8_t i = 0; i < mCount; ++i) {
        char line[24];
        const int w = std::snprintf(line, sizeof(line), "%ld,%u\n", static_cast<long>(mRec[i].day),
                                    static_cast<unsigned>(mRec[i].active));
        if (w <= 0 || n + static_cast<size_t>(w) + 1 > cap) {
            break;   // what fits
        }
        for (int k = 0; k < w; ++k) {
            out[n++] = line[k];
        }
        out[n] = '\0';
    }
    return n;
}

bool DayHistory::fromText(const char* text, size_t len)
{
    clear();
    if (text == nullptr) {
        return false;
    }
    size_t i = 0;
    int32_t last = -1;
    while (i < len) {
        size_t e = i;
        while (e < len && text[e] != '\n') {
            ++e;
        }
        // "day,active"
        size_t k = i;
        int64_t day = 0, active = 0;
        bool dayOk = false, actOk = false;
        for (; k < e && text[k] >= '0' && text[k] <= '9'; ++k) {
            day = day * 10 + (text[k] - '0');
            dayOk = true;
            if (day > 2000000) {
                clear();
                return false;
            }
        }
        if (k < e && text[k] == ',') {
            ++k;
            for (; k < e && text[k] >= '0' && text[k] <= '9'; ++k) {
                active = active * 10 + (text[k] - '0');
                actOk = true;
                if (active > 255) {
                    clear();
                    return false;
                }
            }
        }
        if (e > i) {   // a non-empty line must be well formed
            if (!dayOk || !actOk || k != e || day <= last) {
                clear();
                return false;
            }
            last = static_cast<int32_t>(day);
            Rec* r = ensure(last);
            if (r == nullptr) {
                clear();
                return false;
            }
            r->active = static_cast<uint8_t>(active);
        }
        i = e + 1;
    }
    mStale = -1;
    return true;
}

} // namespace HybridClock
