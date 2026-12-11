/**
 ******************************************************************************
 * @file    ActivityWriter.hpp
 * @brief   Serializes a ride to a FIT file (native SDK::Fit encoder).
 *
 * HybridX Workout's ActivityWriter (itself X Sauna's, from HybridX Race's; the
 * apps stay independent), with the SDK Cycling example's GPS fields added for
 * an outdoor ride. The same file layout, crash-recovery marker and registration
 * contract. What it writes:
 *   - record, indoor: heart rate. Outdoor: position (when there is a fix),
 *     distance (scale 100, so centimetres), enhanced altitude, enhanced speed
 *     (as the Cycling example) and heart rate;
 *   - lap: times, average and maximum heart rate, total_calories (field 11),
 *     lap_trigger (field 24: manual 0, time 1 for an auto lap; public profile,
 *     checked in fitdecode), the lap's resting calories as the Workout
 *     example's developer field "resting_calories" (kcal), and outdoors total
 *     distance, average and maximum speed, ascent and descent;
 *   - session: the same totals, total_calories and metabolic_calories
 *     (FitProfile.hpp's 196), sport and sub_sport (Cycling, with Generic
 *     outdoors and IndoorCycling indoors, set by the caller), and
 *     sport_profile_name.
 *
 * Laps and the session are written at stop(), not as they happen (X Sauna's
 * design, kept). A crash therefore recovers the per-second records but not the
 * laps or the session.
 ******************************************************************************
 */

#ifndef ACTIVITY_WRITER_HPP
#define ACTIVITY_WRITER_HPP

#include <cstdint>
#include <ctime>
#include <memory>
#include <string>

#include "SDK/Kernel/Kernel.hpp"
#include "SDK/Fit/FitProfile.hpp"
#include "SDK/Fit/FitWriter.hpp"
#include "SDK/Fit/RecordingMarker.hpp"

class ActivityWriter {
public:
    struct AppInfo {
        std::time_t timestamp  = 0;  // UTC
        uint32_t    appVersion = 0;  // Application version 4 bytes LE [patch, minor, major, 0]
        std::string devID;           // Developer ID (max len 16)
        std::string appID;           // Application ID (max len 16)
        /// session.sport_profile_name (field 110, a name the file gives its own
        /// activity profile; the number is the public FIT profile's, as Race
        /// NOTES 5.28). Not written when empty; truncated to kProfileNameMax.
        std::string sportProfileName;
        /// file_id.product_name. Empty keeps the SDK's "UNA Watch".
        std::string productName;
        /// An outdoor ride: records, laps and the session carry the GPS fields.
        bool outdoor = false;
    };

    static constexpr uint8_t kProfileNameMax = 15;

    struct RecordData {
        std::time_t timestamp    = 0;   // UTC
        uint8_t     heartRate    = 0;   // bpm, 0 = none
        // Outdoor only (ignored for an indoor ride).
        bool        hasPosition  = false;
        float       latitude     = 0.0f;  // degrees
        float       longitude    = 0.0f;
        bool        hasAltitude  = false;
        float       altitudeM    = 0.0f;
        bool        hasSpeed     = false;
        uint32_t    speedMmS     = 0;
        uint32_t    distCm       = 0;     // total so far
    };

    struct LapData {
        std::time_t timestamp = 0;      // UTC, end
        std::time_t timeStart = 0;      // UTC
        std::time_t duration  = 0;      // timer seconds
        std::time_t elapsed   = 0;      // wall seconds
        uint8_t     hrAvg = 0;          // bpm, 0 = none
        uint8_t     hrMax = 0;
        uint16_t    kcal = 0;           // whole kcal
        uint16_t    restingKcal = 0;
        bool        autoEnded = false;  // lap_trigger time (or distance, below), else manual
        bool        byDistance = false; // ended by the distance auto lap: lap_trigger distance
        bool        rest = false;       // intensity rest (an interval's rest), else active
        // Outdoor only.
        uint32_t    distCm = 0;
        uint32_t    avgSpeedMmS = 0;
        uint32_t    maxSpeedMmS = 0;
        uint16_t    ascentM = 0;
        uint16_t    descentM = 0;
    };

