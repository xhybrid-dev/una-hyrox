#ifndef SERVICE_HPP
#define SERVICE_HPP

#include <ctime>   // std::time_t (mLastCalibUtc, startTrack, ...)

#include "SDK/Kernel/Kernel.hpp"
#include "SDK/SensorLayer/SensorConnection.hpp"
#include "SDK/SensorLayer/SensorDataBatch.hpp"
#include "SDK/TrackMap/TrackMapBuilder.hpp"
#include "SDK/Metrics/MonotonicTime.hpp"
#include "SDK/Metrics/MonotonicCounter.hpp"
#include "SDK/Metrics/VariableCounter.hpp"
#include "SDK/Metrics/SpeedSmoother.hpp"
#include "SDK/Metrics/GpsSpeedFilter.hpp"   // HybridX Trail: the corrected speed Run uses, for the VO2 windows
#include "Vo2Window.hpp"
#include "Vo2WindowFile.hpp"
#include "TrainingLoad.hpp"   // HybridX Trail: the run's training load
#include "SDK/Metrics/DeltaCounter.hpp"
#include "SDK/Metrics/ThrottledSample.hpp"
#include "SDK/Filters/SimpleLPF.hpp"

#include "SDK/Calibration/OutdoorStrideCalibrator.hpp"

#include "SettingsSerializer.hpp"
#include "ActivitySummarySerializer.hpp"
#include "ActivityWriter.hpp"
#include "Commands.hpp"
#include "WristTiltDetector.hpp"
#include "Navigator.hpp"
#include "EnergyNow.hpp"   // X Energy's figures for the FIT file (X Energy NOTES "SL3")

class Service : public WristTiltDetector::IListener
{
public:
    Service(SDK::Kernel &kernel);

    virtual ~Service();

    void run();

private:
    // -- Constants ------------------------------------------------------------

    static constexpr uint32_t skBacklightTimeout     = 5000;
    static constexpr uint32_t skSamplePeriod         = 1000;
    static constexpr uint32_t skSampleLatency        = 1000;
    // HybridX Trail's compass: as the probe read it (Tools/Probe), 5 Hz.
    static constexpr float    skCompassPeriod        = 200.0f;
    static constexpr uint32_t skCompassLatency       = 1000;
    static constexpr uint32_t skCompassMaxAgeMs      = 3000;

    static constexpr float    skMapDistanceThreshold = 10.0f; // meters
    static constexpr uint32_t skMapMaxPoints         = 70;

    static constexpr uint32_t skBatteryLogPeriodMs   = 5 * 60 * 1000;
    static constexpr float    skFusionSampleRateHz   = 100.0f;

    /// Window, in 1 Hz track ticks, over which the live pace / speed readout is
    /// averaged. Ten seconds cuts the GPS speed noise to about a third -- enough
    /// to hold a target pace by -- while still tracking a real change of effort
    /// fast enough to be useful inside an interval repeat.
    static constexpr std::size_t skPaceSmoothingTicks = 10;

    // -- Infrastructure -------------------------------------------------------

    SDK::Kernel&          mKernel;
    bool                  mGuiStarted;

    // -- Settings & persistence -----------------------------------------------

    Settings                  mSettings;
    bool                      mIsImperial = false;
    bool                      mTimeFormat12h = false;
    SettingsSerializer        mSettingsSerializer;
    ActivitySummary           mSummary;
    ActivitySummarySerializer mActivitySummarySerializer;
    ActivityWriter            mActivityWriter;
    SDK::TrackMapBuilder      mTrackMapBuilder;

    // -- Sensors --------------------------------------------------------------

