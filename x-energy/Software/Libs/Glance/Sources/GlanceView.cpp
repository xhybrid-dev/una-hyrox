/**
 ******************************************************************************
 * @file    GlanceView.cpp
 * @brief   What X Energy's glance has to say (see the header).
 ******************************************************************************
 */

#include "GlanceView.hpp"

namespace EnergyGlance
{

using namespace HybridXLink;

void makeView(const EnergyNow* file, const Clock& now, View& out)
{
    out = View{};
    if (file == nullptr) {
        out.state = State::NoFile;
        return;
    }
    if (now.utc == 0) {
        out.state = State::ClockUnset;
        return;
    }
    out.energy      = energyPoints(file->energyX10);
    out.energyState = file->state;
    out.charging    = file->charging;
    out.learnNights = file->learnNights;
    if (!energyFresh(*file, now.utc)) {
        // Today's, and not from a clock that ran ahead: Energy as it was then.
        const bool today = file->day == now.day && file->utc < now.utc;
        out.state    = today ? State::Stale : State::NotRunning;
        out.atMinute = file->minute;
        return;
    }
    if (file->hasReadiness && file->readinessDay == now.day && now.minute < kMorningToMin && file->hasNight &&
        file->nightDay == now.day - 1) {
        out.state     = State::Morning;
        out.asleepMin = file->asleepMin;
        out.readiness = file->readiness;
        return;
    }
    if (file->learnNights < 3) {
        out.state = State::Learning;
        return;
    }
    out.state = State::Now;
    // Only a settled night has woken: in the small hours the open night's end is just the last
    // minute so far.
    if (file->hasNight && file->nightSettled && file->nightDay == now.day - 1 && file->wakeEnergyX10 > 0) {
        out.hasWake    = true;
        out.wakeEnergy = energyPoints(file->wakeEnergyX10);
    }
}

void makeView(const char* text, size_t len, const Clock& now, View& out)
{
    EnergyNow e;
    if (text != nullptr && len > 0 && decodeEnergyNow(text, len, e)) {
        makeView(&e, now, out);
    } else {
        makeView(nullptr, now, out);
    }
}

}  // namespace EnergyGlance
