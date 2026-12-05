/**
 ******************************************************************************
 * @file    MinuteBuilder.hpp
 * @brief   Sums one minute of samples into a Minute: 5-second arm angles and
 *          their largest step, the summed change, ENMO, heart rate in two
 *          trust tiers, temperature, charging and motion events.
 *
 * A trimmed copy of the Energy Probe's MinuteEpoch (x-energy/Tools/Probe), which
 * stays as it is. Pure, fixed-size, no heap. The last angle carries over, so a
 * step across the minute boundary counts.
 ******************************************************************************
 */

#ifndef XENERGY_MINUTE_BUILDER_HPP
#define XENERGY_MINUTE_BUILDER_HPP

#include <cstdint>

#include "Minute.hpp"

namespace XEnergy
{

class MinuteBuilder
{
public:
    static constexpr uint8_t  kBuckets  = 12;
    static constexpr uint32_t kBucketMs = 5000;
    static constexpr float    kGravity  = 9.80665f;

    /// A new minute starting at @p utc (local @p day and @p minuteOfDay). The last angle is kept.
    void begin(uint32_t utc, int32_t day, uint16_t minuteOfDay);
    /// Forget everything, the last angle included (a gap in the data).
    void resetAll();

    /// One accelerometer sample in m/s^2, @p offsetMs into the minute.
    void accel(uint32_t offsetMs, float x, float y, float z);
    /// One heart-rate sample with its trust (0 to 3).
    void heart(float bpm, float trust);
    void temperature(float celsius);
    void charging(bool on) { if (on) mFlags |= kFlagCharging; }
    void sigMotion() { if (mSig < 255) ++mSig; }

    /// The minute so far.
    Minute finish() const;

private:
    Minute   mMin;
    float    mBx[kBuckets] {};
    float    mBy[kBuckets] {};
    float    mBz[kBuckets] {};
    uint16_t mBn[kBuckets] {};
    double   mEnmoSum   = 0;
    uint32_t mAccN      = 0;
    uint32_t mGoodSum   = 0;
    uint16_t mGoodN     = 0;
    uint8_t  mGoodMin   = 0;
    uint32_t mAnySum    = 0;
    uint16_t mAnyN      = 0;
    int32_t  mTempSum   = 0;
    uint16_t mTempN     = 0;
    uint8_t  mSig       = 0;
    uint8_t  mFlags     = 0;
    int16_t  mLastAngle = INT16_MIN;   ///< tenths of a degree, from the last minute
};

/// The arm angle in tenths of a degree from a mean gravity vector (van Hees 2015:
/// atan(z / sqrt(x^2 + y^2))); INT16_MIN if the vector is zero.
int16_t armAngleX10(float x, float y, float z);

} // namespace XEnergy

#endif // XENERGY_MINUTE_BUILDER_HPP
