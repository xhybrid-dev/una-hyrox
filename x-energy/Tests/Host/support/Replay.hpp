/**
 ******************************************************************************
 * @file    Replay.hpp
 * @brief   Host only: the Energy Probe's logs turned into X Energy minutes, and
 *          the whole core run over them, as the app will run it (the SL1 gate).
 *          Used by energy_replay, the golden test and the behaviour tests.
 *
 * The probe's rows lack a trust-2 count, so a minute's heart rate counts as good
 * when its mean trust is 1.5 or more (NOTES "SL1": an approximation the app does
 * not need, as MinuteBuilder counts trust 2 itself).
 ******************************************************************************
 */

#ifndef XENERGY_REPLAY_HPP
#define XENERGY_REPLAY_HPP

#include <cstdint>
#include <string>
#include <vector>

#include "Day.hpp"
#include "Energy.hpp"
#include "Minute.hpp"
#include "Morning.hpp"
#include "Sleep.hpp"

namespace XEnergyReplay
{

struct Loaded {
    std::vector<XEnergy::Minute> minutes;
    int      maxHr = 0;            ///< the highest heart-rate sample of the week
    std::vector<std::pair<int32_t, uint16_t>> kernelRhr;   ///< day, the watch's RHR x10
    uint8_t  zoneTh[5] = {};       ///< the watch's zones (an app's Data/); else from maxHr
    bool     restarts = true;      ///< the probe's 08:00 Energy restart after a night with no movement
    std::vector<XEnergy::Label> stored;   ///< an app's settled labels (Unknown where not settled)
};

/// Every minute in an app's Data/minutes.bin, and its zones from state.bin. Empty on failure.
Loaded loadAppData(const std::string& appDir);

/// Reads every min_*.csv in @p dir. Empty on failure.
Loaded loadProbeLogs(const std::string& dir);

struct NightOut {
    int32_t              day = 0;     ///< the evening's date
    XEnergy::NightReport report;
    XEnergy::Readiness   readiness;
    uint16_t             baselineSleepX10 = 0;
    uint8_t              restingUsed = 0;
    int32_t              debt7 = 0;
    uint8_t              energyBed = 0;    ///< at the window's start
    uint8_t              energyWake = 0;   ///< at its end
    bool                 motion = false;   ///< the span had movement data at all
};

struct DayOut {
    int32_t day = 0;
    std::vector<XEnergy::Spell> spells;
    uint16_t restingX10 = 0;
    uint8_t  energyMin = 0, energyMax = 0, energyEnd = 0;
    bool     any = false;
};

struct Result {
    std::vector<XEnergy::Minute> minutes;
    std::vector<uint8_t>         worn;
    std::vector<uint8_t>         inactive;
    std::vector<XEnergy::Label>  labels;
    std::vector<int32_t>         energy;      ///< thousandths, per minute
    std::vector<uint8_t>         zone;
    std::vector<NightOut>        nights;
    std::vector<DayOut>          days;
    int16_t                      sri = INT16_MIN;
    uint16_t                     bedSpread = 0, wakeSpread = 0;
    uint8_t                      zoneTh[5] = {};
    int                          maxHr = 0;
    bool                         restarts = true;   ///< the probe's 08:00 restarts were applied
    XEnergy::EnergyConstants     constants;
};

/// Runs the core over the loaded week, day by day, as the app will.
Result run(const Loaded& in, const XEnergy::EnergyConstants& c = XEnergy::EnergyConstants{});

/// The week as Markdown (the golden file and Jon's summary).
/// The report. @p appFolder: an app's folder read with loadAppData (else the probe week's header,
/// as the golden has it).
std::string markdown(const Result& r, const char* appFolder = nullptr);
/// An app's settled minutes (Loaded::stored) against the replay's labels: how many were settled,
/// and how many of those the replay labels the same.
struct Agreement {
    size_t settled = 0;
    size_t same    = 0;
};
Agreement storedAgreement(const Loaded& in, const Result& r);
/// One line a minute: utc,local,label,worn,inactive,hr_good,hr_any,max_step_x10,zone,energy_x10.
std::string minutesCsv(const Result& r);

/// "2026-11-24" and "22:59" from a day number and a minute of day.
std::string dateText(int32_t day);
std::string clockText(uint16_t minuteOfDay);

} // namespace XEnergyReplay

#endif // XENERGY_REPLAY_HPP
