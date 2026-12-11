/**
 ******************************************************************************
 * @file    Energy.cpp
 * @brief   Energy, minute by minute (see the header).
 ******************************************************************************
 */

#include "Energy.hpp"

namespace XEnergy
{

void EnergyModel::set(int32_t thousandths)
{
    mE = thousandths < 0 ? 0 : (thousandths > kMax ? kMax : thousandths);
}

int32_t EnergyModel::step(Label label, uint8_t zone, uint8_t hrGood, uint8_t restingHr)
{
    int32_t d = 0;
    switch (label) {
        case Label::Asleep:
        case Label::Nap: {
            int32_t below = mC.sleepNoHrBpm;
            if (hrGood > 0 && restingHr > 0) {
                below = static_cast<int32_t>(restingHr) - static_cast<int32_t>(hrGood);
                if (below < 0) {
                    below = 0;
                }
                if (below > mC.sleepBpmCap) {
                    below = mC.sleepBpmCap;
                }
            }
            const int64_t rate = static_cast<int64_t>(mC.sleepRate) + static_cast<int64_t>(mC.sleepRatePerBpm) * below;
            d = static_cast<int32_t>((static_cast<int64_t>(kMax - mE) * rate + 50000) / 100000);
        } break;
        case Label::Rest:
            d = mC.restCharge;
            break;
        case Label::AwakeInNight:
            d = -mC.nightAwakeDrain;
            break;
        case Label::RaisedRest:
            d = -(mC.awakeDrain + mC.raisedDrain);
            break;
        case Label::Awake:
            d = -(mC.awakeDrain + mC.zoneDrain * static_cast<int32_t>(zone > 5 ? 5 : zone));
            break;
        case Label::OffWrist:
        case Label::Unknown:
            d = 0;
            break;
    }
    // Below the knee every drain shrinks with what is left (Gate SL2): Energy falls ever more
    // slowly towards 0 and never sits there. Rounded towards zero; charges are unchanged.
    if (d < 0 && mC.drainKnee > 0 && mE < mC.drainKnee) {
        d = static_cast<int32_t>(static_cast<int64_t>(d) * mE / mC.drainKnee);
    }
    const int32_t before = mE;
    set(mE + d);
    return mE - before;
}

} // namespace XEnergy