    SDK::Sensor::Connection mSensorGpsLocation;
    SDK::Sensor::Connection mSensorGpsSpeed;
    SDK::Sensor::Connection mSensorGpsDistance;
    SDK::Sensor::Connection mSensorPressure;
    SDK::Sensor::Connection mSensorHr;
    SDK::Sensor::Connection mSensorBatteryLevel;
    SDK::Sensor::Connection mSensorBatteryMetrics;
    SDK::Sensor::Connection mSensorWristMotion;
    SDK::Sensor::Connection mSensorFusion;
    SDK::Sensor::Connection mSensorRunningCadence;
    SDK::Sensor::Connection mSensorGrade;
    SDK::Sensor::Connection mSensorMag;     ///< HybridX Trail: the compass, with a route loaded
    SDK::Sensor::Connection mSensorAccel;   ///< and gravity, to level it
    bool                    mIsSensorsConnected = false;
    bool                    mHaveAccel     = false;
    float                   mAccel[3]      = {};
    bool                    mCompassValid  = false;
    float                   mCompassDeg    = 0.0f;
    uint32_t                mCompassAtMs   = 0;

    struct {
        float cadenceSpm      = 0.0f;
        bool  cadenceValid    = false;
    } mRunningCadence{};

    // -- Outdoor stride calibration inputs (latched per stream) ---------
    struct {
        float gradePct        = 0.0f;
        bool  gradeValid      = false;
    } mGradeData{};
    float       mGpsSpeedMs       = 0.0f; ///< Latest raw GPS speed (instantaneous source).
    bool        mGpsPosFresh      = false; ///< A position sample arrived since the last track tick (the VO2 speed filter).
    bool        mGpsSpeedValid    = false;
    bool        mGpsSpeedFresh    = false; ///< A speed sample arrived since the last track tick.
    bool        mGpsDeadReckoning = false;
    std::time_t mLastCalibUtc     = 0;   ///< For per-tick delta_t.

    // -- Metrics --------------------------------------------------------------

    SDK::Metric::MonotonicTime<SDK::Interface::ISystem> mTimeTracker;
    SDK::Metric::MonotonicCounter<std::time_t>          mTimeCounter;
    SDK::Metric::MonotonicCounter<float>                mDistanceCounter;
    SDK::Metric::VariableCounter                        mSpeedCounter;
    /// Smooths the GPS speed for the live pace / speed readout only; the FIT
    /// record series and the maxima stay on the unsmoothed samples in
    /// mSpeedCounter. The averages are not involved either way -- they come
    /// from the distance and time totals, not from a mean of these samples.
    SDK::Metric::SpeedSmoother<skPaceSmoothingTicks>    mSpeedSmoother;
    SDK::Metric::VariableCounter                        mHrCounter;
    uint8_t                                             mHrSource = 0;      ///< Latest HR source (HeartRateEx::Source) for the icon + FIT hr_source.
    uint8_t                                             mHrOpticalBpm = 0;  ///< Latest raw optical (PPG) bpm, for the FIT hr_optical series.
    uint8_t                                             mHrExternalBpm = 0; ///< Latest raw external (strap) bpm, for the FIT hr_external series.
    SDK::Filter::SimpleLPF                              mAltitudeFilter;
    SDK::Metric::DeltaCounter                           mAltitudeCounter;

    // Battery SoC and voltage are sampled independently;
    // a FIT record is written only when both are due.
    SDK::Metric::ThrottledSample<float, SDK::Interface::ISystem> mBatterySoc;     ///< State of charge, percent
    SDK::Metric::ThrottledSample<float, SDK::Interface::ISystem> mBatteryVoltage; ///< Voltage, volts

    // -- GPS state ------------------------------------------------------------

    struct {
        bool     fix;       // Actual GPS fix
        float    latitude;  // degrees
        float    longitude; // degrees
        float    altitude;  // meters
        uint32_t timestamp; // ms

        void reset()
        {
            fix       = false;
            latitude  = 0.0f;
            longitude = 0.0f;
            altitude  = 0.0f;
            timestamp = 0;
        }
    } mGps{};

    float mSeaLevelPressure = 0.0f; // Pa

