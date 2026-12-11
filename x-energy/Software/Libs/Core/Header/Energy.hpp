/**
 ******************************************************************************
 * @file    Energy.hpp
 * @brief   Energy, 0 to 100, minute by minute (x-energy/docs/NOTES.md, "SL1").
 *
 * Our own model, not Garmin's and not validated against anything:
 * - asleep or napping charges it by a share of what is missing to 100 each minute, a larger
 *   share the further heart rate sits below your daytime resting rate, so a good night
 *   lifts you near the top whatever the evening left, and nothing overshoots;
 * - rest charges it a little;
 * - being awake drains it slowly; effort drains it by the family's Edwards zones
 *   (HybridXLink::loadZoneOf on the watch's own thresholds); raised heart rate at
 *   rest drains it more;
 * - below the knee (25 points), every drain is scaled by Energy / knee, so a long day still
 *   ends low but Energy never sits at 0 (Jon, Gate SL2: his long days flattened at 0 by
 *   bedtime, and a night then charged from the same 0 whatever the day had been);
 * - off the wrist, or with no data, it holds.
 * Every number is in EnergyConstants, provisional, for Jon to tune (the SL1 gate).
 * Pure, integer (thousandths of a point), no heap.
 ******************************************************************************
 */

#ifndef XENERGY_ENERGY_HPP
#define XENERGY_ENERGY_HPP

#include <cstdint>

#include "Minute.hpp"

namespace XEnergy
{

/// Per minute. Charges and drains are thousandths of a point (1000 = 1 point of Energy);
/// sleep's rates are hundred-thousandths of the gap to 100 (400 = 0.4 % of it a minute).
struct EnergyConstants {
    int32_t sleepRate      = 400;    ///< asleep: share of the gap to 100, with no heart-rate bonus
    int32_t sleepRatePerBpm = 20;    ///< more for each bpm below the daytime resting rate
    int32_t sleepBpmCap    = 15;     ///< ... up to this many bpm
    int32_t sleepNoHrBpm   = 5;      ///< the bonus assumed with no good reading
    int32_t restCharge     = 15;     ///< still and calm by day
    int32_t awakeDrain     = 45;     ///< every awake minute
    int32_t nightAwakeDrain = 10;    ///< awake in the night
    int32_t zoneDrain      = 70;     ///< per Edwards point (zone 1 to 5)
    int32_t raisedDrain    = 30;     ///< on top of awakeDrain, raised heart rate at rest
    int32_t start          = 50000;  ///< where a new wearer starts
    int32_t drainKnee      = 25000;  ///< below this, drains scale by Energy / drainKnee (0 = off)
};

class EnergyModel
{
public:
    static constexpr int32_t kMax = 100000;

    explicit EnergyModel(const EnergyConstants& c = EnergyConstants{}) : mC(c), mE(c.start) {}

    void set(int32_t thousandths);
    /// One minute: its label, its Edwards zone (0 to 5, from Race-gated heart rate), its good
    /// heart rate (0 none), and the daytime resting baseline (0 unknown).
    /// Returns the change, in thousandths.
    int32_t step(Label label, uint8_t zone, uint8_t hrGood, uint8_t restingHr);

    int32_t thousandths() const { return mE; }
    /// Whole points, 0 to 100, rounded.
    uint8_t value() const { return static_cast<uint8_t>((mE + 500) / 1000); }
    const EnergyConstants& constants() const { return mC; }

private:
    EnergyConstants mC;
    int32_t         mE;
};

} // namespace XEnergy

#endif // XENERGY_ENERGY_HPP