    struct TrackData {
        std::time_t timestamp = 0;      // UTC, end
        std::time_t timeStart = 0;      // UTC
        std::time_t duration  = 0;      // timer seconds
        std::time_t elapsed   = 0;      // wall seconds
        uint8_t     hrAvg = 0;
        uint8_t     hrMax = 0;
        uint16_t    kcal = 0;
        uint16_t    metabolicKcal = 0;  // the resting part
        uint8_t     sport = 0;          // FIT sport (Cycling, 2)
        uint8_t     subSport = 0;       // FIT sub_sport (Generic outdoors, IndoorCycling indoors)
        // Outdoor only.
        uint32_t    distCm = 0;
        uint32_t    avgSpeedMmS = 0;
        uint32_t    maxSpeedMmS = 0;
        uint16_t    ascentM = 0;
        uint16_t    descentM = 0;
        // X Energy (its NOTES "SL3"): Energy at the start and the end, and this morning's
        // readiness, whole points, as session developer fields; 0xFF (FIT's invalid) = none.
        uint8_t     energyStart = 0xFF;
        uint8_t     energyEnd   = 0xFF;
        uint8_t     readiness   = 0xFF;
    };

    ActivityWriter(const SDK::Kernel& kernel, const char* pathToDir);

    void start(const AppInfo& info);
    /// The FIT timer stops (or starts again). @p autoTrigger: auto-pause did it, not the
    /// rider (the event's timer_trigger, as the SDK Cycling example writes it).
    void pause(std::time_t timestamp, bool autoTrigger = false);
    void resume(std::time_t timestamp, bool autoTrigger = false);
    /// False when the record could not be written (the screen says so).
    bool addRecord(const RecordData& record);
    void addLap(const LapData& lap);
    /// Finalize the current activity. True iff the FIT stream and its
    /// finish/flush/close succeeded, so the .fit is safely on disk (the kernel
    /// registers it when it closes, and recoverInterrupted() re-registers after
    /// a crash). The .json summary is best-effort and cannot flip the result.
    bool stop(const TrackData& track);
    void discard();

    /// Finalize an activity a previous boot left unfinished. Returns true only
    /// when one was recovered. Safe (false, no side effects) when there is none.
    /// Must run before a new activity is started.
    bool recoverInterrupted();

private:
    /// Local message types (FIT record header, 0-15).
    enum Local : uint8_t {
        L_FILE_ID = 0,
        L_DEV_ID,
        L_FIELD_DESC,   // reused for each field_description (redefined per string size)
        L_EVENT,
        L_RECORD,       // indoor: heart rate only
        L_LAP,
        L_SESSION,
        L_ACTIVITY,
        L_RECORD_O,     // outdoor, no fix this second: distance, altitude, speed, heart rate
        L_RECORD_OG,    // outdoor with a fix: position as well
    };

    /// Developer field definition numbers (this app's own).
    enum DevField : uint8_t {
        DF_LAP_RESTING_CAL = 0,   // lap, uint16 kcal (the SDK's Workout example's)
        DF_ENERGY_START    = 20,  // X Energy: session, uint8 points (the family's numbers, 20 to 22)
        DF_ENERGY_END      = 21,
        DF_READINESS       = 22,
    };

    /// Flush + marker-refresh cadence during recording (seconds of record time).
    static constexpr std::time_t skFlushIntervalSec = 30;

    const SDK::Kernel& mKernel;
    const char*        mPath = nullptr;

    std::unique_ptr<SDK::Interface::IFile> mFile = nullptr;
    std::unique_ptr<SDK::Fit::FitWriter>   mFit  = nullptr;
    SDK::Fit::RecordingMarker              mMarker;
    uint16_t    mLapCounter   = 0;
    std::string mProfileName;
    std::time_t mLastFlushUtc = 0;
    bool        mOutdoor      = false;
    /// The FIT timer is running (start or resume), so stop() closes it; after a pause
    /// (manual, auto, or a plan's end) it is already stopped, and a second stop would
    /// break the start/stop pairs (HybridX Workout's fix, W2).
    bool        mTimerRunning = false;

    void writeFieldDescription(uint8_t devFieldNum, const char* name,
                               const char* units, SDK::Fit::BaseType baseType);
    void addMessageEvent(std::time_t t, SDK::Fit::EventType type,
                         SDK::Fit::TimerTrigger trigger = SDK::Fit::TimerTrigger::Manual);

    bool createAndOpenFile(std::time_t utc);
    bool saveSummary(const TrackData& track);

    static std::time_t tm2epoch(const struct tm* tm);
    static std::time_t epochToLocal(std::time_t utc);
    static uint32_t unixToFitTimestamp(std::time_t unixTimestamp);
    static int32_t  degreesToSemicircles(float degrees);
};

#endif // ACTIVITY_WRITER_HPP
