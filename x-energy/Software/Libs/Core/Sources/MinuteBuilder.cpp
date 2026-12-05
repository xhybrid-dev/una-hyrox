/**
 ******************************************************************************
 * @file    MinuteBuilder.cpp
 * @brief   One minute of samples into a Minute (see the header).
 ******************************************************************************
 */

#include "MinuteBuilder.hpp"

#include <cmath>

namespace XEnergy
{

namespace
{
int32_t roundToInt(double v)
{
    return static_cast<int32_t>(v >= 0 ? v + 0.5 : v - 0.5);
}

uint16_t clamp16(int64_t v)
{
    return v < 0 ? 0 : (v > 0xFFFE ? 0xFFFE : static_cast<uint16_t>(v));
}
} // namespace

int16_t armAngleX10(float x, float y, float z)
{
    const double h = std::sqrt(static_cast<double>(x) * x + static_cast<double>(y) * y);
    if (h == 0.0 && z == 0.0f) {
        return INT16_MIN;
    }
    const double deg = std::atan2(static_cast<double>(z), h) * 180.0 / 3.14159265358979323846;
    return static_cast<int16_t>(roundToInt(deg * 10.0));
}

void MinuteBuilder::begin(uint32_t utc, int32_t day, uint16_t minuteOfDay)
{
    // Carry the last bucket's angle forward before clearing.
    for (int b = kBuckets - 1; b >= 0; --b) {
        if (mBn[b] > 0) {
            const int16_t a = armAngleX10(mBx[b] / mBn[b], mBy[b] / mBn[b], mBz[b] / mBn[b]);
            if (a != INT16_MIN) {
                mLastAngle = a;
            }
            break;
        }
    }
    mMin = Minute{};
    mMin.utc = utc;
    mMin.day = day;
    mMin.minuteOfDay = minuteOfDay < 1440 ? minuteOfDay : 0;
    for (uint8_t b = 0; b < kBuckets; ++b) {
        mBx[b] = mBy[b] = mBz[b] = 0.0f;
        mBn[b] = 0;
    }
    mEnmoSum = 0;
    mAccN = 0;
    mGoodSum = mAnySum = 0;
    mGoodN = mAnyN = 0;
    mGoodMin = 0;
    mTempSum = 0;
    mTempN = 0;
    mSig = 0;
    mFlags = 0;
}

void MinuteBuilder::resetAll()
{
    for (uint8_t b = 0; b < kBuckets; ++b) {
        mBn[b] = 0;
    }
    mLastAngle = INT16_MIN;
    begin(0, 0, 0);
    mLastAngle = INT16_MIN;
}

void MinuteBuilder::accel(uint32_t offsetMs, float x, float y, float z)
{
    if (!(x == x) || !(y == y) || !(z == z)) {
        return;
    }
    uint32_t b = offsetMs / kBucketMs;
    if (b >= kBuckets) {
        b = kBuckets - 1;
    }
    mBx[b] += x;
    mBy[b] += y;
    mBz[b] += z;
    if (mBn[b] < 0xFFFF) {
        ++mBn[b];
    }
    const double mag = std::sqrt(static_cast<double>(x) * x + static_cast<double>(y) * y +
                                 static_cast<double>(z) * z);
    const double enmo = mag / kGravity - 1.0;
    mEnmoSum += enmo > 0 ? enmo * 1000.0 : 0.0;
    ++mAccN;
}

void MinuteBuilder::heart(float bpm, float trust)
{
    if (!(bpm == bpm) || !(trust == trust) || bpm <= 20.0f || bpm > 250.0f || trust < 1.0f || trust > 3.0f) {
        return;
    }
    const uint32_t b = static_cast<uint32_t>(bpm + 0.5f);
    mAnySum += b;
    ++mAnyN;
    if (trust >= 2.0f) {
        mGoodSum += b;
        if (mGoodN == 0 || b < mGoodMin) {
            mGoodMin = static_cast<uint8_t>(b);
        }
        ++mGoodN;
    }
}

void MinuteBuilder::temperature(float celsius)
{
    if (celsius == celsius && celsius > -100.0f && celsius < 200.0f) {
        mTempSum += roundToInt(celsius * 10.0);
        ++mTempN;
    }
}

Minute MinuteBuilder::finish() const
{
    Minute m = mMin;
    m.flags = mFlags;
    if (mAccN > 0) {
        int16_t prev = mLastAngle;
        int32_t maxStep = 0;
        int32_t change = 0;
        for (uint8_t b = 0; b < kBuckets; ++b) {
            if (mBn[b] == 0) {
                continue;
            }
            const int16_t a = armAngleX10(mBx[b] / mBn[b], mBy[b] / mBn[b], mBz[b] / mBn[b]);
            if (a == INT16_MIN) {
                continue;
            }
            if (prev != INT16_MIN) {
                const int32_t d = a > prev ? a - prev : prev - a;
                change += d;
                if (d > maxStep) {
                    maxStep = d;
                }
            }
            prev = a;
        }
        m.maxStepX10 = clamp16(maxStep);
        m.changeX10 = clamp16(change);
        m.enmoX10 = clamp16(roundToInt(mEnmoSum * 10.0 / mAccN));
        m.flags |= kFlagHasMotion;
    }
    if (mGoodN > 0) {
        m.hrGood = static_cast<uint8_t>((mGoodSum + mGoodN / 2u) / mGoodN);
        m.hrGoodMin = mGoodMin;
        m.hrGoodN = static_cast<uint8_t>(mGoodN > 255 ? 255 : mGoodN);
    }
    if (mAnyN > 0) {
        m.hrAny = static_cast<uint8_t>((mAnySum + mAnyN / 2u) / mAnyN);
        m.hrAnyN = static_cast<uint8_t>(mAnyN > 255 ? 255 : mAnyN);
        m.flags |= kFlagHasHeart;
    }
    if (mTempN > 0) {
        m.tempX10 = static_cast<int16_t>(mTempSum / static_cast<int32_t>(mTempN));
    }
    m.sigMotion = mSig;
    return m;
}

} // namespace XEnergy
