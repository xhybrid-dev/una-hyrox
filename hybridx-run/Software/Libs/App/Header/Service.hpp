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
#include "SDK/Metrics/GpsSpeedFilter.hpp"
#include "SDK/Metrics/DeltaCounter.hpp"
#include "SDK/Metrics/ThrottledSample.hpp"
#include "SDK/Filters/SimpleLPF.hpp"

#include "SDK/Calibration/OutdoorStrideCalibrator.hpp"
#include "SDK/Calibration/CadenceStrideModel.hpp"      // HybridX Run: treadmill mode
#include "SDK/Calibration/TreadmillSpeedEstimator.hpp"

#include "SDK/Fit/FitWorkoutReader.hpp"
#include "SDK/Workout/Intervals.hpp"
#include "SDK/Workout/ScheduleState.hpp"
#include "SDK/Workout/TargetGauge.hpp"
#include "SDK/Workout/WorkoutAlerts.hpp"
#include "SDK/Workout/WorkoutEngine.hpp"
#include "SDK/Workout/WorkoutLibrary.hpp"
#include "SDK/Workout/WorkoutProgram.hpp"

#include "SettingsSerializer.hpp"
#include "ActivitySummarySerializer.hpp"
#include "ActivityWriter.hpp"
#include "Commands.hpp"
#include "WristTiltDetector.hpp"

// HybridX Run: the VO2max estimate.
#include <memory>

#include "SDK/AppConfig/AppConfig.hpp"
#include "SDK/Interfaces/IFileSystem.hpp"
#include "SDK/Messages/MessageGuard.hpp"

