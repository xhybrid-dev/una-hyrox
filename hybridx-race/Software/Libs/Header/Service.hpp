/**
 ******************************************************************************
 * @file    Service.hpp
 * @date    21-09-2026
 * @author  HybridX
 * @brief   Background process: race logic, sensors, FIT writing, persistence.
 ******************************************************************************
 *
 * Adapted from the SDK's Workout example, which is the closest fit: non-GPS,
 * distance-free, manual laps. Removed: pressure and altitude, distance and
 * speed, calories and body weight, the auto-lap divider. Added: the race model,
 * segment-aware haptics, AppConfig, and the lifecycle rule below.
 *
 * **Lifecycle.** The kernel does not stop a service when its GUI closes
 * (Docs/service-lifecycle.md 1.1). The SDK's activity apps exit ~500 ms later
 * regardless of whether an activity is running -- safe only because their GUI
 * cannot exit mid-activity, and called out as a trap in 5.4. Ours keeps timing
 * and saves after a grace window instead; see skGuiGoneGraceMs.
 *
 ******************************************************************************
 */

#ifndef SERVICE_HPP
#define SERVICE_HPP

#include <array>
#include <memory>

#include "SDK/AppConfig/AppConfig.hpp"
#include "SDK/Kernel/Kernel.hpp"
#include "SDK/Messages/CommandMessages.hpp"
#include "SDK/Metrics/MonotonicTime.hpp"
#include "SDK/Metrics/ThrottledSample.hpp"
#include "SDK/Metrics/VariableCounter.hpp"
#include "SDK/SensorLayer/SensorConnection.hpp"
#include "SDK/SensorLayer/SensorDataBatch.hpp"
#include "SDK/Timer/Timer.hpp"

#include "ActivitySummary.hpp"
#include "ActivitySummarySerializer.hpp"
#include "ActivityWriter.hpp"
#include "Commands.hpp"
#include "Cues.hpp"
#include "PacePlan.hpp"
#include "RaceModel.hpp"
#include "RecordSpool.hpp"
#include "Settings.hpp"
#include "TrainingLoad.hpp"
#include "SettingsSerializer.hpp"
#include "Track.hpp"
#include "WristTiltDetector.hpp"
#include "EnergyNow.hpp"   // X Energy's figures for the FIT file (X Energy NOTES "SL3")

class Service : public WristTiltDetector::IListener
{
public:
    explicit Service(SDK::Kernel &kernel);
    virtual ~Service();

    void run();

private:
    // -- Constants ------------------------------------------------------------

    static constexpr uint32_t skBacklightTimeout = 5000u;
    static constexpr uint32_t skSamplePeriod = 1000u;
    static constexpr uint32_t skSampleLatency = 1000u;
    static constexpr uint32_t skBatteryLogPeriodMs = 5u * 60u * 1000u;
    static constexpr float    skFusionSampleRateHz = 100.0f;

    /**
     * @brief How long a race keeps timing after its GUI closes.
     *
     * Jon's call, recorded in NOTES.md 1.2. R2 is Back almost everywhere else
     * in the UI, so the person most likely to leave mid-race is the one
     * fumbling for the split button; saving immediately would end their race on
     * one bad press. After this window with no GUI, the race is saved and the
     * service exits, so nothing leaks and nothing is lost.
     */
    static constexpr uint32_t skGuiGoneGraceMs = 5u * 60u * 1000u;

    /// Heart rate below this is not a heart rate (brief 9.2).
    static constexpr float skHrMinValid = 20.0f;
    static constexpr float skHrMaxValid = 300.0f;

    // -- Infrastructure -------------------------------------------------------

    SDK::Kernel &mKernel;
    bool         mGuiStarted = false;

    /// Monotonic tick when the GUI went away; 0 while it is present.
    uint32_t mGuiGoneAtMs = 0u;

    // -- Settings and persistence ---------------------------------------------

    Settings                  mSettings {};
    bool                      mIsImperial = false;
    bool                      mTimeFormat12h = false;
    SettingsSerializer        mSettingsSerializer;
    ActivitySummary           mSummary {};
    ActivitySummarySerializer mActivitySummarySerializer;
    ActivityWriter            mActivityWriter;

    /// Read in run(), never in the constructor: in the simulator the logger
    /// does not exist yet at construction time (brief 9.4).
    std::unique_ptr<SDK::AppConfig> mConfig;

    // -- Sensors ---------------------------------------------------------------

    SDK::Sensor::Connection mSensorHr;
    SDK::Sensor::Connection mSensorBatteryLevel;
    SDK::Sensor::Connection mSensorBatteryMetrics;
    SDK::Sensor::Connection mSensorWristMotion;
    SDK::Sensor::Connection mSensorFusion;
    bool                    mIsSensorsConnected = false;

    // -- Metrics ----------------------------------------------------------------

    SDK::Metric::MonotonicTime<SDK::Interface::ISystem> mTimeTracker;
    SDK::Metric::VariableCounter                        mHrCounter;
    SDK::Metric::ThrottledSample<float, SDK::Interface::ISystem> mBatterySoc;
    SDK::Metric::ThrottledSample<float, SDK::Interface::ISystem> mBatteryVoltage;