    // -- HybridX Trail: VO2 windows for HybridX Run (docs/NOTES.md "Run link") ----
    // The same window records and the same corrected speed as Run's own, written
    // as a file in the shared folder when a run is saved; Run counts it when it
    // next opens. Trail judges nothing and shows nothing of it.
    static constexpr std::size_t skVo2SpeedSmoothTicks = 2;    // = Run's geometry
    static constexpr std::size_t skVo2SpeedScaleTau    = 180;
    static constexpr std::size_t skVo2SpeedChordTicks  = 2;
    void startVo2(std::time_t utc);
    void feedVo2();
    void saveVo2Windows();
    // -- HybridX Trail: the activity link (docs/NOTES.md "Activity link") ----------
    // Each saved run, in ../SharedData/HybridX/act_trail.json, for HybridX Streak.
    void writeActivityLink(const ActivityWriter::TrackData& track);
    void sendStreakLine();   ///< the Streak line, after a save (hybridx-link StreakNow)
    HybridXLink::EnergyFigures readEnergy();   ///< X Energy's file, as it stands now
    std::time_t            mStartUtc       = 0;   ///< the run's start, UTC: the one the .fit is named from
    SDK::Metric::GpsSpeedFilter<skVo2SpeedSmoothTicks,
                                skVo2SpeedScaleTau,
                                skVo2SpeedChordTicks>   mVo2Speed;     ///< ticked beside mSpeedSmoother; only the VO2 feed reads it
    RunVo2::WindowBuilder  mVo2Builder;
    HybridXLink::LoadMeter mLoadMeter;   ///< the run's training load (hybridx-link TrainingLoad.hpp)
    HybridXLink::EnergySession mEnergy;  ///< X Energy: Energy at the start and end, readiness
    uint8_t                mHrThresholds[CustomMessage::kHrThresholdsCount] = {95, 114, 133, 152, 171, 190};
    RunVo2::WindowRecord   mVo2Windows[RunVo2::kWindowFileMaxWindows] = {};   ///< this run's candidate windows, the first ones
    uint16_t               mVo2WindowCount = 0;
    uint32_t               mVo2RunId       = 0;   ///< the run's start, UTC seconds
    uint32_t               mVo2HrLastMs    = 0;   ///< getTimeMs() of the latest HR, GPS speed and grade samples
    uint32_t               mVo2SpeedLastMs = 0;
    uint32_t               mVo2GradeLastMs = 0;
    bool                   mVo2HrSeen      = false;
    bool                   mVo2SpeedSeen   = false;
    bool                   mVo2GradeSeen   = false;

    // -- Track state ----------------------------------------------------------

    enum class LapDivSource {
        OFF = 0,
        DISTANCE,
        TIME,
    };

    LapDivSource mLapDivSource        = LapDivSource::OFF;
    Track::State mTrackState          = Track::State::INACTIVE;
    bool         mPreviousGpsFixState = false;
    bool         mGpsInitialConnectFailed = false;  ///< GPS_LOCATION subscribe lost the startup ack race; the retry logs the recovery.
    bool         mGpsWanted = false;                 ///< GPS_LOCATION should stay connected (pre-activity + active track); cleared in disconnect() so the retry never re-wakes the GNSS post-activity.
    bool         mSessionNotEmpty     = false;
    bool         mLapNotEmpty         = false;
    Track::Data  mTrackData{};

    // -- Interval training state ----------------------------------------------

    bool        mIntervalsMode        = false;
    bool        mIntervalsCompleted   = false; ///< Set after workout completed; blocks further phase processing
    std::time_t mPhaseStartActiveSec  = 0;     ///< mTimeCounter.getValueActive() at phase start
    float       mPhaseStartActiveDist = 0.0f;  ///< mDistanceCounter.getValueActive() at phase start

    /// Maps interval phases to workout_step message_index values for the FIT
    /// workout description (0xFFFF = no associated step).
    struct IntervalsStepMap {
        bool     valid       = false;
        uint16_t warmUpIdx   = 0xFFFF;
        uint16_t runIdx      = 0xFFFF;
        uint16_t restIdx     = 0xFFFF;
        uint16_t finalRunIdx = 0xFFFF; ///< last RUN step when the final rest is skipped
        uint16_t coolDownIdx = 0xFFFF;
    };
    IntervalsStepMap mIntervalsStepMap;