#include "FormStats.hpp"
#include "RunStats.hpp"
#include "Bests.hpp"
#include "JournalFile.hpp"
#include "RunJournal.hpp"
#include "Vo2History.hpp"
#include "Vo2Log.hpp"
#include "Vo2Profile.hpp"
#include "Vo2Run.hpp"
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

    static constexpr float    skMapDistanceThreshold = 10.0f; // meters
    static constexpr uint32_t skMapMaxPoints         = 70;

    static constexpr uint32_t skBatteryLogPeriodMs   = 5 * 60 * 1000;
    static constexpr float    skFusionSampleRateHz   = 100.0f;

    /// Geometry of the live-speed filter, in 1 Hz track ticks. The receiver
    /// already averages its speed over 10 s, so the window only bridges a tick
    /// that brings no sample; a longer one would average twice and add lag.
    /// The position chord is 2 s, 5-8 m at running pace: a longer one cuts the
    /// corners of the path and reads the scale low.
    static constexpr std::size_t skSpeedSmoothTicks = 2;
    static constexpr std::size_t skSpeedScaleTau    = 180;
    static constexpr std::size_t skSpeedChordTicks  = 2;

    /// Laps reserved in the summary for a run, plus one per workout step up
    /// to skMaxWorkoutLapReserve, so that a workout's laps do not reallocate
    /// the list mid-run.
    static constexpr std::size_t skLapReserve           = 10;
    static constexpr std::size_t skMaxWorkoutLapReserve = 128;

    /// The lead-in's beep each second near the end of a step: shorter than
    /// the step-change alert's, so the countdown and the change sound apart.
    static constexpr uint16_t skLeadInBeepMs = 80;

    /// The gauge arc's outer thirds: 30 s/km beyond a pace band, 15 bpm
    /// beyond a heart-rate band.
    static constexpr float skArcMarginSecPerKm = 30.0f;
    static constexpr float skArcMarginBpm      = 15.0f;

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
    SDK::Sensor::Connection mSensorHrMetrics;   ///< HybridX Run: daily resting HR
    bool                    mIsSensorsConnected = false;

    struct {
        float cadenceSpm      = 0.0f;
        bool  cadenceValid    = false;
    } mRunningCadence{};
    // HybridX Run: running form. The cadence sensor has no timestamp of its own, so the
    // arrival of the last sample is stamped here and a stalled sensor stops counting.
    bool                    mCadenceSeen   = false;
    uint32_t                mCadenceLastMs = 0;
    bool                    mFormCadenceOk = false;   ///< this tick: a valid, fresh cadence
    bool                    mFormStepOk    = false;   ///< this tick: and a step length in the SDK's gate
    float                   mFormStepM     = 0.0f;
    RunVo2::FormStats       mForm;                    ///< the run's and the lap's averages
    /// The run detail page's numbers (about 4 KB, so on the heap, made when a track starts and
    /// freed when it ends). Null if there was no memory: the page then shows nothing.
    std::unique_ptr<RunVo2::RunStats> mRunStats;
    /// This run's windows as built, for its Runs/ file (re-scoring); allocated at the start of a
    /// GPS run, never in the 1 Hz path.
    std::unique_ptr<RunVo2::WindowRecord[]> mRunWin;
    uint16_t mRunWinCount = 0;

    // -- Outdoor stride calibration inputs (latched per stream) ---------
    struct {
        float gradePct        = 0.0f;
        bool  gradeValid      = false;
    } mGradeData{};
    float       mGpsSpeedMs       = 0.0f; ///< Latest raw GPS speed (instantaneous source).
    bool        mGpsSpeedValid    = false;
    bool        mGpsSpeedFresh    = false; ///< A speed sample arrived since the last track tick.
    float       mGpsSpeedPeakMs   = 0.0f;  ///< Highest valid speed sample since the last track tick.
    bool        mGpsPosFresh      = false; ///< A position sample arrived since the last track tick.
    bool        mGpsDeadReckoning = false;
    std::time_t mLastCalibUtc     = 0;   ///< For per-tick delta_t.

    // -- Metrics --------------------------------------------------------------

    SDK::Metric::MonotonicTime<SDK::Interface::ISystem> mTimeTracker;
    SDK::Metric::MonotonicCounter<std::time_t>          mTimeCounter;
    SDK::Metric::MonotonicCounter<float>                mDistanceCounter;
    SDK::Metric::VariableCounter                        mSpeedCounter;
    /// Corrects the receiver's Doppler speed against the distance its own
    /// position track covers, and smooths it. This is the single source for
    /// everything derived from GPS speed -- the readout, the FIT record series,
    /// the maxima, the implied step length and the stride calibrator -- so that
    /// none of them inherit the receiver's environment-dependent under-read.
    /// The averages are not involved either way: they come from the distance and
    /// time totals, not from a mean of these samples.
    SDK::Metric::GpsSpeedFilter<skSpeedSmoothTicks,
                                skSpeedScaleTau,
                                skSpeedChordTicks>      mSpeedFilter;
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
    uint16_t     mLastLoad            = 0;      ///< HybridX Run: the run's training load (0: none)
    HybridXLink::EnergySession mEnergy;         ///< X Energy: Energy at the start and end, readiness
    std::time_t  mStartUtc            = 0;      ///< The start startTrack was given: the activity file's name is made from it.
    bool         mLapNotEmpty         = false;
    uint32_t     mLapCarryMs          = 0;      ///< Time the last lap handed to this one.

    // -- Resume later ---------------------------------------------------------

    bool        mReplaying      = false;   ///< a parked run is being replayed: the sensors, GUI, buzzer and clock are the journal's
    uint32_t    mReplayMs       = 0;       ///< the journal's clock for the record being applied
    uint32_t    mReplayDone     = 0;       ///< records applied, for the log
    bool        mParked         = false;   ///< a run was parked when the app opened
    RunVo2::Journal::Header mParkedHeader{};
    float       mDistOffset     = 0.0f;    ///< added to the kernel's distance: its odometer may restart on a new subscription
    bool        mDistRebase     = false;   ///< the next live distance sample sets mDistOffset
    float       mDistFed        = 0.0f;    ///< the last distance given to the counter
    std::time_t mJournalFlushUtc = 0;
    Track::Data  mTrackData{};

    // -- Interval training state ----------------------------------------------

    bool mIntervalsMode      = false;
    bool mIntervalsCompleted = false; ///< Set after workout completed; blocks further phase processing

    /// The intervals settings as a workout program, which mEngine runs step
    /// by step. The program is about 15 KB: the Service is statically
    /// allocated, never on a stack.
    SDK::Workout::IntervalsSpec   mIntervalsSpec;
    SDK::Workout::IntervalsLayout mIntervalsLayout;
    SDK::Workout::Program         mProgram;
    SDK::Workout::Engine          mEngine;
    SDK::Workout::LeadInAlert     mLeadIn;

    // -- Wrist tilt -----------------------------------------------------------

    WristTiltDetector mWristTiltDetector;

    // -- Outdoor stride calibrator ---------------------------------------

    SDK::Calibration::OutdoorStrideCalibrator mCalibrator;

    // -- HybridX Run: treadmill mode (docs/NOTES.md "Treadmill") -------------
    // The SDK's method, as its Treadmill example: cadence -> stride (from the shared outdoor
    // stride table, plus a treadmill correction learned in this app's folder) -> speed and
    // distance; after Save the athlete may enter the console's distance, which corrects the
    // session and teaches the correction. No GPS, no VO2max.
    SDK::Calibration::CadenceStrideModel      mTreadModel;
    SDK::Calibration::TreadmillSpeedEstimator mTreadEstimator;
    float        mHeightM          = 1.70f;   ///< the UNA profile's height, for the stride before any calibration
    bool         mTreadmill        = false;   ///< this track is a treadmill run (latched at start)
    bool         mAwaitingDistance = false;   ///< saved up to its session; waiting for the console's distance
    std::time_t  mLastTreadUtc     = 0;
    float        mTreadEstimateM   = 0.0f;    ///< the distance worked out from cadence, at the stop
    float        mTreadSteps[SDK::Calibration::StrideLut::kBinCount] {};   ///< steps per cadence bin, for the learning
    ActivityWriter::TrackData mPendingTrack {};   ///< the session, held until the distance is known

    RunVo2::Bests mBests;   ///< HybridX Run: personal bests across runs (docs/NOTES.md "Personal bests")

    // HybridX Run: the VO2max estimate (docs/NOTES.md).
    RunVo2::Vo2Run         mVo2Run;
    RunVo2::Vo2History     mVo2History;
    RunVo2::ProfileInput   mVo2Input;          ///< from app_config.json, plus the watch's resting HR
    CustomMessage::Vo2Info mVo2Info;
    std::unique_ptr<SDK::AppConfig> mConfig;   ///< app_config.json, kept for write-back (R5)
    bool                   mVo2TuningLog = true;

    // The tuning log (R5): one CSV per run in Logs/, open while the track is.
    std::unique_ptr<SDK::Interface::IFile> mVo2LogFile;
    char                   mVo2LogLine[RunVo2::Log::kMaxLineBytes] = {};
    uint32_t               mHrLastMs    = 0;   ///< getTimeMs() of the latest HR sample
    uint32_t               mSpeedLastMs = 0;   ///< getTimeMs() of the latest GPS speed sample
    uint32_t               mGradeLastMs = 0;   ///< getTimeMs() of the latest grade sample
    bool                   mHrSeen      = false;
    bool                   mSpeedSeen   = false;
    bool                   mGradeSeen   = false;

    // -- Structured workouts --------------------------------------------------

    /// The workout files, listed when the GUI starts and no run is going
    /// (about 10 KB). A run reads its workout into mProgram, and so do the
    /// list and the details screen, which only happen before a run.
    SDK::Workout::Library        mLibrary;
    SDK::Fit::FitWorkoutReader   mReader;
    SDK::Workout::ScheduleState  mSchedule;
    RunVo2::JournalFile          mJournal;   ///< Resume later: the parked run's files

    bool              mWorkoutMode       = false; ///< A structured workout is running.
    int16_t           mWorkoutRequested  = CustomMessage::TrackStart::kNoWorkout;
    bool              mWorkoutReachedEnd = false; ///< Completion reached; ending early after it still counts.
    SDK::Workout::Ymd mWorkoutDate       = 0;     ///< The running workout's planned day, 0 if not scheduled.
    char              mWorkoutFile[SDK::Workout::Library::kFileBytes] = {};

    SDK::Workout::SpeedGauge     mSpeedGauge;
    SDK::Workout::GpsCatchUp     mGpsCatchUp;  ///< Holds the speed gauge off until the distance catches up.
    SDK::Workout::HeartRateGauge mHrGauge;
    SDK::Workout::ZoneAlerts     mZoneAlerts;
    /// A zone alert's second playing, until it is sent; see playAlertTwice().
    const SDK::Message::RequestBuzzerPlay::Note* mAlertRepeat        = nullptr;
    uint8_t                                      mAlertRepeatCount   = 0;
    uint32_t                                     mAlertRepeatFromMs  = 0;
    uint32_t                                     mAlertRepeatAfterMs = 0;
    float                        mBandLow  = 0.0f; ///< The step's target band, m/s or bpm.
    float                        mBandHigh = 0.0f;

    /// HR zone thresholds from the system settings; the last is maximum HR.
    uint8_t mHrThresholds[CustomMessage::kHrThresholdsCount] = {};

    // -- Lifecycle ------------------------------------------------------------

    // HybridX Run
    void loadVo2();
    void ingestSharedRuns(RunVo2::RunSource src);   ///< runs Trail (L2) or X Training (its TP4) left in the shared folder
    // Re-scoring (NOTES, "VO2max switched on"): each kept run's windows in Runs/<utc>.json.
    void rescoreIfNeeded();      ///< when the entered numbers or the method changed
    void writeRunFile(uint32_t utc, const char* text, size_t len);
    void pruneRunFiles(const uint32_t* before, uint8_t count);   ///< delete runs that left the history
    uint8_t historyUtcs(uint32_t* out) const;                    ///< the kept runs' times, for pruneRunFiles
    void saveVo2Files();         ///< vo2.json and the public vo2max.json
    void feedVo2();
    void finishVo2(std::time_t endUtc);
    void writeSharedVo2();
    void sendRunStats();         ///< the run detail page's numbers to the GUI (start, pause, save)
    void updateForm();           ///< cadence and step length for this tick: screen, record and averages
    void writeActivityLink(const ActivityWriter::TrackData& track);   ///< the saved run, for Streak (hybridx-link)
    bool closeActivity(const ActivityWriter::TrackData& track);       ///< finish the .fit, tell the watch and Streak
    void sendStreakLine();                                            ///< the Streak line, after a save
    HybridXLink::EnergyFigures readEnergy();                          ///< X Energy's file, as it stands now
    void handleEvent(const CustomMessage::TreadmillDistance& event);  ///< HybridX Run: the console's distance
    void finishTreadmill(float metres);                               ///< 0 keeps the estimate
    void loadBests();                                                 ///< HybridX Run: bests.json, at start
    void updateBests(uint32_t runUtc);                                ///< offer the saved run's splits
    void sendBests(uint8_t newMask);
    void sendVo2Info();
    void fillVo2Page();
    void handleEvent(const CustomMessage::Vo2ProfileSave& event);
    void openVo2Log(std::time_t startUtc);
    void writeVo2Log(size_t len);
    void closeVo2Log(bool remove);

    // -- Resume later (docs/NOTES.md, "Resume later") ---------------------------

    /// A message to the GUI; none while a parked run replays (the replay is silent and quick).
    template<typename M, typename... Args>
    void sendGui(Args&&... args)
    {
        if (!mReplaying) {
            SDK::send_msg<M>(mKernel, static_cast<Args&&>(args)...);
        }
    }

    /// The watch's millisecond clock; while a parked run replays, the journal's.
    uint32_t nowMs() const { return mReplaying ? mReplayMs : mKernel.sys.getTimeMs(); }

    /// What each sensor sample does to the run: the live handler and the replay both come here.
    void applyLoc(bool fix, float lat, float lon, float alt, uint32_t ts);
    void applySpeed(float mps, bool valid, bool deadReckoning);
    void applyGrade(float pct, bool valid);
    void applyDist(float metres, uint32_t ts);
    void applyPressure(float pressure, float p0);
    void applyHr(float bpm, float trust, uint8_t src, uint8_t opt, uint8_t ext);
    void applyCadence(float spm, bool valid);
    void applyBattery(float soc);
    void applyBatteryVoltage(float volts);

    /// Journal one record of the live run (nothing while replaying: the replay rewrites its own).
    void journal(RunVo2::Journal::Type type, std::time_t utc = 0, float f0 = 0.0f, float f1 = 0.0f,
                 float f2 = 0.0f, uint8_t b0 = 0, uint8_t b1 = 0, uint8_t b2 = 0);
    void parkTrack();                    ///< Resume later: keep the run, no .fit, and leave
    void checkParked();                  ///< at start: is a run parked?
    void sendParkedInfo();               ///< ... and the GUI is asked what to do with it
    void handleEvent(const CustomMessage::ParkedRunAnswer& event);
    void beginReplay();
    void replaySlice();                  ///< a few hundred records of the replay, between messages
    void endReplay(bool completed);
    void applyEvent(const RunVo2::Journal::Event& e);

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
    void handleEvent(const CustomMessage::WorkoutDetailsRequest& event);
    void handleEvent(const CustomMessage::WorkoutEnd& event);

    // -- Track control --------------------------------------------------------

    void sendInitialInfoToGui();
    void startTrack(std::time_t utc);
    void processTrack();

    /// What ended a lap, and the workout step it was, for the FIT lap.
    struct LapEnd {
        SDK::Fit::LapTrigger trigger      = SDK::Fit::LapTrigger::Manual;
        uint16_t             wktStepIndex = SDK::Fit::kMessageIndexInvalid;
        SDK::Fit::Intensity  intensity    = SDK::Fit::Intensity::Invalid;
        /// A workout step that ran out (ranOut) ended between two ticks.
        /// carryMs is the time counted beyond its end, for the next lap; stepM
        /// is the distance it covered, the rest of the lap's counted distance
        /// going to the next lap.
        bool                 ranOut       = false;
        uint32_t             carryMs      = 0;
        float                stepM        = 0.0f;
    };
    void saveLap(const LapEnd& end, float autoLapDistanceM = 0.0f);
    void stopTrack(bool discard);
    void pauseTrack(bool pause);
    void buildPartialSummary();
    ActivityWriter::RecordData prepareRecordData();
    LapDivSource getLapDivSource();

    // -- Interval training ----------------------------------------------------

    /// Build the program from the intervals settings and start it.
    void startIntervals();
    /// R2: end the current interval phase or workout step and start the next.
    void nextStep();
    void processIntervals();
    /// A step ended (@p how says why): close its lap, and alert.
    void onIntervalsStepEnded(SDK::Workout::Engine::Change how);
    /// Refresh mTrackData.intervals from the engine's current step.
    void updateIntervalsData();
    void notifyStepChange();
    Track::IntervalsPhase intervalsPhase(uint16_t step) const;

    /// The lap for workout step @p step, ended by @p trigger.
    LapEnd workoutLap(uint16_t step, SDK::Fit::LapTrigger trigger) const;
    /// The lap for the step the engine has just ended, from where it ended.
    LapEnd endedStepLap(SDK::Workout::Engine::Change how) const;
    /// What ended step @p step, as the engine reported it.
    SDK::Fit::LapTrigger lapTrigger(SDK::Workout::Engine::Change how, uint16_t step) const;

    // -- Structured workouts --------------------------------------------------

    /// List the workouts, unless a run is going.
    void scanWorkouts();
    /// Send the list, with today's workout unless it was completed.
    void sendWorkoutList();
    /// Read entry @p index of the list into mProgram.
    bool readWorkout(uint16_t index);
    bool startWorkout(uint16_t index);
    void processWorkout();
    void onWorkoutStepEnded(SDK::Workout::Engine::Change how);
    /// Set the gauges and alerts up for the engine's current step.
    void startWorkoutStep();
    void endWorkout();
    void sendWorkoutData();
    void sendWorkoutSteps();
    void sendWorkoutStep(const SDK::Workout::Step* step, bool next);
    void playZoneAlert(SDK::Workout::ZoneAlerts::Alert alert);
    void playAlertTwice(const SDK::Message::RequestBuzzerPlay::Note notes[], uint8_t count);
    void sendAlertRepeat();
    /// The zone of the current step's target, Unknown with none.
    SDK::Workout::Zone targetZone() const;
    /// A heart-rate target as a bpm band, from the watch's HR thresholds.
    bool hrBand(const SDK::Workout::Step& step, float& low, float& high) const;
    bool hasTrustedHr() const;
    /// The watch's local date, or 0 if its clock is not set.
    SDK::Workout::Ymd localDate();

    /// The run's active time and distance, as the workout engine counts them.
    uint32_t activeTimeMs() const;
    uint32_t activeDistanceCm() const;

    // -- Notifications --------------------------------------------------------

    void setCapabilities();
    void requestAccessoryPrepare();   // opt in to external HR (pre-warm at GUI start)
    void requestAccessoryRelease();
    void notifyFirstFix();
    void notifyLapEnd();
    void notifyNewActivity();
    void backlightOn(uint32_t timeoutMs = skBacklightTimeout);
    void playBuzzerPattern(uint16_t beepMs, uint8_t count = 1, uint16_t silenceMs = 100, uint8_t volume = 100);
    void playBuzzerNotes(const SDK::Message::RequestBuzzerPlay::Note notes[], uint8_t count);
    void playVibroPattern(SDK::Message::RequestVibroPlay::Effect effect, uint8_t count = 1, uint16_t silenceMs = 100);

    // -- WristTilt callback ---------------------------------------------------

    virtual void onWristTilt(uint32_t timestampMs) override;
};

#endif // SERVICE_HPP