    std::array<uint8_t, CustomMessage::kHrThresholdsCount> mHrThresholds = {};
    uint8_t mHrThresholdCount = 0u;
    HybridXLink::LoadMeter mLoadMeter;   ///< the race's training load (hybridx-link TrainingLoad.hpp)
    uint8_t mHrSource = 0u;       ///< HeartRateEx::Source, for the icon and FIT
    uint8_t mHrOpticalBpm = 0u;   ///< Raw optical bpm, for the FIT series
    uint8_t mHrExternalBpm = 0u;  ///< Raw external bpm, for the FIT series
    uint8_t mHrTrust = 0u;        ///< Latest arbitrated trust level

    // -- The race ----------------------------------------------------------------

    Race::RaceModel mRace;
    Race::PacePlan  mPlan;   ///< Targets for the race in progress; inactive with none
    Track::State    mTrackState = Track::State::INACTIVE;
    Track::Data     mRaceData {};
    std::time_t     mRaceStartUtc = 0;  ///< Wall time of the start, for FIT
    HybridXLink::EnergySession mEnergy; ///< X Energy: Energy at the start and finish, readiness
    bool            mFitOpen = false;   ///< True between start() and stop()

    /// One second of the open segment, held until its distance is known. Only
    /// what the FIT record needs, so the spool is small: 12 bytes against ~28 for
    /// a RecordData.
    struct SpooledRecord {
        uint32_t timestamp = 0u;       ///< UTC
        uint16_t batteryVoltage = 0u;  ///< mV
        uint8_t  flags = 0u;           ///< bit 0 heart rate valid, bit 1 battery valid
        uint8_t  heartRate = 0u;
        uint8_t  hrSource = 0u;
        uint8_t  hrOpticalBpm = 0u;
        uint8_t  hrExternalBpm = 0u;
        uint8_t  batteryLevel = 0u;
    };

    /// Seconds of one segment the spool can hold. A longer segment writes its
    /// oldest seconds with a flat distance instead of losing them. Eight minutes
    /// covers a slow 1 km run and the slowest station in the race data.
    static constexpr uint16_t kSpoolSeconds = 480u;
    using Spool = Race::RecordSpool<SpooledRecord, kSpoolSeconds>;

    /// Allocated once per race (about 6 KB), not per tick, and null when memory
    /// is short, in which case records go straight to the file with the distance
    /// of the segments completed so far.
    std::unique_ptr<Spool> mSpool;

    // -- Wrist tilt ---------------------------------------------------------------

    WristTiltDetector mWristTiltDetector;

    // -- Lifecycle -----------------------------------------------------------------

    void connectSensors();
    void disconnect();
    void onStartGUI();
    void onStopGUI();
    bool hasWorkOutstanding() const;

    // -- Sensor data ----------------------------------------------------------------

    void handleSensorsData(uint16_t handle, SDK::Sensor::DataBatch &data);

    // -- Event handlers --------------------------------------------------------------

    void handleEvent(const CustomMessage::SettingsSave &event);
    void handleEvent(const CustomMessage::RaceStart &event);
    void handleEvent(const CustomMessage::RaceSplit &event);
    void handleUndoSplit();
    void handlePause();
    void handleResume();
    void handleFinishEarly();
    void handleUndoFinish();
    void handleSave();
    void handleDiscard();

    // -- Race control ------------------------------------------------------------------

    void loadConfiguration();
    void sendInitialInfoToGui();
    void sendSettings();
    void startRace(Race::Format format);
    void processRace();
    void publishRaceData();
    void onSegmentOpened();
    void finishRace(bool completed);
    /// Save the race without the GUI: the forced exit and the grace window.
    void bankRace();
    /// Distance of every segment completed so far, in centimetres.
    uint32_t completedDistanceCm() const;
    /// One second of the open segment: into the spool, or straight to the file.
    void recordSecond(const ActivityWriter::RecordData &record);
    /// The open segment just ended: write its seconds with the distance ramped.
    void closeSpoolSegment();
    void writeSpooled(const SpooledRecord &s, uint32_t distanceCm);
    /// Emit the workout and workout_step messages for the race just started.
    void emitRaceWorkout();

    /// Write or delete the activity, then forget the race so another can start.
    void saveRace(bool discard);
    void buildSummary();
    void sendSummary();
    ActivityWriter::RecordData prepareRecordData();
    uint32_t nowMs() const;

    // -- Notifications -------------------------------------------------------------------

    void setCapabilities();
    void requestAccessoryPrepare();
    void requestAccessoryRelease();
    void notifySegment(Race::SegmentType type);
    void notifyNewActivity();
    /// The saved race, for HybridX Streak (hybridx-link/docs/ACTIVITY_LINK.md).
    void writeActivityLink(const ActivityWriter::TrackData& track);
    void sendStreakLine();   ///< the Streak line, after a save (hybridx-link StreakNow)
    HybridXLink::EnergyFigures readEnergy();   ///< X Energy's file, as it stands now
    void backlightOn(uint32_t timeoutMs = skBacklightTimeout);
    void playBuzzerPattern(uint16_t beepMs, uint8_t count = 1u, uint16_t silenceMs = 100u,
                           uint16_t pitchHz = 0u);
    void playCue(const Race::Cues::Cue &cue);
    /// Whether each pace mode can be used for each format, from the last saved race.
    void fillPaceStatus(uint8_t (&out)[Race::kFormatCount][Race::kPaceModeCount]) const;
    void playVibroPattern(SDK::Message::RequestVibroPlay::Effect effect, uint8_t count = 1u,
                          uint16_t silenceMs = 100u);

    // -- WristTilt callback ------------------------------------------------------------------

    void onWristTilt(uint32_t timestampMs) override;
};

#endif  // SERVICE_HPP