    // -- Wrist tilt -----------------------------------------------------------

    WristTiltDetector mWristTiltDetector;

    // -- Outdoor stride calibrator ---------------------------------------

    SDK::Calibration::OutdoorStrideCalibrator mCalibrator;

    // -- HybridX Trail: routes ------------------------------------------------

    /// In static storage (Service.cpp): 26 KB, far past the 10 KB stack this
    /// object lives on.
    Trail::Navigator& mNav;
    float             mGpsPrecisionM   = 0.0f;   ///< the latest fix's own precision estimate
    uint32_t          mNavFixTimestamp = 0;      ///< the GPS timestamp last fed to mNav
    char              mAppFolder[24]   = {};     ///< this app's folder in Apps/, for the route list

    // -- Lifecycle ------------------------------------------------------------

    void connectGps();
    void connectSensors(); // All except GPS
    void disconnect();
    void onStartGUI();
    void onStopGUI();

    // -- Sensor data dispatch -------------------------------------------------

    void handleSensorsData(uint16_t handle, SDK::Sensor::DataBatch& data);

    // -- Event handlers -------------------------------------------------------

    void handleEvent(const CustomMessage::TrackStart& event);
    void handleEvent(const CustomMessage::TrackStop& event);
    void handleEvent(const CustomMessage::SettingsSave& event);
    void handleEvent(const CustomMessage::TrackPause& event);
    void handleEvent(const CustomMessage::TrackResume& event);
    void handleEvent(const CustomMessage::ManualLap& event);
    void handleEvent(const CustomMessage::IntervalsNextPhase& event);
    void handleEvent(const CustomMessage::RouteSelect& event);
    void handleEvent(const CustomMessage::RouteRescan& event);

    // -- Track control --------------------------------------------------------

    void sendInitialInfoToGui();
    void startTrack(std::time_t utc);
    void processTrack();
    void saveLap(float autoLapDistanceM = 0.0f);
    void stopTrack(bool discard);
    void pauseTrack(bool pause);
    void buildPartialSummary();
    ActivityWriter::RecordData prepareRecordData();
    LapDivSource getLapDivSource();

    // -- Interval training ----------------------------------------------------

    void startIntervalsPhase(Track::IntervalsPhase phase);
    void advanceIntervalsPhase(bool manual = false);
    void processIntervals();
    void onIntervalsPhaseChange(bool alert, bool manual);

    /// Build the workout_step list from the intervals config, emit the workout /
    /// workout_step messages, and populate mIntervalsStepMap for lap referencing.
    void emitIntervalsWorkout();
    /// workout_step message_index for the current interval phase (0xFFFF = none).
    uint16_t intervalsWktStepIndex() const;

    // -- HybridX Trail: navigation -------------------------------------------

    void sendRoutes();
    void sendRoute();
    /// Work out this app's folder name (mAppFolder), once at start.
    void findAppFolder();
    void processNav();
    void notifyNav(Trail::OffCourse::Event event);
    void notifyTurn(int16_t angleDeg);

    // -- Notifications --------------------------------------------------------

    void setCapabilities();
    void requestAccessoryPrepare();   // opt in to external HR (pre-warm at GUI start)
    void requestAccessoryRelease();
    void notifyFirstFix();
    void notifyLapEnd();
    void notifyNewActivity();
    void backlightOn(uint32_t timeoutMs = skBacklightTimeout);
    void playBuzzerPattern(uint16_t beepMs, uint8_t count = 1, uint16_t silenceMs = 100);
    void playVibroPattern(SDK::Message::RequestVibroPlay::Effect effect, uint8_t count = 1, uint16_t silenceMs = 100);

    // -- WristTilt callback ---------------------------------------------------

    virtual void onWristTilt(uint32_t timestampMs) override;
};

#endif // SERVICE_HPP
