
#include "Service.hpp"

#include <algorithm>
#include <ctime>
#include <cmath>
#include <memory>
#include <new>
#include <cstring>
#include <cstdio>
#include <utility>

#include "Settings.hpp"
#include "ActivitySummary.hpp"
#include "Track.hpp"
#include "SDK/Tools/FirmwareVersion.hpp"
#include "SDK/Messages/SensorLayerMessages.hpp"
#include "SDK/Messages/AccessoryMessages.hpp"
#include "SDK/Messages/MessageGuard.hpp"
#include "SDK/Utils/Utils.hpp"
#include "SDK/Timer/Timer.hpp"

#include "SDK/SensorLayer/DataParsers/SensorDataParserGpsLocation.hpp"
#include "SDK/SensorLayer/DataParsers/SensorDataParserGpsSpeed.hpp"
#include "SDK/SensorLayer/DataParsers/SensorDataParserGpsDistance.hpp"
#include "SDK/SensorLayer/DataParsers/SensorDataParserPressure.hpp"
#include "SDK/SensorLayer/DataParsers/SensorDataParserHeartRateEx.hpp"
#include "SDK/SensorLayer/DataParsers/SensorDataParserBatteryLevel.hpp"
#include "SDK/SensorLayer/DataParsers/SensorDataParserBatteryMetrics.hpp"
#include "SDK/SensorLayer/DataParsers/SensorDataParserWristMotion.hpp"
#include "SDK/SensorLayer/DataParsers/SensorDataParserFusionRaw.hpp"
#include "SDK/SensorLayer/DataParsers/SensorDataParserRunningCadence.hpp"
#include "SDK/SensorLayer/DataParsers/SensorDataParserGrade.hpp"
#include "SDK/SensorLayer/DataParsers/SensorDataParserHeartRateMetrics.hpp"
#include "SDK/AppConfig/AppConfig.hpp"

// HybridX Run
#include "AppConfigFields.hpp"
#include "PlanText.hpp"   // X Training
#include "RepJudge.hpp"
#include "TimeText.hpp"
#include "data/PlanData.hpp"
#include "TodayBuild.hpp"
#include "TodayFile.hpp"
#include "ReviewText.hpp"
#include "RunVo2Max.hpp"
#include "TargetPace.hpp"
#include "SafeFile.hpp"
#include "ActivityLink.hpp"
#include "StreakNow.hpp"
#include "TrainingLoad.hpp"
#include "Treadmill.hpp"

#include "SDK/Calibration/StrideMath.hpp"
#include "SDK/Calibration/CadenceStrideModelConfig.hpp"
#include "SDK/Workout/StepLabel.hpp"

#define LOG_MODULE_PRX      "Service"
#define LOG_MODULE_LEVEL    LOG_LEVEL_INFO
#include "SDK/UnaLogger/Logger.h"

namespace {

/** @brief Convert speed (m/s) to pace (s/m). Returns 0 if speed is below threshold. */
static float getPace(float speed, float threshold)
{
    return (speed > threshold) ? (1.0f / speed) : 0.0f;
}

// Average speed per the FIT definition: total distance / active timer time.
// This is NOT the mean of the instantaneous speed samples -- a sample mean
// drifts away from distance/time because sub-threshold samples are dropped
// from the average while their seconds still count toward the duration. Using
// the totals keeps distance, duration and the reported average pace mutually
// consistent on every lap and session.
static float speedFromTotals(float distanceM, float activeTimeS)
{
    return (activeTimeS > 0.0f) ? (distanceM / activeTimeS) : 0.0f;
}

/// A cadence sample older than this is not shown, recorded or averaged (a stalled sensor
/// must not leave its last value on the screen). X Run's limit for its VO2max inputs.
constexpr uint32_t kFormFreshMs = 2500;
/// The same limit for the per-second feed's heart rate, speed and grade (X Run's kVo2FreshMs).
constexpr uint32_t kFeedFreshMs = 2500;
/// A minute is left for X Run only with at least this many good seconds (Trail's kVo2MinGoodSec).
constexpr uint16_t kVo2MinGoodSec = 40;

} // namespace

Service::Service(SDK::Kernel &kernel)
        : mKernel(kernel)
        , mGuiStarted(false)
        , mSettings{}
        , mSettingsSerializer(mKernel, "settings.json")
        , mSummary{}
        , mActivitySummarySerializer(mKernel, "Activity/summary.json")
        , mActivityWriter(mKernel, "Activity")
        , mTrackMapBuilder{}
        , mSensorGpsLocation(SDK::Sensor::Type::GPS_LOCATION, skSamplePeriod, skSampleLatency)
        , mSensorGpsSpeed(SDK::Sensor::Type::GPS_SPEED, skSamplePeriod, skSampleLatency)
        , mSensorGpsDistance(SDK::Sensor::Type::GPS_DISTANCE, skSamplePeriod, skSampleLatency)
        , mSensorPressure(SDK::Sensor::Type::PRESSURE, skSamplePeriod, skSampleLatency)
        , mSensorHr(SDK::Sensor::Type::HEART_RATE_EX, skSamplePeriod, skSampleLatency)
        , mSensorBatteryLevel(SDK::Sensor::Type::BATTERY_LEVEL)
        , mSensorBatteryMetrics(SDK::Sensor::Type::BATTERY_METRICS, skSamplePeriod, skSampleLatency)
        , mSensorWristMotion(SDK::Sensor::Type::WRIST_MOTION)
        , mSensorFusion(SDK::Sensor::Type::FUSION_RAW, 1000.0f / skFusionSampleRateHz, 100)
        , mSensorRunningCadence(SDK::Sensor::Type::RUNNING_CADENCE, skSamplePeriod, skSampleLatency)
        , mSensorGrade(SDK::Sensor::Type::GRADE, skSamplePeriod, skSampleLatency)
        // A daily figure: once a minute is plenty. With the default period 0
        // the simulator's sensor never reported (its timer needs a period).
        , mTimeTracker(kernel.sys)
        , mAltitudeFilter(0.8f)
        , mAltitudeCounter()
        , mBatterySoc(kernel.sys)
        , mBatteryVoltage(kernel.sys)
        , mWristTiltDetector()
        , mCalibrator(mKernel.fs)
        , mTreadModel(mKernel.fs)
        , mTreadEstimator(mTreadModel)
        , mSchedule(mKernel.fs)
{
    mTimeCounter.init();
    mDistanceCounter.init();
    mSpeedCounter.init(0.5f, 300.0f);
    mSpeedFilter.init(0.5f, 300.0f);    // same valid range as the raw counter
    mHrCounter.init(20.0f, 300.0f);
    mAltitudeCounter.init(2.0f);

    WristTiltDetector::Config config{};
    config.sampleRateHz = skFusionSampleRateHz;
    mWristTiltDetector.setConfig(config);

    mWristTiltDetector.setListener(this);

    std::memcpy(mHrThresholds, CustomMessage::kHrThresholdsDefault, sizeof(mHrThresholds));
}

Service::~Service()
{
    disconnect();   // Cleanup resources
}

void Service::run()
{
    LOG_INFO("Started\n");

    // Initialize time
    mTimeTracker.init();

    // Get settings
    if (!mSettingsSerializer.load(mSettings)) {
        LOG_WARNING("Failed to load settings\n");
    }

    // Get summary
    if (!mActivitySummarySerializer.load(mSummary)) {
        LOG_WARNING("Failed to load activity summary\n");
    }

    // X Training: the phone's settings (app_config.json).
    loadConfig();

    // Recover any activity a previous boot left unfinished (power loss /
    // crash mid-recording), before any new track can start.
    if (mActivityWriter.recoverInterrupted()) {
        LOG_INFO("Recovered an interrupted activity\n");
        notifyNewActivity();
    }

    SDK::Timer guiInitTimeout(TIMER_SECONDS(5));
    guiInitTimeout.start();

    bool firstFix = false;

    std::time_t processedUtc = 0;

    while (true) {
        SDK::MessageBase *msg;
        if (mKernel.comm.getMessage(msg, 500)) {
            // Command handling
            switch (msg->getType()) {

                // Kernel messages
                case SDK::MessageType::COMMAND_APP_STOP:
                    LOG_INFO("Force exit from the application\n");
                    mAppStopping = true;
                    disconnect();   // Cleanup resources
                    if (mTrackState != Track::State::INACTIVE) {
                        stopTrack(false);
                    }
                    // HybridX Run: a treadmill run still waiting for its distance keeps the
                    // estimate, so its .fit is closed and nothing is lost.
                    if (mAwaitingDistance) {
                        finishTreadmill(0.0f);
                    }
                    // We must release message because this is the last event.
                    mKernel.comm.releaseMessage(msg);
                    return;

                case SDK::MessageType::COMMAND_APP_NOTIF_GUI_RUN:
                    LOG_INFO("GUI is now running\n");
                    onStartGUI();
                    break;

                case SDK::MessageType::COMMAND_APP_NOTIF_GUI_STOP:
                    LOG_INFO("GUI has stopped\n");
                    onStopGUI();
                    break;

                // Custom messages
                case CustomMessage::SETTINGS_SAVE:  {
                    LOG_DEBUG("SETTINGS_SAVE\n");
                    handleEvent(*static_cast<CustomMessage::SettingsSave*>(msg));
                } break;

                case CustomMessage::TRACK_START:  {
                    LOG_DEBUG("TRACK_START\n");
                    handleEvent(*static_cast<CustomMessage::TrackStart*>(msg));
                } break;

                case CustomMessage::TRACK_STOP:  {
                    LOG_DEBUG("TRACK_STOP\n");
                    handleEvent(*static_cast<CustomMessage::TrackStop*>(msg));
                } break;

                case CustomMessage::TRACK_PAUSE:  {
                    LOG_DEBUG("TRACK_PAUSE\n");
                    handleEvent(*static_cast<CustomMessage::TrackPause*>(msg));
                } break;

                case CustomMessage::TRACK_RESUME:  {
                    LOG_DEBUG("TRACK_RESUME\n");
                    handleEvent(*static_cast<CustomMessage::TrackResume*>(msg));
                } break;

                case CustomMessage::MANUAL_LAP:  {
                    LOG_DEBUG("MANUAL_LAP\n");
                    handleEvent(*static_cast<CustomMessage::ManualLap*>(msg));
                } break;

                case CustomMessage::INTERVALS_NEXT_PHASE:  {
                    LOG_DEBUG("INTERVALS_NEXT_PHASE\n");
                    handleEvent(*static_cast<CustomMessage::IntervalsNextPhase*>(msg));
                } break;

                case CustomMessage::WORKOUT_DETAILS_REQUEST:  {
                    LOG_DEBUG("WORKOUT_DETAILS_REQUEST\n");
                    handleEvent(*static_cast<CustomMessage::WorkoutDetailsRequest*>(msg));
                } break;

                case CustomMessage::PLAN_REQUEST:  {   // X Training: This week, Plan, Paces
                    handleEvent(*static_cast<CustomMessage::PlanRequest*>(msg));
                } break;

                case CustomMessage::NEW_PLAN:  {       // X Training: New plan, the phone's ask
                    handleEvent(*static_cast<CustomMessage::NewPlan*>(msg));
                } break;

                case CustomMessage::PLAN_ACTION:  {    // X Training (TP5): offers, moves, pauses
                    handleEvent(*static_cast<CustomMessage::PlanAction*>(msg));
                } break;

                case CustomMessage::TREADMILL_DISTANCE:  {   // HybridX Run
                    handleEvent(*static_cast<CustomMessage::TreadmillDistance*>(msg));
                } break;

                case CustomMessage::WORKOUT_END:  {
                    LOG_DEBUG("WORKOUT_END\n");
                    handleEvent(*static_cast<CustomMessage::WorkoutEnd*>(msg));
                } break;

                // Sensors messages
                case SDK::MessageType::EVENT_SENSOR_LAYER_DATA: {
                    auto event = static_cast<SDK::Message::Sensor::EventData*>(msg);
                    SDK::Sensor::DataBatch batch(event->data, event->count, event->stride);
                    handleSensorsData(event->handle, batch);
                } break;

                // External accessory link status (WP-S4) -> forward to GUI for
                // the pre-activity HR indicator.
                case SDK::MessageType::EVENT_ACCESSORY_STATUS: {
                    auto* evt = static_cast<SDK::Message::Accessory::EventStatus*>(msg);
                    LOG_INFO("Accessory status: state %u\n", evt->state);
                    SDK::send_msg<CustomMessage::AccessoryStatusUpd>(mKernel, evt->state, evt->name);
                } break;

                default:
                    break;
            }
            // Release message after processing
            mKernel.comm.releaseMessage(msg);
        }


        // Periodic process
        if (mGuiStarted) {
            // Update time every second
            std::time_t utc = mTimeTracker.getExpectedUTC();

            if (processedUtc != utc) {
                processedUtc = utc;

                // GPS_LOCATION is subscribed once at GUI start so acquisition
                // begins on the pre-activity screen. That first attempt can lose
                // a ~100 ms connect race during app startup, which would strand
                // position logging for the entire session (distance/speed still
                // record via the kernel's own GPS_LOCATION listener, so the run
                // looks complete but has no map). Retry until it takes.
                if (mGpsWanted && !mSensorGpsLocation.isConnected()) {
                    connectGps();
                    if (mGpsInitialConnectFailed && mSensorGpsLocation.isConnected()) {
                        mGpsInitialConnectFailed = false;
                        LOG_INFO("GPS location subscription recovered after a lost startup connect\n");
                    }
                }

                // Send to GUI real "local time" to display
                std::tm tmNow = mTimeTracker.getLocalTime(std::time(nullptr));
                SDK::send_msg<CustomMessage::Time>(mKernel, tmNow);

                SDK::send_msg<CustomMessage::Battery>(mKernel, static_cast<uint8_t>(mBatterySoc.get()));

                // Update GPS fix
                if (mPreviousGpsFixState != mGps.fix) {
                    mPreviousGpsFixState = mGps.fix;

                    if (!firstFix) {
                        notifyFirstFix();
                        firstFix = true;
                    }
                    SDK::send_msg<CustomMessage::GpsFix>(mKernel, mGps.fix);
                }

                if (mTrackState != Track::State::INACTIVE) {
                    mTimeCounter.add(utc);
                    processTrack();
                }
            }
        } else {
            // Just wait some time to see if GUI starts
            if (guiInitTimeout.expired()) {
                LOG_INFO("No activities, exiting service\n");
                return; // Exit app
            }
        }

        // After the periodic update, so a step that changed on this pass has
        // already dropped the last step's repeat.
        sendAlertRepeat();
    }
}

void Service::connectGps()
{
    if (!mSensorGpsLocation.isConnected()) {
        LOG_DEBUG("Connect to GPS sensor...\n");
        mSensorGpsLocation.connect();
    }
}

void Service::connectSensors()
{
    // Idempotent + self-healing: connect only sensors not already connected,
    // so a subscribe that lost the ~100 ms ack race at track start is retried
    // (pumped from processTrack each tick) instead of dropped for the whole
    // session. Already-connected sensors are skipped, so there is no churn.
    // HybridX Run: a treadmill run takes no GPS, altitude or grade.
    if (!mSensorBatteryLevel.isConnected())   { mSensorBatteryLevel.connect(); }
    if (!mSensorBatteryMetrics.isConnected()) { mSensorBatteryMetrics.connect(); }
    if (!mTreadmill && !mSensorGpsSpeed.isConnected())    { mSensorGpsSpeed.connect(); }
    if (!mTreadmill && !mSensorGpsDistance.isConnected()) { mSensorGpsDistance.connect(); }
    if (!mTreadmill && !mSensorPressure.isConnected())    { mSensorPressure.connect(); }
    if (!mSensorHr.isConnected())             { mSensorHr.connect(); }
    if (!mSensorFusion.isConnected())         { mSensorFusion.connect(); }
    if (!mSensorRunningCadence.isConnected()) { mSensorRunningCadence.connect(); }
    if (!mTreadmill && !mSensorGrade.isConnected())       { mSensorGrade.connect(); }

    mIsSensorsConnected = true;
}

void Service::disconnect()
{
    if (mIsSensorsConnected) {
        LOG_DEBUG("Disconnect from sensors...\n");

        mSensorGrade.disconnect();
        mSensorFusion.disconnect();
        mSensorRunningCadence.disconnect();
        mSensorHr.disconnect();
        mSensorPressure.disconnect();
        mSensorGpsSpeed.disconnect();
        mSensorGpsDistance.disconnect();
        mSensorBatteryLevel.disconnect();
        mSensorBatteryMetrics.disconnect();

        mIsSensorsConnected = false;
    }

    // The activity is over (stopTrack) or the app is stopping: GPS is no longer
    // wanted, so the run() retry must not re-wake it. Release unconditionally --
    // disconnect() is a no-op if never subscribed, and firing it whenever a
    // handle is held is what releases a listener whose connect-ack timed out
    // (isConnected() would be false in exactly that case).
    mGpsWanted = false;
    LOG_DEBUG("Disconnect from GPS sensor...\n");
    mSensorGpsLocation.disconnect();
}


void Service::handleSensorsData(uint16_t handle, SDK::Sensor::DataBatch& data)
{
    if (mSensorGpsLocation.matchesDriver(handle)) {
        SDK::SensorDataParser::GpsLocation parser(data[0]);
        if (parser.isDataValid()) {
            mGps.timestamp = parser.getTimestamp();
            mGps.fix = parser.isCoordinatesValid();

            if (mGps.fix) { // Do not change position if no fix
                parser.getCoordinates(mGps.latitude, mGps.longitude, mGps.altitude);
                mGpsPosFresh = true;    // consumed by the speed filter each tick
            }
            mGpsCatchUp.onLocation(mGps.fix, parser.getTimestamp());
            LOG_DEBUG("Location: fix %u, lat %f, lon %f\n", mGps.fix, mGps.latitude, mGps.longitude);
        }
    } else if (mSensorGpsSpeed.matchesDriver(handle)) {
        SDK::SensorDataParser::GpsSpeed parser(data[0]);
        if (parser.isDataValid()) {
            mGpsSpeedMs       = parser.getSpeed();  // raw instantaneous speed
            mGpsSpeedValid    = parser.isSpeedValid();
            mGpsDeadReckoning = parser.isDeadReckoning();
            mGpsSpeedFresh    = true;   // consumed by the speed filter each tick
            mSpeedLastMs      = mKernel.sys.getTimeMs();   // X Run's: for the per-second feed
            mSpeedSeen        = true;
            if (mGpsSpeedValid && mGpsSpeedMs > mGpsSpeedPeakMs &&
                mGpsSpeedMs <= mSpeedCounter.getMaxValid()) {
                mGpsSpeedPeakMs = mGpsSpeedMs;   // for the maxima; see processTrack()
            }
            LOG_DEBUG("Speed:    %.2f m/s (valid %u, dr %u)\n",
                      mGpsSpeedMs, mGpsSpeedValid, mGpsDeadReckoning);
        }
    } else if (mSensorGrade.matchesDriver(handle)) {
        SDK::SensorDataParser::Grade parser(data[0]);
        if (parser.isDataValid()) {
            mGradeData.gradePct   = parser.getGradePct();
            mGradeData.gradeValid = parser.isGradeValid();
            mGradeLastMs          = mKernel.sys.getTimeMs();   // X Run's: for the per-second feed
            mGradeSeen            = true;
            LOG_DEBUG("Grade:    %.2f %% (valid %u)\n",
                      mGradeData.gradePct, mGradeData.gradeValid);
        }
    } else if (mSensorGpsDistance.matchesDriver(handle)) {
        SDK::SensorDataParser::GpsDistance parser(data[0]);
        if (parser.isDataValid()) {
            mDistanceCounter.add(parser.getDistance());
            mGpsCatchUp.onDistance(parser.getTimestamp());
            LOG_DEBUG("Distance: %.2f m\n", parser.getDistance());
        }
    } else if (mSensorPressure.matchesDriver(handle)) {
        SDK::SensorDataParser::Pressure parser(data[0]);
        if (parser.isDataValid()) {
            if (!mAltitudeCounter.isValid()) {
                mSeaLevelPressure = parser.getP0();
            }
            float altitude = parser.getAltitude(parser.getPressure(), mSeaLevelPressure);
            float filtered = mAltitudeFilter.execute(altitude);
            mAltitudeCounter.add(filtered);

            LOG_DEBUG("Altitude %.2f (Filtered %.2f) (P0 %f, Pa %f)\n", altitude, filtered, mSeaLevelPressure, parser.getPressure());
        }
    } else if (mSensorHr.matchesDriver(handle)) {
        SDK::SensorDataParser::HeartRateEx parser(data[0]);
        if (parser.isDataValid()) {
            mHrCounter.add(parser.getBpm());           // arbitrated (kernel's choice)
            mTrackData.hrTrustLevel = parser.getTrustLevel();
            mHrSource     = static_cast<uint8_t>(parser.getSource());
            mHrOpticalBpm = static_cast<uint8_t>(parser.getOpticalBpm());
            mHrExternalBpm= static_cast<uint8_t>(parser.getExternalBpm());
            mHrLastMs     = mKernel.sys.getTimeMs();   // X Run's: for the per-second feed
            mHrSeen       = true;
            LOG_DEBUG("HR %.1f trust %.1f src %u (opt %u ext %u)\n",
                      parser.getBpm(), parser.getTrustLevel(), mHrSource,
                      mHrOpticalBpm, mHrExternalBpm);
        }
    } else if (mSensorBatteryLevel.matchesDriver(handle)) {
        SDK::SensorDataParser::BatteryLevel parser(data[0]);
        if (parser.isDataValid()) {
            mBatterySoc.set(parser.getCharge());
            LOG_DEBUG("Battery %.1f %%\n", mBatterySoc.get());
        }
    } else if (mSensorBatteryMetrics.matchesDriver(handle)) {
        SDK::SensorDataParser::BatteryMetrics parser(data[0]);
        if (parser.isDataValid()) {
            mBatteryVoltage.set(parser.getVoltage());
            LOG_DEBUG("Battery voltage %.1f V\n", mBatteryVoltage.get());
        }
    } else if (mSensorWristMotion.matchesDriver(handle)) {
        SDK::SensorDataParser::WristMotion parser(data[0]);
        if (parser.isDataValid()) {
            LOG_DEBUG("Wrist Motion detected\n");
            backlightOn();
        }
    } else if (mSensorRunningCadence.matchesDriver(handle)) {
        SDK::SensorDataParser::RunningCadence parser(data[0]);
        if (parser.isDataValid()) {
            mRunningCadence.cadenceSpm   = parser.getCadenceSpm();
            mRunningCadence.cadenceValid = parser.isCadenceValid();
            mCadenceLastMs               = mKernel.sys.getTimeMs();   // HybridX Run: for the freshness test
            mCadenceSeen                 = true;
        }
    } else if (mSensorFusion.matchesDriver(handle)) {
        static constexpr uint16_t kBatchSize = 10u;
        TiltImuSample batch[kBatchSize];
        uint16_t batchLen = 0;

        for (uint16_t i = 0; i < data.size(); i++) {
            SDK::SensorDataParser::FusionRaw parser(data[i]);
            if (parser.isDataValid()) {
                SDK::SensorDataParser::FusionRaw::Data sample{};
                parser.getData(sample);
                batch[batchLen].ayLsb = sample.accel.y;
                batch[batchLen].azLsb = sample.accel.z;
                batch[batchLen].gxLsb = sample.gyro.x;
                batch[batchLen].timestampMs = parser.getTimestamp();
                //LOG_DEBUG("AY: %d, GX: %d\n", sample.accel.y, sample.gyro.x);
                ++batchLen;

                if (batchLen == kBatchSize) {
                    mWristTiltDetector.addBatch(batch, kBatchSize);
                    batchLen = 0;
                }
            }
        }

        if (batchLen > 0u) {
            mWristTiltDetector.addBatch(batch, batchLen);
        }
    }
}


void Service::onStartGUI()
{
    mGuiStarted = true;

    setCapabilities();
    requestAccessoryPrepare();   // pre-warm external HR while on the pre-activity screen

    // GPS stays wanted from the pre-activity screen until the activity ends
    // (cleared in disconnect()), so the run() loop keeps it connected during the
    // activity but never re-wakes the GNSS on the post-activity summary screen.
    mGpsWanted = true;

    // Subscribe to GPS to get fix. If this first attempt loses the ~100 ms
    // startup ack race, the run() loop retries; track the outcome so the retry
    // logs the recovery (and field logs reveal how often the race fires).
    connectGps();
    mGpsInitialConnectFailed = !mSensorGpsLocation.isConnected();
    if (mGpsInitialConnectFailed) {
        LOG_WARNING("GPS location subscribe lost the startup race; will retry\n");
    }

    mSensorWristMotion.connect();

    sendInitialInfoToGui();
    scanWorkouts();
    sendWorkoutList();
}

void Service::onStopGUI()
{
    mGuiStarted = false;

    // HybridX Run: the app is closing while a treadmill run waits for its distance (the
    // service then exits without an APP_STOP of its own): keep the estimate, so the .fit is
    // closed and Streak hears of the run.
    if (mAwaitingDistance) {
        finishTreadmill(0.0f);
    }

    requestAccessoryRelease();
    mSensorWristMotion.disconnect();
}

void Service::handleEvent(const CustomMessage::TrackStart& event)
{
    // We can synchronize the time because we haven't started the track yet,
    // and the GPS could have already updated the current time.
    mTimeTracker.init();

    // A treadmill run that never got its distance keeps its estimate before a new one starts.
    if (mAwaitingDistance) {
        finishTreadmill(0.0f);
    }

    // A workout from the list replaces any armed intervals.
    mWorkoutRequested = event.workout;
    mIntervalsMode    = event.intervalsMode && event.workout == CustomMessage::TrackStart::kNoWorkout;
    // HybridX Run: the treadmill setting applies to a plain run (NOTES, "Treadmill"); X Training: and to
    // today's planned session (NOTES "Treadmill sessions"), not to a workout from UNA's library.
    mTreadmill        = mSettings.treadmill && !event.intervalsMode
                     && (event.workout == CustomMessage::TrackStart::kNoWorkout
                         || event.workout == CustomMessage::TrackStart::kPlanSession);

    startTrack(mTimeTracker.getExpectedUTC());
}

void Service::handleEvent(const CustomMessage::TrackStop& event)
{
    stopTrack(event.discard);
    // After a run, a completed workout is no longer today's to offer. The
    // list itself is left as it is: the GUI may be reading it.
    sendWorkoutList();
}

void Service::handleEvent(const CustomMessage::SettingsSave& event)
{
    bool updCaps = mSettings.phoneNotifEn != event.settings.phoneNotifEn;
    // X Training: easy by heart rate is the phone's; reps by distance changes the sessions.
    const bool easyChanged = mSettings.easyByHr != event.settings.easyByHr;
    const bool repsChanged = mSettings.repsByDistance != event.settings.repsByDistance;
    const bool treadmillChanged = mSettings.treadmill != event.settings.treadmill;
    mSettings = event.settings;
    mSettingsSerializer.save(event.settings);

    if (updCaps) {
        setCapabilities();
    }
    if (easyChanged && mConfig) {
        // Written back, as Race does (Race NOTES 5.22), so the phone shows what the watch uses.
        mConfig->setBool(TrainingConfig::kEasyByHr, mSettings.easyByHr);
        if (!mConfig->save()) {
            LOG_WARNING("Could not write easy by heart rate back to app_config.json\n");
        }
        mPhoneSetup.easyByHr = mSettings.easyByHr;
        mPlan.setup.easyByHr = mSettings.easyByHr;
    }
    if (easyChanged || repsChanged) {
        mPlan.setup.repsByDistance = mSettings.repsByDistance;
        if (mPlan.setup.plan != XTraining::PlanId::None) {
            savePlan();
        }
        updateToday();
        sendPlanToday();
    } else if (treadmillChanged && mTrackState == Track::State::INACTIVE) {
        // Today's target is the belt speed on a treadmill (NOTES "Treadmill sessions").
        updateToday();
        sendPlanToday();
    }
}

void Service::handleEvent(const CustomMessage::TrackPause& /*event*/)
{
    pauseTrack(true);
}

void Service::handleEvent(const CustomMessage::TrackResume& /*event*/)
{
    pauseTrack(false);
}

void Service::handleEvent(const CustomMessage::ManualLap& /*event*/)
{
    // In a workout each step is a lap: the lap button moves to the next.
    if (mWorkoutMode) {
        nextStep();
        return;
    }
    saveLap(LapEnd{});
    SDK::send_msg<CustomMessage::LapEnded>(mKernel, mTrackData.lapNum);
    notifyLapEnd();
}

void Service::setCapabilities()
{
    auto *msg = mKernel.comm.allocateMessage<SDK::Message::RequestSetCapabilities>();
    if (msg) {
        msg->enPhoneNotification = mSettings.phoneNotifEn;
        msg->enUsbChargingScreen = false;
        msg->enMusicControl = true;
        mKernel.comm.sendMessage(msg);
        mKernel.comm.releaseMessage(msg);
    }
}

void Service::requestAccessoryPrepare()
{
    // Pre-acquire an external HR strap at the pre-activity screen (sent at
    // onStartGUI). No-op kernel-side unless external HR is enabled in Settings.
    auto *msg = mKernel.comm.allocateMessage<SDK::Message::Accessory::RequestPrepare>();
    if (msg) {
        msg->kinds = SDK::Accessory::Kind::HRM;
        mKernel.comm.sendMessage(msg);
        mKernel.comm.releaseMessage(msg);
    }
}

void Service::requestAccessoryRelease()
{
    auto *msg = mKernel.comm.allocateMessage<SDK::Message::Accessory::RequestRelease>();
    if (msg) {
        msg->kinds = 0;   // release everything we acquired
        mKernel.comm.sendMessage(msg);
        mKernel.comm.releaseMessage(msg);
    }
}


void Service::notifyFirstFix()
{
    backlightOn();
    playBuzzerPattern(150, 3);
    playVibroPattern(SDK::Message::RequestVibroPlay::Effect::STRONG_CLICK_100);
}

void Service::notifyLapEnd()
{
    backlightOn();
    playBuzzerPattern(150, 3);
    playVibroPattern(SDK::Message::RequestVibroPlay::Effect::ALERT_750MS_100);
}

void Service::notifyNewActivity()
{
    auto *msg = mKernel.comm.allocateMessage<SDK::Message::CommandAppNewActivity>();
    if (msg) {
        mKernel.comm.sendMessage(msg);
        mKernel.comm.releaseMessage(msg);
    }
}

void Service::backlightOn(uint32_t timeoutMs)
{
    auto bl = SDK::make_msg<SDK::Message::RequestBacklightSet>(mKernel);
    if (bl) {
        bl->brightness       = 100;
        bl->autoOffTimeoutMs = timeoutMs;
        bl.send();
    }
}

void Service::playBuzzerPattern(uint16_t beepMs, uint8_t count, uint16_t silenceMs, uint8_t volume)
{
    if (count == 0) {
        return;
    }

    // A series of N beeps needs 2*N-1 notes (beeps + silences between them).
    // Cap to what fits in skMaxNotes: max count = (skMaxNotes + 1) / 2 = 5.
    const uint8_t maxCount = (SDK::Message::RequestBuzzerPlay::skMaxNotes + 1u) / 2u;
    if (count > maxCount) {
        count = maxCount;
    }

    auto* msg = mKernel.comm.allocateMessage<SDK::Message::RequestBuzzerPlay>();
    if (msg) {
        uint8_t n = 0;
        for (uint8_t i = 0; i < count; ++i) {
            msg->notes[n].volume = volume;
            msg->notes[n].time = beepMs;
            ++n;
            if (i < count - 1u) {
                msg->notes[n].volume = 0;
                msg->notes[n].time = silenceMs;
                ++n;
            }
        }
        msg->notesCount = n;
        mKernel.comm.sendMessage(msg);
        mKernel.comm.releaseMessage(msg);
    }
}

void Service::playBuzzerNotes(const SDK::Message::RequestBuzzerPlay::Note notes[], uint8_t count)
{
    if (count > SDK::Message::RequestBuzzerPlay::skMaxNotes) {
        count = SDK::Message::RequestBuzzerPlay::skMaxNotes;
    }

    auto* msg = mKernel.comm.allocateMessage<SDK::Message::RequestBuzzerPlay>();
    if (msg) {
        for (uint8_t i = 0; i < count; ++i) {
            msg->notes[i] = notes[i];
        }
        msg->notesCount = count;
        mKernel.comm.sendMessage(msg);
        mKernel.comm.releaseMessage(msg);
    }
}

void Service::playVibroPattern(SDK::Message::RequestVibroPlay::Effect effect, uint8_t count, uint16_t silenceMs)
{
    if (count == 0) {
        return;
    }

    // A series of N effects needs 2*N-1 notes (effects + silences between them).
    // Cap to what fits in skMaxNotes: max count = (skMaxNotes + 1) / 2 = 4.
    const uint8_t maxCount = (SDK::Message::RequestVibroPlay::skMaxNotes + 1u) / 2u;
    if (count > maxCount) {
        count = maxCount;
    }

    auto* msg = mKernel.comm.allocateMessage<SDK::Message::RequestVibroPlay>();
    if (msg) {
        uint8_t n = 0;
        for (uint8_t i = 0; i < count; ++i) {
            msg->notes[n].effect = static_cast<uint8_t>(effect);
            msg->notes[n].pause = 0;
            ++n;
            if (i < count - 1u) {
                msg->notes[n].effect = static_cast<uint8_t>(SDK::Message::RequestVibroPlay::Effect::NO_EFFECT);
                msg->notes[n].pause = silenceMs;
                ++n;
            }
        }
        msg->notesCount = n;
        mKernel.comm.sendMessage(msg);
        mKernel.comm.releaseMessage(msg);
    }
}


ActivityWriter::RecordData Service::prepareRecordData()
{
    ActivityWriter::RecordData fitRecord{};

    fitRecord.timestamp    = mTimeCounter.getCurrent();

    fitRecord.set(ActivityWriter::RecordData::Field::COORDS, mGps.fix);
    fitRecord.latitude     = mGps.latitude;
    fitRecord.longitude    = mGps.longitude;

    // The corrected speed of this tick rather than the display window, so the
    // records agree with max_speed. It is still the receiver's 10 s average.
    fitRecord.set(ActivityWriter::RecordData::Field::SPEED, mSpeedFilter.hasCurrentSample());
    fitRecord.speed        = mSpeedFilter.getInstantSpeed();
    if (mTreadmill) {
        // HybridX Run: the speed and distance worked out from cadence. The records keep the
        // estimate; only the session takes the athlete's correction (as the SDK's example).
        fitRecord.set(ActivityWriter::RecordData::Field::SPEED, mTreadSpeedValid);
        fitRecord.speed    = mTreadSpeedMps;
        fitRecord.set(ActivityWriter::RecordData::Field::DISTANCE, true);
        fitRecord.distance = mDistanceCounter.getValueActive();
    }

    fitRecord.set(ActivityWriter::RecordData::Field::ALTITUDE, mAltitudeCounter.isValid());
    fitRecord.altitude     = mAltitudeCounter.getCurrent();

    const bool hasHeartRate = hasTrustedHr();
    fitRecord.set(ActivityWriter::RecordData::Field::HEART_RATE, hasHeartRate);
    fitRecord.heartRate    = mHrCounter.getCurrent();
    // Tag each record with where the HR came from (none when no valid HR).
    fitRecord.hrSource     = hasHeartRate ? mHrSource : 0;
    fitRecord.hrOpticalBpm = mHrOpticalBpm;
    fitRecord.hrExternalBpm= mHrExternalBpm;

    // X Training: the step being run's target pace (written only in a file with pace targets).
    if (mIntervalsMode || mWorkoutMode) {
        const SDK::Workout::Engine::Status& st = mEngine.status();
        if (st.running && st.step < mProgram.stepCount && st.step < SDK::Workout::kMaxSteps) {
            fitRecord.targetPaceSecPerKm = XTraining::targetPaceSecPerKm(mProgram.steps[st.step]);
        }
    }

    // Both samples must be checked every call; evaluate separately to avoid short-circuit.
    const bool socReady     = mBatterySoc.isDue();
    const bool voltReady    = mBatteryVoltage.isDue();
    const bool batteryReady = socReady && voltReady;
    if (batteryReady) {
        mBatterySoc.consume();
        mBatteryVoltage.consume();
    }
    fitRecord.set(ActivityWriter::RecordData::Field::BATTERY, batteryReady);
    fitRecord.batteryLevel   = static_cast<uint8_t>(mBatterySoc.get());
    fitRecord.batteryVoltage = static_cast<uint16_t>(mBatteryVoltage.get() * 1000);

    // Cadence and step length are worked out once a tick, by updateForm(), so this record,
    // the screen and the averages all carry the same values: a cadence that is valid and
    // fresh, and the step length implied by it and the corrected GPS speed.
    fitRecord.set(ActivityWriter::RecordData::Field::CADENCE, mFormCadenceOk);
    fitRecord.cadenceSpm = mRunningCadence.cadenceSpm;
    fitRecord.set(ActivityWriter::RecordData::Field::STEP_LENGTH, mFormStepOk);
    fitRecord.stepLengthM = mFormStepM;

    return fitRecord;
}

void Service::sendInitialInfoToGui()
{
    // Settings
    uint8_t hrThresholds[CustomMessage::kHrThresholdsCount];
    memcpy(hrThresholds, CustomMessage::kHrThresholdsDefault, sizeof(hrThresholds));

    if (auto msg = SDK::make_msg<SDK::Message::RequestSystemSettings>(mKernel)) {
        if (msg.send(100) && msg.ok()) {
            mIsImperial = msg->imperialUnits;
            mTimeFormat12h = msg->timeFormat;

            // HybridX Run: the height sets a treadmill run's stride before any calibration
            // (the SDK's model clamps an implausible one). Kept at its default when unset.
            if (msg->heightCm > 0) {
                mHeightM = static_cast<float>(msg->heightCm) / 100.0f;
            }

            if (msg->heartRateCount > CustomMessage::kHrThresholdsCount) {
                msg->heartRateCount = CustomMessage::kHrThresholdsCount;
            }

            if (msg->heartRateCount > 0) {
                // Copy received elements
                uint8_t i = 0;
                for (; i < msg->heartRateCount; ++i) {
                    hrThresholds[i] = msg->heartRateTh[i];
                }

                // Complete the array elements to the full number
                for (; i < CustomMessage::kHrThresholdsCount; ++i) {
                    if (i > 0) {
                        hrThresholds[i] = hrThresholds[i - 1] + 20;
                    } else {
                        hrThresholds[i] = CustomMessage::kHrThresholdsDefault[0];
                    }
                }
            }
        }
    }

    std::memcpy(mHrThresholds, hrThresholds, sizeof(mHrThresholds));
    SDK::send_msg<CustomMessage::SettingsUpd>(mKernel, mSettings, mIsImperial, mTimeFormat12h, hrThresholds, CustomMessage::kHrThresholdsCount);
    SDK::send_msg<CustomMessage::Summary>(mKernel, &mSummary);
    SDK::send_msg<CustomMessage::Battery>(mKernel, static_cast<uint8_t>(mBatterySoc.get()));
    // X Training: today's session, worked out again each time the GUI starts (the date may
    // have changed since the service did).
    updateToday();
    sendPlanToday();
}

void Service::startTrack(std::time_t utc)
{
    // Reset data
    mTrackData = {};

    mTimeCounter.reset();
    mTimeCounter.add(utc);

    mDistanceCounter.reset();
    mSpeedCounter.reset();
    mSpeedFilter.reset();
    mHrCounter.reset();
    mHrSource = 0;  // don't carry a prior track's HR source/readings into the new session
    mHrOpticalBpm = 0;
    mHrExternalBpm = 0;
    mAltitudeFilter.reset();
    mAltitudeCounter.reset();
    mBatterySoc.reset(skBatteryLogPeriodMs);
    mBatteryVoltage.reset(skBatteryLogPeriodMs);
    mGps.reset();
    mRunningCadence = {};
    mCadenceSeen    = false;
    mFormCadenceOk  = false;
    mFormStepOk     = false;
    mFormStepM      = 0.0f;
    mForm.reset();
    if (!mRunStats) {
        mRunStats.reset(new (std::nothrow) RunVo2::RunStats());
        if (!mRunStats) {
            LOG_WARNING("No memory for the run detail page\n");
        }
    }
    if (mRunStats) {
        mRunStats->reset(mHrThresholds, CustomMessage::kHrThresholdsCount);
        mRunStats->setTreadmill(mTreadmill);
    }
    sendRunStats();   // a new run: the page starts from nothing

    // Outdoor stride calibrator: reset latched inputs and load the stored LUT
    // for this session.
    mGradeData = {};
    mGpsSpeedValid    = false;
    mGpsSpeedFresh    = false;
    mGpsPosFresh      = false;
    mGpsSpeedPeakMs   = 0.0f;
    mGpsDeadReckoning = false;
    mGpsCatchUp.reset();
    mLastCalibUtc     = 0;
    mCalibrator.load();
#ifndef XTRAINING_DEV_BUILD
    if (mSettings.calibTraceEn) {
#else
    if (false) {   // X Training Dev: nothing in ../SharedData
#endif
        // Debug: per-tick CSV trace pulled over USB mass storage.
        mCalibrator.enableTrace("../SharedData/stride_trace.csv");
    }

    // HybridX Run: a treadmill run. The stride model reads the outdoor table and this app's
    // treadmill correction and fixes its tier for the run; the GPS is let go.
    mTrackData.treadmill = mTreadmill;
    mLastTreadUtc        = 0;
    if (mTreadmill) {
        mTreadModel.startSession(mHeightM);
        mTreadEstimator.startSession();
        mTreadSpeedMps   = 0.0f;
        mTreadSpeedValid = false;
        mBeltDistanceM   = 0.0f;
        mLastEstDistM    = 0.0f;
        mBeltUsed        = false;
        mGpsWanted = false;
        mSensorGpsLocation.disconnect();
        LOG_INFO("Treadmill run: stride tier %u, height %u cm\n", static_cast<unsigned>(mTreadModel.phase()),
                 static_cast<unsigned>(mHeightM * 100.0f + 0.5f));
    }

    mSessionNotEmpty = false;
    mStartUtc = utc;

    // TP4: the run's steady minutes for HybridX Run's VO2max (saveVo2Windows). Not indoors: a
    // treadmill run has no VO2max in Run. The 3 KB is taken once a run, not in the 1 Hz loop.
    mVo2Builder.reset();
    mVo2WindowCount = 0;
    if (!mTreadmill && !mVo2Windows) {
        mVo2Windows.reset(new (std::nothrow) RunVo2::WindowRecord[RunVo2::kWindowFileMaxWindows]);
        if (!mVo2Windows) {
            LOG_WARNING("No memory to keep this run's minutes for X Run\n");
        }
    }
    mLapNotEmpty = false;
    mLapCarryMs = 0;


    // Intervals mode initialization
    mIntervalsCompleted = false;
    mTrackData.intervalsMode = mIntervalsMode;
    if (mIntervalsMode) {
        startIntervals();
    }

    // A structured workout from the list
    mWorkoutMode       = false;
    mWorkoutReachedEnd = false;
    mWorkoutDate       = 0;
    mWorkoutFile[0]    = '\0';
    mPlannedRun        = false;   // X Training: set by startPlannedSession()
    if (!mIntervalsMode && mWorkoutRequested == CustomMessage::TrackStart::kPlanSession) {
        mWorkoutMode = startPlannedSession();
    } else if (!mIntervalsMode && mWorkoutRequested >= 0) {
        mWorkoutMode = startWorkout(static_cast<uint16_t>(mWorkoutRequested));
    }
    mTrackData.workoutMode = mWorkoutMode;
    if (mWorkoutMode) {
        sendWorkoutSteps();
    }

    // Each workout step is a lap: reserve them all up front.
    std::size_t lapReserve = skLapReserve;
    if (mIntervalsMode || mWorkoutMode) {
        const uint64_t steps = SDK::Workout::totals(mProgram).stepsRun;
        lapReserve += static_cast<std::size_t>(
            std::min<uint64_t>(steps, skMaxWorkoutLapReserve));
    }
    mSummary = ActivitySummary{};
    mSummary.laps.reserve(lapReserve);

    // Configure TrackMapBuilder
    mTrackMapBuilder.reset();
    SDK::TrackMapBuilder::GpsPoint startGpsPoint{ mGps.latitude, mGps.longitude };
    mTrackMapBuilder.setDistanceThreshold(startGpsPoint, skMapDistanceThreshold);

    // Determine lap split source. In intervals mode each phase (warm up / run /
    // rest / cool down), and in a workout each step, is recorded as its own lap,
    // so the alert-based auto-lap is disabled to avoid splitting one across laps.
    mLapDivSource = (mIntervalsMode || mWorkoutMode) ? LapDivSource::OFF : getLapDivSource();

    mWristTiltDetector.reset();

    connectSensors();

    ActivityWriter::AppInfo info{};
    info.timestamp = utc;
    info.appVersion = SDK::ParseVersion(BUILD_VERSION).u32;
    info.devID = DEV_ID;
    info.appID = APP_ID;
    // X Training (NOTES "Target pace in the FIT file"): a session with pace targets writes each
    // second's target pace, for the UNA app's chart; a free run's file is as before.
    info.targetPace = (mIntervalsMode || mWorkoutMode) && XTraining::programHasPaceTarget(mProgram);
    mActivityWriter.start(info);

    if (mIntervalsMode || mWorkoutMode) {
        mActivityWriter.addWorkout(mProgram);
    }

    mTrackState = Track::State::ACTIVE;

    SDK::send_msg<CustomMessage::TrackStateUpd>(mKernel, mTrackState);
}

void Service::processTrack()
{
    LOG_DEBUG("Time: %u / %u\n", static_cast<uint32_t>(mTimeCounter.getValueActive()), static_cast<uint32_t>(mTimeCounter.getValueTotal()));

    // Retry any track-sensor subscription that lost the connect-ack race at
    // track start. connectSensors() is idempotent, so this is a cheap no-op
    // once everything is connected, and it runs only while the track is active
    // (processTrack) so it never re-powers sensors after the track ends.
    connectSensors();

    // Creating map
    SDK::TrackMapBuilder::GpsPoint newPoint{ mGps.latitude, mGps.longitude };
    // Add point to the track map
    if (mGps.fix && mTrackState == Track::State::ACTIVE) {
        mTrackMapBuilder.addPoint(newPoint);
    }

    // Time, s
    mTrackData.totalTime = mTimeCounter.getValueActive();
    mTrackData.lapTime = mTimeCounter.getLapValueActive();

    // Distance, m
    mTrackData.distance = mDistanceCounter.getValueActive();
    mTrackData.lapDistance = mDistanceCounter.getLapValueActive();

    // Speed, m/s
    //
    // The live speed and pace shown to the user are the rolling-window mean of
    // the GPS speed, not the latest sample: a single sample's noise moves the
    // pace readout by tens of seconds per kilometre, which is unusable for
    // holding a target pace. Fed here rather than from the GPS_SPEED callback so
    // the window advances once per track tick even when a sample is missing,
    // which ages a lost fix out of the window instead of holding it forward.
    // Advanced only while ACTIVE, so the readout freezes for the duration of a
    // pause. That is a deliberate change: VariableCounter::add() latches its
    // current value before its own pause check, so the old readout went on
    // tracking the raw speed of a standing runner while the activity was paused.
    // The counter is fed from here rather than from the sensor callback so that
    // every statistic derives from the corrected speed, at a uniform 1 Hz. The
    // INSTANT value goes in, not the smoothed one, so a maximum keeps its peak.
    if (mTreadmill) {
        // HybridX Run: the speed and distance from cadence, as the SDK's Treadmill example
        // (its Service::processTrack). Integrated only while active, so a pause halts it.
        if (mTrackState == Track::State::ACTIVE) {
            const std::time_t nowUtc = mTimeCounter.getCurrent();
            const float dt = (mLastTreadUtc == 0) ? 1.0f : static_cast<float>(nowUtc - mLastTreadUtc);
            mLastTreadUtc  = nowUtc;
            // The cadence counts only while fresh, as for the Form face (updateForm).
            const uint32_t nowMs = mKernel.sys.getTimeMs();
            const bool fresh = mCadenceSeen && static_cast<uint32_t>(nowMs - mCadenceLastMs) <= kFormFreshMs;
            mTreadEstimator.tick(mRunningCadence.cadenceSpm, fresh && mRunningCadence.cadenceValid, dt);
            // The estimator runs alone, whatever the run does with it: its distance and its steps per
            // cadence bin are what the stride model learns against after the run.
            const float estM    = mTreadEstimator.distanceM();
            const float estStep = estM > mLastEstDistM ? estM - mLastEstDistM : 0.0f;
            mLastEstDistM       = estM;
            // X Training (Jon, 16 November 2026): a step with a designated speed is run with the belt
            // assumed to be at it, while the cadence says the runner is running; everywhere else (easy
            // steps, warm-ups, cool-downs, a trial's effort, a free run) the cadence estimate.
            const uint32_t belt = beltMmpsNow();
            mTreadSpeedValid    = mTreadEstimator.speedValid();
            if (belt > 0 && mTreadSpeedValid) {
                mTreadSpeedMps  = static_cast<float>(belt) / 1000.0f;
                mBeltDistanceM += mTreadSpeedMps * dt;
                mBeltUsed       = true;
            } else {
                mTreadSpeedMps  = mTreadEstimator.speedMps();
                mBeltDistanceM += estStep;
            }
            mDistanceCounter.add(mBeltDistanceM);   // cumulative, monotonic
            // Every tick: the speed is 0 once the hold-forward runs out, which updates only the
            // current value (below the counter's valid minimum), never the average or maximum.
            mSpeedCounter.add(mTreadSpeedMps);
        }
    } else if (mTrackState == Track::State::ACTIVE) {
        mSpeedFilter.tick(mGpsSpeedMs, mGpsSpeedValid && mGpsSpeedFresh,
                          mGps.latitude, mGps.longitude, mGps.fix && mGpsPosFresh);
        if (mSpeedFilter.hasCurrentSample()) {
            // A tick can see two samples and the filter keeps the newest, so the
            // maxima take the higher of it and the tick's peak, on the same scale.
            const float peak = mGpsSpeedPeakMs * mSpeedFilter.getScale();
            mSpeedCounter.add(std::max(mSpeedFilter.getInstantSpeed(), peak));
        }
    }
    // Consumed every tick, paused or not, so a sample counts as fresh only on the
    // tick that follows it -- including the first tick after a resume.
    mGpsSpeedFresh  = false;
    mGpsPosFresh    = false;
    mGpsSpeedPeakMs = 0.0f;
    mTrackData.speed = mTreadmill ? mTreadSpeedMps : mSpeedFilter.getSpeed();

    mTrackData.avgSpeed    = speedFromTotals(mTrackData.distance, mTrackData.totalTime);
    mTrackData.maxSpeed    = mSpeedCounter.getMaximum();
    mTrackData.avgLapSpeed = speedFromTotals(mTrackData.lapDistance, mTrackData.lapTime);
    mTrackData.maxLapSpeed = mSpeedCounter.getLapMaximum();


    // Pace, s/m
    const float kMinSpeed = mSpeedCounter.getMinValid();
    mTrackData.pace = mTreadmill ? getPace(mTrackData.speed, kMinSpeed) : mSpeedFilter.getPace();
    mTrackData.avgPace = getPace(mTrackData.avgSpeed, kMinSpeed);
    mTrackData.lapPace = getPace(mTrackData.avgLapSpeed, kMinSpeed);


    // HR
    mTrackData.hr = mHrCounter.getCurrent();
    mTrackData.hrSource = mHrSource;  // for the in-activity source-driven HR icon
    mTrackData.avgHR = mHrCounter.getAverage();
    mTrackData.maxHR = mHrCounter.getMaximum();
    mTrackData.avgLapHR = mHrCounter.getLapAverage();
    mTrackData.maxLapHR = mHrCounter.getLapMaximum();


    // Altitude, m
    mTrackData.elevation = mAltitudeCounter.getCurrent();

    // HybridX Run: cadence and step length for this tick (screen, record, averages).
    updateForm();

    // X Run's per-second feed: the run statistics (zones, best splits, the training load).
    feedSecond();

    // Intervals state machine - only while actively running (not paused)
    if (mIntervalsMode && mTrackState == Track::State::ACTIVE) {
        processIntervals();
    }
    if (mWorkoutMode && mTrackState == Track::State::ACTIVE) {
        processWorkout();
    }

    // Update GUI
    SDK::send_msg<CustomMessage::TrackDataUpd>(mKernel, mTrackData);


    if (mTrackState == Track::State::ACTIVE) {
        // Feed the outdoor stride calibrator from the latest latched values,
        // inline at the 1 Hz record-write point and before the FIT write.
        // HybridX Run: never from a treadmill run (it learns from GPS speed only).
        if (!mTreadmill) {
            SDK::Calibration::CalibratorSample cs;
            cs.gps_speed_ms           = mSpeedFilter.getInstantSpeed();
            cs.gps_speed_valid        = mSpeedFilter.hasCurrentSample();
            cs.gps_fix_dead_reckoning = mGpsDeadReckoning;
            cs.cadence_spm            = mRunningCadence.cadenceSpm;
            cs.cadence_valid          = mRunningCadence.cadenceValid;
            cs.grade_pct              = mGradeData.gradePct;
            cs.grade_valid            = mGradeData.gradeValid;

            const std::time_t nowUtc = mTimeCounter.getCurrent();
            cs.delta_t_s = (mLastCalibUtc == 0)
                ? 1.0f
                : static_cast<float>(nowUtc - mLastCalibUtc);
            mLastCalibUtc = nowUtc;

            mCalibrator.ingestSample(cs);
        }

        // Save record to the FIT file
        ActivityWriter::RecordData fitRecord = prepareRecordData();
        mActivityWriter.addRecord(fitRecord);

        mSessionNotEmpty = true;    // Session has at least one record
        mLapNotEmpty = true;        // Lap has at least one record

        // Next lap
        bool  switchLap        = false;
        float autoLapDistanceM = 0.0f;  // >0 marks a grid-aligned distance auto-lap
        switch (mLapDivSource) {
        case LapDivSource::DISTANCE: {
            const float target = Settings::Alerts::Distance::toMeters(mSettings.alertDistanceId, mIsImperial);
            if (mDistanceCounter.getLapValueActive() >= target) {
                switchLap        = true;
                autoLapDistanceM = target;
            }
            break;
        }
        case LapDivSource::TIME:
            switchLap = static_cast<uint32_t>(mTimeCounter.getLapValueActive()) >= Settings::Alerts::Time::toSeconds(mSettings.alertTimeId);
            break;

        case LapDivSource::OFF:
        default:
            break;
        }

        if (switchLap) {
            // A distance auto-lap is recorded at exactly the target distance,
            // with the overshoot carried into the next lap. Before saveLap()
            // (which increments lapNum and resets the lap counters), refresh the
            // lap fields the lap-alert popup reads so its pace is computed over
            // that same grid distance -- the live snapshot pushed earlier this
            // tick holds the small overshoot, whose pace would disagree with the
            // lap's whole-second duration. lapTime is still the completed lap's.
            if (autoLapDistanceM > 0.0f) {
                mTrackData.lapDistance = autoLapDistanceM;
                mTrackData.avgLapSpeed = speedFromTotals(autoLapDistanceM,
                                                         static_cast<float>(mTrackData.lapTime));
                mTrackData.lapPace     = getPace(mTrackData.avgLapSpeed, mSpeedCounter.getMinValid());
                SDK::send_msg<CustomMessage::TrackDataUpd>(mKernel, mTrackData);
            }

            LapEnd end;
            end.trigger = mLapDivSource == LapDivSource::DISTANCE
                              ? SDK::Fit::LapTrigger::Distance
                              : SDK::Fit::LapTrigger::Time;
            saveLap(end, autoLapDistanceM);
            SDK::send_msg<CustomMessage::LapEnded>(mKernel, mTrackData.lapNum);
            notifyLapEnd();
        }

    }

}

void Service::saveLap(const LapEnd& end, float autoLapDistanceM)
{
    // The time counter counts whole seconds. A workout step that ran out
    // ended between two of them: what came after its end (end.carryMs) goes
    // to the next lap, and this lap gets what the last one handed it.
    const uint32_t countedMs = static_cast<uint32_t>(mTimeCounter.getLapValueActive()) * 1000u + mLapCarryMs;
    const uint32_t lapMs     = countedMs > end.carryMs ? countedMs - end.carryMs : 0u;
    const float    lapTime   = static_cast<float>(lapMs) / 1000.0f;
    const int32_t  shiftMs   = static_cast<int32_t>(mLapCarryMs) - static_cast<int32_t>(end.carryMs);
    mLapCarryMs = end.carryMs;

    // A distance auto-lap (autoLapDistanceM > 0) is recorded as exactly the
    // target distance; the overshoot is carried into the next lap below. This
    // keeps lap boundaries on the km/mi grid and makes the reported lap pace
    // agree with the lap duration. A workout step that ran out does the same
    // with what was run beyond its end.
    const bool  gridLap     = autoLapDistanceM > 0.0f;
    const bool  stepLap     = end.ranOut;
    const float counted     = mDistanceCounter.getLapValueActive();
    const float lapDistance = gridLap ? autoLapDistanceM
                            : stepLap ? std::min(end.stepM, counted)
                                      : counted;
    const float lapSpeed    = speedFromTotals(lapDistance, lapTime);

    // Accumulate lap into summary. Its whole seconds are rounded, as the
    // summary rounds the pace, so a 1 km lap's time and pace read the same.
    mSummary.laps.push_back({
        static_cast<std::time_t>((lapMs + 500u) / 1000u),
        lapDistance,
        getPace(lapSpeed, mSpeedCounter.getMinValid())
    });

    // Save lap to the FIT file
    ActivityWriter::LapData fitLap{};

    // Every user stop pauses first -- the GUI pauses on entering the stop menu
    // and the confirm needs a hold -- so the span between that pause and the
    // save is UI time, not activity time. End at the pause instant and trim the
    // same tail from the elapsed span. A mid-activity lap is not paused, so both
    // calls are no-ops there -- though only the GUI guarantees that: the
    // ManualLap handler and the intervals phase advance do not check the state.
    const std::time_t endUtc  = mTimeCounter.getEndValue();
    const std::time_t tailSec = mTimeCounter.getTrailingPause();

    fitLap.timestamp = endUtc;
    fitLap.timeStart = mTimeCounter.getCurrent() - mTimeCounter.getLapValueTotal();
    fitLap.duration  = lapTime;
    fitLap.elapsed   = std::max(static_cast<float>(mTimeCounter.getLapValueTotal() - tailSec)
                                    + static_cast<float>(shiftMs) / 1000.0f,
                                0.0f);

    fitLap.distance  = lapDistance;

    fitLap.speedAvg  = lapSpeed;
    fitLap.speedMax  = mSpeedCounter.getLapMaximum();

    fitLap.hrAvg     = mHrCounter.getLapAverage();
    fitLap.hrMax     = mHrCounter.getLapMaximum();

    fitLap.ascent    = mAltitudeCounter.getLapAscent();
    fitLap.descent   = mAltitudeCounter.getLapDescent();

    fitLap.cadenceAvgSpm  = static_cast<float>(mForm.lapCadenceAvgX10()) / 10.0f;
    fitLap.stepLengthAvgM = static_cast<float>(mForm.lapStepAvgMm()) / 1000.0f;

    fitLap.wktStepIndex = end.wktStepIndex;
    fitLap.intensity    = end.intensity;
    fitLap.trigger      = end.trigger;

    mActivityWriter.addLap(fitLap);
    mTrackData.lapNum++;

    LOG_INFO("Lap_%u saved. UTC: %u\n", mTrackData.lapNum, static_cast<uint32_t>(mTimeCounter.getCurrent()));
    LOG_INFO("Time: %.3f / %u s\n", lapTime, static_cast<uint32_t>(mTimeCounter.getLapValueTotal()));
    LOG_INFO("Distance: %.3f m\n", lapDistance);
    LOG_INFO("Speed: %.3f / %.3f m/s\n", lapSpeed, mSpeedCounter.getLapMaximum());
    LOG_INFO("Heart rate: %.0f / %.0f bpm\n", mHrCounter.getLapAverage(), mHrCounter.getLapMaximum());
    LOG_INFO("Ascent/Descent: %.1f / %.1f m\n", mAltitudeCounter.getLapAscent(), mAltitudeCounter.getLapDescent());

    // Reset lap counters
    mTimeCounter.resetLap();
    if (gridLap || stepLap) {
        mDistanceCounter.advanceLap(lapDistance);
    } else {
        mDistanceCounter.resetLap();
    }
    mSpeedCounter.resetLap();
    mHrCounter.resetLap();
    mAltitudeCounter.resetLap();
    mForm.resetLap();

    // Clear track data
    mTrackData.lapTime = 0;
    mTrackData.lapDistance = 0.0f;
    mTrackData.maxLapSpeed = 0.0f;
    mTrackData.avgLapSpeed = 0.0f;
    mTrackData.avgLapHR = 0.0f;
    mTrackData.maxLapHR = 0.0f;

    mLapNotEmpty = false;
}

void Service::buildPartialSummary()
{
    // Same end instant as the FIT session, so the .json summary and the
    // .fit for one activity do not disagree by the trimmed tail.
    mSummary.utc       = mTimeCounter.getEndValue();
    mSummary.time      = mTimeCounter.getValueActive();
    mSummary.distance  = mDistanceCounter.getValueActive();
    mSummary.speedAvg  = speedFromTotals(mSummary.distance, mSummary.time);
    mSummary.elevation = mAltitudeCounter.getAscent();
    mSummary.paceAvg   = getPace(mSummary.speedAvg, mSpeedCounter.getMinValid());
    mSummary.hrMax     = mHrCounter.getMaximum();
    mSummary.hrAvg     = mHrCounter.getAverage();
    mSummary.cadenceAvgSpm   = static_cast<uint16_t>((mForm.cadenceAvgX10() + 5u) / 10u);
    mSummary.stepLengthAvgMm = mForm.stepAvgMm();
    mSummary.map       = mTrackMapBuilder.build(skMapMaxPoints);
}

void Service::stopTrack(bool discard)
{
    if (mTrackState == Track::State::INACTIVE) {
        return;
    }

    // HybridX Run: the run's training load (hybridx-link TrainingLoad.hpp), Edwards' TRIMP from
    // RunStats' time in each of the watch's zones. Taken now: a treadmill run is saved later,
    // after its distance is entered, when RunStats has gone.
    mLastLoad = 0;
    if (mRunStats) {
        const RunVo2::RunStatsResult r = mRunStats->result();
        if (r.zoneCount > 0) {
            mLastLoad = HybridXLink::edwardsLoad(r.zoneSec);
        }
    }

    if (!discard && mSessionNotEmpty) {

        if (mTrackState != Track::State::PAUSED) {
            mActivityWriter.pause(mTimeCounter.getCurrent());
        }

        if (mLapNotEmpty) {
            // The lap that ends the activity: a workout step's, if one is
            // still running.
            const LapEnd end = (mIntervalsMode || mWorkoutMode) && mEngine.status().running
                ? workoutLap(mEngine.status().step, SDK::Fit::LapTrigger::SessionEnd)
                : LapEnd{SDK::Fit::LapTrigger::SessionEnd};
            saveLap(end);
        }

        // No final record: the activity ends at the pause instant below, so a
        // record stamped at save time would fall outside the session. The
        // battery sample it used to carry goes with it.

        buildPartialSummary();

        // Save summary
        if (!mActivitySummarySerializer.save(mSummary)) {
            LOG_ERROR("Can't save activity summary\n");
        }
        SDK::send_msg<CustomMessage::Summary>(mKernel, &mSummary);
        sendRunStats();

        // Save FIT file
        ActivityWriter::TrackData fitTrack{};

        // The activity ended when the user paused; see saveLap().
        const std::time_t endUtc  = mTimeCounter.getEndValue();
        const std::time_t tailSec = mTimeCounter.getTrailingPause();

        fitTrack.timestamp = endUtc;
        fitTrack.timeStart = mTimeCounter.getCurrent() - mTimeCounter.getValueTotal();
        fitTrack.duration  = mTimeCounter.getValueActive();
        fitTrack.elapsed   = mTimeCounter.getValueTotal() - tailSec;

        fitTrack.distance  = mDistanceCounter.getValueActive();

        fitTrack.speedAvg  = speedFromTotals(fitTrack.distance, fitTrack.duration);
        fitTrack.speedMax  = mSpeedCounter.getMaximum();

        fitTrack.hrAvg     = mHrCounter.getAverage();
        fitTrack.hrMax     = mHrCounter.getMaximum();

        fitTrack.ascent    = mAltitudeCounter.getAscent();
        fitTrack.descent   = mAltitudeCounter.getDescent();

        fitTrack.cadenceAvgSpm  = static_cast<float>(mForm.cadenceAvgX10()) / 10.0f;
        fitTrack.stepLengthAvgM = static_cast<float>(mForm.stepAvgMm()) / 1000.0f;

        if (mTreadmill) {
            // HybridX Run: a treadmill run. No VO2max; the session waits for the distance the
            // treadmill's console shows (the GUI asks; finishTreadmill() closes the file).
            fitTrack.treadmill = true;
            mPendingTrack      = fitTrack;
            mTreadEstimateM    = fitTrack.distance;           // what the counters hold: assumed belt speed and estimate
            mTreadModelM       = mTreadEstimator.distanceM();   // the stride model's own: what it learns against
            const float* hist  = mTreadEstimator.stepHistogram();
            for (size_t i = 0; i < SDK::Calibration::StrideLut::kBinCount; ++i) {
                mTreadSteps[i] = hist[i];
            }
            mAwaitingDistance = true;
            SDK::send_msg<CustomMessage::TreadmillAsk>(mKernel, mTreadEstimateM);
            LOG_INFO("Treadmill run: waiting for the distance (estimate %lu m, cadence model %lu m, %s)\n",
                     static_cast<unsigned long>(mTreadEstimateM + 0.5f), static_cast<unsigned long>(mTreadModelM + 0.5f),
                     mBeltUsed ? "belt speeds assumed" : "all from cadence");
            // X Training: the plan counts the session now, so the Saved screen can say so before the distance
            // is asked for (it needs the time and whether it ran to its end, not the distance).
            if (mPlannedRun) {
                recordPlannedRun(fitTrack);
            }
        } else {
            closeActivity(fitTrack);
        }
    } else {
        mActivityWriter.discard();
    }

    mTrackState  = Track::State::INACTIVE;
    mWorkoutMode = false;
    mRunStats.reset();   // the last message to the GUI carried its numbers; the 4 KB goes back
    LOG_INFO("Track stopped. UTC: %u\n", static_cast<uint32_t>(mTimeCounter.getEndValue()));
    LOG_INFO("Time: %u / %u s\n", static_cast<uint32_t>(mTimeCounter.getValueActive()), static_cast<uint32_t>(mTimeCounter.getValueTotal()));
    LOG_INFO("Distance: %.3f m\n", mDistanceCounter.getValueActive());
    LOG_INFO("Speed: %.3f / %.3f m/s\n", speedFromTotals(mDistanceCounter.getValueActive(), mTimeCounter.getValueActive()), mSpeedCounter.getMaximum());
    LOG_INFO("Heart rate: %.0f / %.0f bpm\n", mHrCounter.getAverage(), mHrCounter.getMaximum());
    LOG_INFO("Ascent/Descent: %.1f / %.1f m\n", mAltitudeCounter.getAscent(), mAltitudeCounter.getDescent());

    SDK::send_msg<CustomMessage::TrackStateUpd>(mKernel, mTrackState);

    // Persist the outdoor stride LUT synchronously before the task tears down
    // (only writes if >= 1 sample was accepted this session). finalise()
    // returns false both when nothing was accepted (nothing to persist) and on
    // a real write failure; only the latter is worth flagging, so gate the log
    // on having had accepted samples this session.
    const bool hadCalibData = mCalibrator.acceptedThisSession() > 0;
    if (!mCalibrator.finalise() && hadCalibData) {
        LOG_ERROR("Stride calibrator finalise failed; LUT not persisted\n");
    }

    // X Training: what Today says changes with a session saved (done, a new 5K to answer): say it
    // again now, not at the next start of the app. After the calibrator is saved (that is what must not
    // be lost), and not at all when the app is being stopped: the GUI is gone, and the plan itself was
    // saved when the session was recorded (the glance's file follows at the next open).
    if (mPlan.active() && !mAppStopping) {
        updateToday();
        sendPlanToday();
    }

    disconnect();
}

void Service::sendStreakLine()
{
    // The Streak line (hybridx-link StreakNow): this week as HybridX Streak last saved it, plus
    // what the HybridX apps saved since, this one included, by Streak's own rules. Once, after a
    // save; the buffer is on the heap (the service stack is small).
    using namespace HybridXLink;
    auto msg = SDK::make_msg<CustomMessage::StreakLineUpd>(mKernel);
    if (!msg) {
        return;
    }
    msg->load = mLastLoad;   // the Saved screen's "Load 39", with or without a Streak line
    std::unique_ptr<char[]> buf(new (std::nothrow) char[kMaxBytes]);
    StreakNow now;
    bool have = false;
    for (int backup = 0; buf && backup < 2 && !have; ++backup) {
        const size_t len = RunVo2::SafeFile::read(mKernel.fs, kStreakNowPath, backup != 0, buf.get(), kMaxBytes);
        have = len > 0 && decodeStreakNow(buf.get(), len, now);
    }
    if (have) {
        const std::tm t = mTimeTracker.getLocalTime(std::time(nullptr));
        const int32_t today = static_cast<int32_t>(
            calendarSeconds(t.tm_year + 1900, t.tm_mon + 1, t.tm_mday, 0, 0, 0) / 86400);
        StreakProjector projector(now, today);
        ActivityFile file;
        for (uint8_t s = 0; s < kSlotCount; ++s) {
            for (int backup = 0; backup < 2; ++backup) {
                const size_t len = RunVo2::SafeFile::read(mKernel.fs, kSlotPaths[s], backup != 0, buf.get(), kMaxBytes);
                if (len > 0 && decode(buf.get(), len, file)) {
                    projector.add(file);
                    break;
                }
            }
        }
        const StreakLine line = projector.result();
        msg->show = formatStreakLine(line, msg->line1, sizeof(msg->line1), msg->line2, sizeof(msg->line2));
        LOG_INFO("Streak line: \"%s\" \"%s\"\n", msg->line1, msg->line2);
        // Where form stands after this session (Streak NOTES "S10"): empty without Streak's load
        // window (a Streak from before it) or while it is still learning.
        formatStreakForm(line, msg->form, sizeof(msg->form));
        LOG_INFO("Streak form: \"%s\"\n", msg->form);
    } else {
        LOG_INFO("Streak line: none (no streak_now.json)\n");
    }
    msg.send();
}

bool Service::closeActivity(const ActivityWriter::TrackData& track)
{
    if (!mActivityWriter.stop(track)) {
        LOG_ERROR("activity save failed\n");
        // Do NOT notify: the .fit is left unfinished, so the crash-recovery
        // marker (if any) stays for the next boot to finalize.
        return false;
    }
    notifyNewActivity();
    if (mPlannedRun) {
        recordPlannedRun(track);   // X Training: only for a session whose .fit is safely saved
    }
#ifndef XTRAINING_DEV_BUILD
    writeActivityLink(track);   // for HybridX Streak: X Training's own slot (TP4)
    saveVo2Windows();           // for HybridX Run's VO2max (TP4)
#else
    // X Training Dev (a side-by-side test copy): never write the family's shared files.
    LOG_INFO("X Training Dev: no activity link or VO2max windows written\n");
#endif
    mVo2Windows.reset();        // the 3 KB goes back until the next run
    sendStreakLine();
    // A scheduled workout counts as done only once its activity is
    // saved, and only if completion was reached. started() again
    // first: if the record could not be saved when the run began,
    // the one held is still the workout before, and completed()
    // would mark that one.
    if (mWorkoutReachedEnd && mWorkoutDate != 0
        && !(mSchedule.started(mWorkoutDate, mWorkoutFile) && mSchedule.completed())) {
        LOG_ERROR("Can't save the workout schedule state\n");
    }
    return true;
}

// -- HybridX Run: the end of a treadmill run (docs/NOTES.md "Treadmill") -----------------------

void Service::handleEvent(const CustomMessage::TreadmillDistance& event)
{
    finishTreadmill(event.metres);
}

void Service::finishTreadmill(float metres)
{
    if (!mAwaitingDistance) {
        return;
    }
    mAwaitingDistance = false;

    // The SDK's model decides the distance for the file: the entry if it passes its sanity
    // gates, else the estimate (0 = skipped). It learns from the entry only in its top tier.
    // The model learns against its own estimate from the steps; what the file takes is decided here when belt
    // speeds were assumed (the estimate offered, and the picker's band, are the run's total then).
    const SDK::Calibration::CadenceStrideModel::CalibrationResult res =
        mTreadModel.applyPostRunCalibration(mTreadSteps, mTreadModelM, metres > 0.0f ? metres : 0.0f);
    float finalM = res.distanceForFitM;
    if (mBeltUsed) {
        namespace Cfg = SDK::Calibration::Config;
        const bool inBand = metres >= Cfg::kDActualRatioMin * mTreadEstimateM && metres <= Cfg::kDActualRatioMax * mTreadEstimateM;
        finalM = (metres > 0.0f && inBand) ? metres : mTreadEstimateM;
    }
    const RunVo2::Treadmill::Totals t = RunVo2::Treadmill::correct(
        mTreadEstimateM, finalM, static_cast<float>(mPendingTrack.duration), mPendingTrack.speedMax);

    mPendingTrack.distance          = t.distanceM;
    mPendingTrack.speedAvg          = t.speedAvg;
    mPendingTrack.speedMax          = t.speedMax;
    mPendingTrack.distanceEstimateM = mTreadEstimateM;

    // The summary takes the same totals (its laps stay as recorded, as the FIT's do).
    mSummary.distance = t.distanceM;
    mSummary.speedAvg = t.speedAvg;
    mSummary.paceAvg  = getPace(t.speedAvg, mSpeedCounter.getMinValid());
    if (!mActivitySummarySerializer.save(mSummary)) {
        LOG_ERROR("Can't save activity summary\n");
    }
    SDK::send_msg<CustomMessage::Summary>(mKernel, &mSummary);

    closeActivity(mPendingTrack);
    LOG_INFO("Treadmill run saved: %lu m (estimate %lu m, entered %lu m, accepted %u, learned %u)\n",
             static_cast<unsigned long>(t.distanceM + 0.5f), static_cast<unsigned long>(mTreadEstimateM + 0.5f),
             static_cast<unsigned long>(metres > 0.0f ? metres + 0.5f : 0.0f),
             res.dActualAccepted ? 1u : 0u, res.deltaLutUpdated ? 1u : 0u);
}

void Service::pauseTrack(bool pause)
{
    if (mTrackState == Track::State::INACTIVE) {
        return;
    }

    if (pause && mTrackState == Track::State::ACTIVE) {
        mTimeCounter.pause();
        mDistanceCounter.pause();
        mSpeedCounter.pause();
        mHrCounter.pause();
        mAltitudeCounter.pause();

        mActivityWriter.pause(mTimeCounter.getCurrent());

        mCalibrator.pause();   // stop ingesting, reset steady-state counter
        if (mTreadmill) {
            mTreadEstimator.pause();   // HybridX Run: halt the integration; speed -> 0
        }

        mTrackState = Track::State::PAUSED;
        LOG_INFO("Track paused. UTC: %u\n", static_cast<uint32_t>(mTimeCounter.getCurrent()));
        SDK::send_msg<CustomMessage::TrackStateUpd>(mKernel, mTrackState);

        buildPartialSummary();
        SDK::send_msg<CustomMessage::Summary>(mKernel, &mSummary);
        sendRunStats();
    } else if (!pause && mTrackState == Track::State::PAUSED) {
        mTimeCounter.resume();
        mDistanceCounter.resume();
        mSpeedCounter.resume();
        // Drop the pre-pause samples: they describe the effort before the break.
        // The scale factor is NOT dropped -- it describes how far this receiver
        // is drifting in these conditions, which a stop does not change, and
        // re-earning it would leave the readout uncorrected meanwhile.
        mSpeedFilter.resetHistory();
        mHrCounter.resume();
        if (mWorkoutMode) {
            // Live speed starts again from nothing: blend from it afresh.
            mSpeedGauge.resume();
            mHrGauge.resume();
        }
        mAltitudeCounter.resume();

        mActivityWriter.resume(mTimeCounter.getCurrent());

        mCalibrator.resume();  // restart steady-state counter from zero
        mLastCalibUtc = 0;     // avoid a spurious cross-pause delta_t
        if (mTreadmill) {
            mTreadEstimator.resume();
            mLastTreadUtc = 0;   // likewise for the treadmill integration
        }

        mTrackState = Track::State::ACTIVE;
        LOG_INFO("Track resumed. UTC: %u\n", static_cast<uint32_t>(mTimeCounter.getCurrent()));
        SDK::send_msg<CustomMessage::TrackStateUpd>(mKernel, mTrackState);
    }
}

Service::LapDivSource Service::getLapDivSource()
{
    if (mSettings.alertDistanceId != Settings::Alerts::Distance::ID_OFF) {
        return LapDivSource::DISTANCE;
    }

    if (mSettings.alertTimeId != Settings::Alerts::Time::ID_OFF) {
        return LapDivSource::TIME;
    }

    return LapDivSource::OFF;
}

void Service::onWristTilt(uint32_t timestampMs)
{
    LOG_DEBUG("Wrist Tilt detected\n");
    backlightOn();
}


// =============================================================================
// Interval training
// =============================================================================

void Service::handleEvent(const CustomMessage::IntervalsNextPhase& /*event*/)
{
    nextStep();
}

void Service::nextStep()
{
    if (mTrackState != Track::State::ACTIVE || !(mIntervalsMode || mWorkoutMode)) {
        return;
    }
    const auto how = mEngine.next(activeTimeMs(), activeDistanceCm());
    if (how == SDK::Workout::Engine::Change::None) {
        return;
    }
    if (mIntervalsMode) {
        onIntervalsStepEnded(how);
    } else {
        onWorkoutStepEnded(how);
    }
}

uint32_t Service::activeTimeMs() const
{
    return static_cast<uint32_t>(mTimeCounter.getValueActive()) * 1000u;
}

uint32_t Service::activeDistanceCm() const
{
    const float meters = mDistanceCounter.getValueActive();
    return meters > 0.0f ? static_cast<uint32_t>(meters * 100.0f) : 0u;
}

void Service::startIntervals()
{
    const Settings::Intervals& cfg = mSettings.intervals;

    LOG_DEBUG("Intervals cfg: repeats=%u warmUp=%u coolDown=%u lastRest=%u "
             "runMetric=%u runTime=%u runDist=%.1f "
             "restMetric=%u restTime=%u restDist=%.1f\n",
             cfg.repeatsNum, cfg.warmUp, cfg.coolDown, cfg.lastRest,
             cfg.runMetric, cfg.runTime, cfg.runDistance,
             cfg.restMetric, cfg.restTime, cfg.restDistance);

    // A zero time or distance leaves the phase open, as before.
    const auto phase = [](Settings::Intervals::Metric metric, uint32_t timeSec, float distanceM) {
        using End = SDK::Workout::IntervalsSpec::Phase::End;
        SDK::Workout::IntervalsSpec::Phase ph;
        if (metric == Settings::Intervals::TIME && timeSec > 0) {
            ph.end    = End::Time;
            ph.timeMs = timeSec * 1000u;
        } else if (metric == Settings::Intervals::DISTANCE && distanceM > 0.0f) {
            ph.end        = End::Distance;
            ph.distanceCm = static_cast<uint32_t>(std::lround(distanceM * 100.0f));
        }
        return ph;
    };

    mIntervalsSpec          = SDK::Workout::IntervalsSpec{};
    mIntervalsSpec.repeats  = cfg.repeatsNum;
    mIntervalsSpec.run      = phase(cfg.runMetric, cfg.runTime, cfg.runDistance);
    mIntervalsSpec.rest     = phase(cfg.restMetric, cfg.restTime, cfg.restDistance);
    mIntervalsSpec.warmUp   = cfg.warmUp;
    mIntervalsSpec.coolDown = cfg.coolDown;
    mIntervalsSpec.lastRest = cfg.lastRest;
    mIntervalsLayout = SDK::Workout::buildIntervals(mIntervalsSpec, mProgram);
    mEngine.start(mProgram, 0, 0);
    mLeadIn.stepStarted();

    mTrackData.intervals = Track::IntervalsData{};
    // totalRepeats is the literal number of RUN-REST cycles the user selected.
    // repeatsNum == 0 means 'Open' (unlimited): totalRepeats stays 0 and the GUI
    // shows just the current repeat with no total.
    mTrackData.intervals.totalRepeats = cfg.repeatsNum;
    updateIntervalsData();
}

void Service::processIntervals()
{
    if (mIntervalsCompleted) {
        return;
    }

    const float speedMs = mSpeedFilter.getSpeed();
    const uint32_t speedMmps = speedMs > 0.0f ? static_cast<uint32_t>(speedMs * 1000.0f) : 0u;
    const auto how = mEngine.update(activeTimeMs(), activeDistanceCm(), speedMmps,
                                    mSpeedFilter.hasCurrentSample());
    if (how != SDK::Workout::Engine::Change::None) {
        onIntervalsStepEnded(how);
        return;
    }
    updateIntervalsData();

    // A beep each second as a timed or measured phase nears its end.
    if (mLeadIn.tick(mEngine.status())) {
        playBuzzerPattern(skLeadInBeepMs);
    }
}

void Service::onIntervalsStepEnded(SDK::Workout::Engine::Change how)
{
    mLeadIn.stepStarted();

    // The step that ended is recorded as its own lap, before the next begins.
    // An automatic end means its time or distance ran out.
    if (mLapNotEmpty) {
        saveLap(endedStepLap(how));
    }

    if (mEngine.status().finished) {
        LOG_INFO("Intervals: workout completed\n");

        // The programmed workout is done, but the session keeps running so the
        // user can record additional manual laps and end it themselves. Drop out
        // of intervals mode so the track screen reverts to normal faces and R2
        // records a lap (not a phase advance).
        mIntervalsCompleted = true;
        mIntervalsMode = false;
        mTrackData.intervalsMode = false;

        notifyStepChange();
        SDK::send_msg<CustomMessage::IntervalsWorkoutCompleted>(mKernel);
        return;
    }

    // Every change of phase alerts the same way, whether the phase ran out
    // or the runner moved on with R2.
    updateIntervalsData();
    SDK::send_msg<CustomMessage::IntervalsPhaseAlert>(mKernel, mTrackData.intervals);
    notifyStepChange();
}

Track::IntervalsPhase Service::intervalsPhase(uint16_t step) const
{
    if (step == mIntervalsLayout.warmUp) {
        return Track::IntervalsPhase::WARM_UP;
    }
    if (step == mIntervalsLayout.coolDown) {
        return Track::IntervalsPhase::COOL_DOWN;
    }
    if (step == mIntervalsLayout.rest) {
        return Track::IntervalsPhase::REST;
    }
    return Track::IntervalsPhase::RUN;
}

void Service::updateIntervalsData()
{
    const SDK::Workout::Engine::Status& st = mEngine.status();
    const SDK::Workout::Step&           step = mProgram.steps[st.step];
    Track::IntervalsData&               iv   = mTrackData.intervals;

    iv.phase = intervalsPhase(st.step);
    switch (step.end) {
    case SDK::Workout::StepEnd::Time:
        iv.metric        = Track::IntervalsMetric::TIME_REMAINING;
        iv.phaseTimerSec = static_cast<std::time_t>(st.remainingMs / 1000u);
        iv.distRemaining = 0.0f;
        break;
    case SDK::Workout::StepEnd::Distance:
        iv.metric        = Track::IntervalsMetric::DISTANCE;
        iv.phaseTimerSec = 0;
        iv.distRemaining = static_cast<float>(st.remainingCm) / 100.0f;
        break;
    default:
        iv.metric        = Track::IntervalsMetric::TIME_OPEN;
        iv.phaseTimerSec = static_cast<std::time_t>(st.stepTimeMs / 1000u);
        iv.distRemaining = 0.0f;
        break;
    }

    const uint32_t repeat = SDK::Workout::intervalsRepeat(mIntervalsSpec, mIntervalsLayout, st);
    iv.repeat = static_cast<uint8_t>(std::min<uint32_t>(repeat, UINT8_MAX));
}

Service::LapEnd Service::workoutLap(uint16_t step, SDK::Fit::LapTrigger trigger) const
{
    LapEnd end;
    end.trigger = trigger;
    uint16_t index = 0;
    if (SDK::Workout::fitStepIndex(mProgram, step, index)) {
        end.wktStepIndex = index;
        // As the file gave it; a file that left it out gets the step's kind.
        const SDK::Workout::Step& s = mProgram.steps[step];
        if (s.raw.intensity != static_cast<uint8_t>(SDK::Fit::Intensity::Invalid)) {
            end.intensity = static_cast<SDK::Fit::Intensity>(s.raw.intensity);
        } else {
            switch (s.intensity) {
            case SDK::Workout::Intensity::Rest:     end.intensity = SDK::Fit::Intensity::Rest; break;
            case SDK::Workout::Intensity::Warmup:   end.intensity = SDK::Fit::Intensity::Warmup; break;
            case SDK::Workout::Intensity::Cooldown: end.intensity = SDK::Fit::Intensity::Cooldown; break;
            default:                                end.intensity = SDK::Fit::Intensity::Active; break;
            }
        }
    }
    return end;
}

Service::LapEnd Service::endedStepLap(SDK::Workout::Engine::Change how) const
{
    const SDK::Workout::Engine::Ended& ended = mEngine.ended();
    LapEnd end = workoutLap(ended.step, lapTrigger(how, ended.step));

    // The engine was given these same totals this tick, and a step that ran
    // out ended short of them; one ended by hand ends here. Its distance is
    // the engine's, so a distance step's lap is exactly that distance.
    if (how == SDK::Workout::Engine::Change::Auto) {
        const uint32_t nowMs = activeTimeMs();
        end.ranOut  = true;
        end.carryMs = ended.atTimeMs < nowMs ? nowMs - ended.atTimeMs : 0u;
        end.stepM   = static_cast<float>(ended.distanceCm) / 100.0f;
    }
    return end;
}

SDK::Fit::LapTrigger Service::lapTrigger(SDK::Workout::Engine::Change how, uint16_t step) const
{
    // An automatic end means the step's time or distance ran out.
    if (how != SDK::Workout::Engine::Change::Auto) {
        return SDK::Fit::LapTrigger::Manual;
    }
    return mProgram.steps[step].end == SDK::Workout::StepEnd::Distance
               ? SDK::Fit::LapTrigger::Distance
               : SDK::Fit::LapTrigger::Time;
}

void Service::notifyStepChange()
{
    LOG_DEBUG("Step change\n");

    // The alert screen, then the next one: keep the backlight on for both.
    backlightOn(skBacklightTimeout * 2);
    playVibroPattern(SDK::Message::RequestVibroPlay::Effect::SHORT_DOUBLE_CLICK_STRONG_1_100);
    playBuzzerPattern(150, 2);
}


// =============================================================================
// Structured workouts
// =============================================================================

SDK::Workout::Ymd Service::localDate()
{
    // The watch's clock before 2026-01-01 was never set: the same floor as the glance's, so that a
    // plan is never made on a date the glance would not believe (and then marked wholly missed
    // when the real date arrives).
    constexpr int64_t kClockFloorUtc = 1767225600;
    const std::time_t utc = std::time(nullptr);
    if (static_cast<int64_t>(utc) < kClockFloorUtc) {
        return 0;
    }
    const std::tm t = mTimeTracker.getLocalTime(utc);
    const int year = t.tm_year + 1900;
    return static_cast<SDK::Workout::Ymd>(year) * 10000u
         + static_cast<SDK::Workout::Ymd>(t.tm_mon + 1) * 100u
         + static_cast<SDK::Workout::Ymd>(t.tm_mday);
}

void Service::scanWorkouts()
{
    // The GUI keeps a pointer to the list, and the scan reads each file into
    // mProgram, so the list is only built while no run is going.
    if (mTrackState == Track::State::INACTIVE) {
        mSchedule.load();
        mLibrary.scan(mKernel.fs, localDate(), mReader, mProgram);
        LOG_INFO("Workouts: %u listed, %u left out of a full list\n",
                 static_cast<unsigned>(mLibrary.size()), static_cast<unsigned>(mLibrary.dropped()));
    }
}

void Service::sendWorkoutList()
{
    // Today's workout is offered at launch unless it was completed.
    uint16_t today = CustomMessage::WorkoutList::kNoToday;
    const size_t t = mLibrary.today();
    if (t != SDK::Workout::Library::kNone
        && !mSchedule.isCompleted(mLibrary.entry(t).date, mLibrary.entry(t).file)) {
        today = static_cast<uint16_t>(t);
    }
    SDK::send_msg<CustomMessage::WorkoutList>(mKernel, &mLibrary, today);
}

bool Service::readWorkout(uint16_t index)
{
    char path[SDK::Interface::IFileSystem::skMaxPathLen];
    if (index >= mLibrary.size() || !mLibrary.path(index, path, sizeof(path))) {
        return false;
    }
    auto file = mKernel.fs.file(path);
    if (!file) {
        return false;
    }
    const auto result = mReader.read(*file, mProgram);
    if (result != SDK::Fit::FitWorkoutReader::Result::Ok) {
        LOG_WARNING("Can't read %s: %s\n", path, SDK::Fit::FitWorkoutReader::resultName(result));
        return false;
    }
    return true;
}

void Service::handleEvent(const CustomMessage::WorkoutDetailsRequest& event)
{
    // Only before a run: during one, mProgram holds the workout being run.
    if (event.index == CustomMessage::WorkoutDetailsRequest::kPlanDay) {
        // X Training: a day of the plan (0: today). Start builds today's again.
        const bool ok = buildPlanDay(event.date != 0 ? event.date : localDate());
        SDK::send_msg<CustomMessage::WorkoutDetails>(mKernel, event.index, ok ? &mProgram : nullptr,
                                                    ok ? mSessionMeta.beltMmps : nullptr);
        return;
    }
    const bool ok = mTrackState == Track::State::INACTIVE && readWorkout(event.index);
    SDK::send_msg<CustomMessage::WorkoutDetails>(mKernel, event.index, ok ? &mProgram : nullptr);
}

bool Service::startWorkout(uint16_t index)
{
    // Read again: the file may have changed since the list was made.
    if (!readWorkout(index)) {
        LOG_WARNING("Workout %u not started; this is a free run\n", static_cast<unsigned>(index));
        return false;
    }
    mEngine.start(mProgram, 0, 0);
    mLeadIn.stepStarted();
    startWorkoutStep();

    const SDK::Workout::Library::Entry& e = mLibrary.entry(index);
    if (e.date != 0) {
        mWorkoutDate = e.date;
        std::memcpy(mWorkoutFile, e.file, sizeof(mWorkoutFile));
        if (!mSchedule.started(e.date, e.file)) {
            LOG_ERROR("Can't save the workout schedule state\n");
        }
    }
    LOG_INFO("Workout started: %s\n", mProgram.name);
    return true;
}

bool Service::hasTrustedHr() const
{
    return mHrCounter.getCurrent() > 20 && mTrackData.hrTrustLevel >= 1 && mTrackData.hrTrustLevel <= 3;
}

bool Service::hrBand(const SDK::Workout::Step& step, float& low, float& high) const
{
    // Zone n is [threshold n-1, threshold n); the last threshold is maximum HR.
    const float maxHr = mHrThresholds[CustomMessage::kHrThresholdsCount - 1];
    switch (step.hrKind) {
    case SDK::Workout::HeartRateTarget::Zone:
        if (step.hrZone < 1 || step.hrZone >= CustomMessage::kHrThresholdsCount) {
            return false;
        }
        low  = mHrThresholds[step.hrZone - 1];
        high = mHrThresholds[step.hrZone];
        break;
    case SDK::Workout::HeartRateTarget::Bpm:
        low  = step.hrLow;
        high = step.hrHigh;
        break;
    case SDK::Workout::HeartRateTarget::PercentMax:
        low  = step.hrLow * maxHr / 100.0f;
        high = step.hrHigh * maxHr / 100.0f;
        break;
    }
    // A file may give the ends either way round.
    if (low > high) {
        std::swap(low, high);
    }
    return high > 0.0f;
}

void Service::startWorkoutStep()
{
    const SDK::Workout::Step& s = mProgram.steps[mEngine.status().step];
    mZoneAlerts.stepStarted();
    mZoneDebounce.reset();
    mOutAlerted = false;   // X Training: see zoneAlertAllowed()
    mAlertRepeat = nullptr;   // the last step's alert does not repeat into this one
    mBandLow  = 0.0f;
    mBandHigh = 0.0f;

    // Both gauges run on every step: an untargeted one still has a value and
    // a step average to show.
    if (s.target == SDK::Workout::Target::Speed && s.speedLowMmps > 0 && s.speedHighMmps > 0) {
        mBandLow  = static_cast<float>(std::min(s.speedLowMmps, s.speedHighMmps)) / 1000.0f;
        mBandHigh = static_cast<float>(std::max(s.speedLowMmps, s.speedHighMmps)) / 1000.0f;
        mSpeedGauge.startStep(mBandLow, mBandHigh);
    } else {
        mSpeedGauge.startStep();
    }

    float low = 0.0f;
    float high = 0.0f;
    if (s.target == SDK::Workout::Target::HeartRate && hrBand(s, low, high)) {
        mBandLow  = low;
        mBandHigh = high;
        mHrGauge.startStep(low, high);
    } else {
        mHrGauge.startStep();
    }

    if (mTreadmill && mWorkoutRequested == CustomMessage::TrackStart::kPlanSession
        && mEngine.status().step < SDK::Workout::kMaxSteps) {
        LOG_INFO("Treadmill step %u: belt %u mm/s, ends by %s\n", static_cast<unsigned>(mEngine.status().step),
                 static_cast<unsigned>(mSessionMeta.beltMmps[mEngine.status().step]),
                 s.end == SDK::Workout::StepEnd::Distance ? "distance"
                 : s.end == SDK::Workout::StepEnd::Time   ? "time" : "open");
    }
}

SDK::Workout::Zone Service::targetZone() const
{
    switch (mProgram.steps[mEngine.status().step].target) {
    case SDK::Workout::Target::Speed:     return mSpeedGauge.zone();
    case SDK::Workout::Target::HeartRate: return mHrGauge.zone();
    default:                              return SDK::Workout::Zone::Unknown;
    }
}

uint32_t Service::beltMmpsNow() const
{
    // The assumed belt speed of the step being run (SessionMeta::beltMmps); 0 outside a planned session,
    // on a step with no designated speed, or while no step runs.
    const SDK::Workout::Engine::Status& st = mEngine.status();
    if (!mPlannedRun || !mWorkoutMode || !st.running || st.step >= SDK::Workout::kMaxSteps) {
        return 0;
    }
    return mSessionMeta.beltMmps[st.step];
}

void Service::processWorkout()
{
    // On a treadmill the speed is the assumed belt speed or the cadence estimate (the SDK's engine takes
    // "a stride-derived speed on a treadmill"); outdoors, the GPS filter's.
    const float    speedMs   = mTreadmill ? mTreadSpeedMps : mSpeedFilter.getSpeed();
    const uint32_t speedMmps = speedMs > 0.0f ? static_cast<uint32_t>(speedMs * 1000.0f) : 0u;
    const bool     speedOk   = mTreadmill ? mTreadSpeedValid : mSpeedFilter.hasCurrentSample();
    const auto how = mEngine.update(activeTimeMs(), activeDistanceCm(), speedMmps, speedOk);
    if (how != SDK::Workout::Engine::Change::None) {
        onWorkoutStepEnded(how);
        return;
    }
    const SDK::Workout::Engine::Status& st = mEngine.status();
    mWorkoutReachedEnd = mWorkoutReachedEnd || st.reachedEnd;

    // The filter's validity rides over a second that brings no fresh sample;
    // the gauge treats a false as a lost signal, and so it must stay until
    // the distance across a lost fix has come in. On a treadmill there is no fix to lose.
    mSpeedGauge.tick(speedMs, mTreadmill ? mTreadSpeedValid : (mSpeedFilter.isValid() && mGpsCatchUp.caughtUp()),
                     st.stepDistanceCm);
    mHrGauge.tick(mHrCounter.getCurrent(), hasTrustedHr());
    if (mPlannedRun && !mTreadmill) {
        reviewSecond(st);   // TP8: how this second sat against the step's band
    }

    const auto alert = mZoneAlerts.tick(mZoneDebounce.tick(targetZone()));   // held 5 s: no beep for each flip on the band's edge
    const bool beep  = mLeadIn.tick(st);
    // X Training: a planned session's easy steps say only "too fast" (PLANS.md 2.5). On a treadmill
    // the speed targets do not alert at all: a designated step's speed is the assumed belt speed, always
    // in its band, and an easy step's is a cadence estimate too rough to police (heart-rate targets still do).
    const bool speedTarget = mProgram.steps[st.step].target == SDK::Workout::Target::Speed;
    if (alert != SDK::Workout::ZoneAlerts::Alert::None && !(mTreadmill && speedTarget) && zoneAlertAllowed(alert)) {
        playZoneAlert(alert);
    } else if (beep) {
        playBuzzerPattern(skLeadInBeepMs);
    }
    sendWorkoutData();
}

void Service::reviewSecond(const SDK::Workout::Engine::Status& st)
{
    // TP8 (NOTES "TP8"): a second of a planned run, judged by the zone the runner's own gauge shows. Only a
    // step with a speed target counts, and, by what the plan says of it: a quality step (alerts both ways)
    // always; an easy step (alerts only "too fast") only in a session with no quality, so that a warm-up and
    // a cool-down do not dilute "the interval paces". Short reps (AtEnd) are judged once, in judgeRep.
    using namespace XTraining;
    if (st.step >= SDK::Workout::kMaxSteps || st.leadIn) {
        return;
    }
    const SDK::Workout::Step& step = mProgram.steps[st.step];
    if (step.target != SDK::Workout::Target::Speed || mBandHigh <= 0.0f || mBandLow <= 0.0f) {
        return;
    }
    const AlertMode mode = mSessionMeta.alert[st.step];
    const bool fastOnly  = mode == AlertMode::FastOnly;
    if (!(mode == AlertMode::Both || (fastOnly && mSessionMeta.qualitySec == 0))) {
        return;
    }
    Review::Cls cls = Review::Cls::None;
    int32_t gap = 0;
    const float speed = mSpeedGauge.valueMps();
    const auto pace = [](float mps) { return mps > 0.05f ? 1000.0f / mps : 1.0e4f; };
    switch (targetZone()) {
    case SDK::Workout::Zone::In:
        cls = Review::Cls::In;
        break;
    case SDK::Workout::Zone::Above:   // faster than the band
        cls = Review::Cls::Fast;
        gap = static_cast<int32_t>(pace(speed) - pace(mBandHigh) - 0.5f);   // negative: s/km under the fast end
        break;
    case SDK::Workout::Zone::Below:   // slower than the band
        cls = Review::Cls::Slow;
        gap = static_cast<int32_t>(pace(speed) - pace(mBandLow) + 0.5f);    // positive: s/km over the slow end
        break;
    default:
        break;   // too early to tell, or no signal: not judged
    }
    mReviewAcc.addSecond(cls, gap, fastOnly);
}

void Service::onWorkoutStepEnded(SDK::Workout::Engine::Change how)
{
    mLeadIn.stepStarted();
    mReviewAcc.endUnit();   // TP8: the step's seconds are one rep, for the fade

    // The step that ended is recorded as its own lap, before the next begins.
    const uint16_t ended = mEngine.ended().step;
    const bool lapSaved = mLapNotEmpty;
    if (mLapNotEmpty) {
        saveLap(endedStepLap(how));
    }
    // X Training: a short rep is judged now, on the next step's card (brief 8.2).
    judgeRep(ended, lapSaved, how == SDK::Workout::Engine::Change::Auto);
    // TP5: a time trial's or race's effort that ran its whole distance gives its time to recalibrate
    // the paces (PLANS.md 2.6); a lap pressed early does not.
    if (mPlannedRun && how == SDK::Workout::Engine::Change::Auto && ended < SDK::Workout::kMaxSteps) {
        using XTraining::Kind;
        const Kind k = mSessionMeta.session.kind;
        const SDK::Workout::Step& es = mProgram.steps[ended];
        if ((k == Kind::TimeTrial5k || k == Kind::TimeTrial10k || k == Kind::Race)
            && es.intensity == SDK::Workout::Intensity::Active && es.end == SDK::Workout::StepEnd::Distance) {
            mTrialSec = mEngine.ended().timeMs / 1000u;
            LOG_INFO("Trial effort: %lu s\n", static_cast<unsigned long>(mTrialSec));
        }
    }
    mWorkoutReachedEnd = mWorkoutReachedEnd || mEngine.status().reachedEnd;

    if (mEngine.status().finished) {
        LOG_INFO("Workout completed\n");
        // The run carries on as a free run, as after Intervals.
        endWorkout();
        notifyStepChange();
        SDK::send_msg<CustomMessage::IntervalsWorkoutCompleted>(mKernel);
        return;
    }

    // Every step change alerts the same way, whether the step ran out or the
    // runner moved on.
    startWorkoutStep();
    sendWorkoutSteps();
    notifyStepChange();
    sendWorkoutData();
}

void Service::handleEvent(const CustomMessage::WorkoutEnd& /*event*/)
{
    if (!mWorkoutMode || mTrackState == Track::State::INACTIVE) {
        return;
    }
    // Completion already reached stands; ending before it does not count.
    // The step in progress ends here as a manual lap. next() is not used: on
    // the last step it would count the workout as completed.
    mWorkoutReachedEnd = mWorkoutReachedEnd || mEngine.status().reachedEnd;
    if (mLapNotEmpty) {
        saveLap(workoutLap(mEngine.status().step, SDK::Fit::LapTrigger::Manual));
    }
    LOG_INFO("Workout ended\n");
    endWorkout();
}

void Service::endWorkout()
{
    mEngine.stop();
    mWorkoutMode = false;
    mTrackData.workoutMode = false;
}

void Service::sendWorkoutData()
{
    const SDK::Workout::Engine::Status& st = mEngine.status();
    const SDK::Workout::Step&           s  = mProgram.steps[st.step];

    auto msg = SDK::make_msg<CustomMessage::WorkoutData>(mKernel);
    if (!msg) {
        return;
    }
    msg->remainingMs  = st.remainingMs;
    msg->remainingCm  = st.remainingCm;
    msg->stepTimeMs   = st.stepTimeMs;
    msg->rep          = st.rep;
    msg->reps         = st.reps;
    msg->stepEnd      = static_cast<uint8_t>(s.end);
    msg->target       = static_cast<uint8_t>(s.target);
    msg->intensity    = static_cast<uint8_t>(s.intensity);
    msg->leadIn       = st.leadIn;
    msg->low          = mBandLow;
    msg->high         = mBandHigh;
    msg->zone         = static_cast<uint8_t>(targetZone());

    if (s.target == SDK::Workout::Target::Speed && mBandHigh > 0.0f) {
        // The arc is laid out on pace, with faster to the right. At or below
        // the floor the live pace has, the speed goes as 0, which shows no
        // pace, as the live pace does.
        const auto  pace  = [](float mps) { return mps > 0.05f ? 1000.0f / mps : 1.0e6f; };
        const float speed = mSpeedGauge.valueMps();
        msg->value = speed > mSpeedFilter.getMinValid() ? speed : 0.0f;
        msg->arc   = 1.0f - SDK::Workout::arcFraction(pace(msg->value), pace(mBandHigh),
                                                      pace(mBandLow), skArcMarginSecPerKm);
    } else if (s.target == SDK::Workout::Target::HeartRate && mBandHigh > 0.0f) {
        msg->value = mHrGauge.valueBpm();
        msg->arc   = SDK::Workout::arcFraction(msg->value, mBandLow, mBandHigh, skArcMarginBpm);
    }
    msg.send();
}

void Service::sendWorkoutSteps()
{
    const SDK::Workout::Engine::Status& st = mEngine.status();
    sendWorkoutStep(&mProgram.steps[st.step], false);
    uint16_t next = 0;
    sendWorkoutStep(mEngine.peekNext(next) ? &mProgram.steps[next] : nullptr, true);
}

void Service::sendWorkoutStep(const SDK::Workout::Step* step, bool next)
{
    auto msg = SDK::make_msg<CustomMessage::WorkoutStep>(mKernel);
    if (!msg) {
        return;
    }
    msg->next = next;
    msg->none = step == nullptr;
    if (step && !next) {
        // X Training: the last short rep's result, and the warm-up a time trial or race waits on.
        std::memcpy(msg->result, mRepResult, sizeof(msg->result));
        std::memcpy(msg->aim, mRepAim, sizeof(msg->aim));
        msg->verdict     = mRepVerdict;
        msg->holdToStart = holdToStart(*step);
    }
    if (step) {
        const char* notes = step->notes[0] != '\0' ? step->notes : step->name;
        std::strncpy(msg->notes, notes, sizeof(msg->notes) - 1);
        SDK::Workout::stepDuration(*step, mIsImperial, msg->duration, sizeof(msg->duration));
        SDK::Workout::stepTarget(*step, mIsImperial, msg->target, sizeof(msg->target));
        if (mTreadmill && step->target == SDK::Workout::Target::Speed) {
            // A treadmill is set in km/h (or mph): the belt speed assumed for the step, else its band.
            const size_t idx = static_cast<size_t>(step - mProgram.steps);
            const uint32_t belt = (mPlannedRun && idx < SDK::Workout::kMaxSteps) ? mSessionMeta.beltMmps[idx] : 0u;
            XTraining::PlanText::beltTarget(belt, true, step->speedLowMmps, step->speedHighMmps, mIsImperial,
                                            msg->target, sizeof(msg->target));
        }
        msg->intensity = static_cast<uint8_t>(step->intensity);
        if (!next) {
            msg->rep  = mEngine.status().rep;
            msg->reps = mEngine.status().reps;
        }
    }
    msg.send();
}

void Service::playAlertTwice(const SDK::Message::RequestBuzzerPlay::Note notes[], uint8_t count)
{
    static constexpr uint32_t kGapMs = 1000;

    // Both playings do not fit one message, so the repeat is a second
    // message, sent once the first has played and the gap has passed. It is
    // not sent sooner: a message that arrives while notes are playing cuts
    // the current note short. The service loop runs at least every 500 ms,
    // so the gap is 1-1.5 s.
    if (count > SDK::Message::RequestBuzzerPlay::skMaxNotes) {
        count = SDK::Message::RequestBuzzerPlay::skMaxNotes;
    }
    if (count == 0) {
        return;
    }
    playBuzzerNotes(notes, count);

    uint32_t playMs = 0;
    for (uint8_t i = 0; i < count; ++i) {
        playMs += notes[i].time;
    }
    mAlertRepeat        = notes;
    mAlertRepeatCount   = count;
    mAlertRepeatFromMs  = mKernel.sys.getTimeMs();
    mAlertRepeatAfterMs = playMs + kGapMs;
}

void Service::sendAlertRepeat()
{
    if (mAlertRepeat == nullptr) {
        return;
    }
    // Once the run is paused or stopped, or the workout has ended, the repeat
    // no longer applies.
    if (!mWorkoutMode || mTrackState != Track::State::ACTIVE) {
        mAlertRepeat = nullptr;
        return;
    }
    if (SDK::Timer::elapsed(mKernel.sys.getTimeMs(), mAlertRepeatFromMs) < mAlertRepeatAfterMs) {
        return;
    }
    playBuzzerNotes(mAlertRepeat, mAlertRepeatCount);
    mAlertRepeat = nullptr;
}

void Service::playZoneAlert(SDK::Workout::ZoneAlerts::Alert alert)
{
    // Pitch, rhythm and loudness tell them apart: too slow is long and falls
    // from C7 to C6 twice, too fast is short and rises from C8 to C9 twice,
    // and back in range rises through a C7 major triad (4 : 5 : 6). A kernel
    // without pitch support plays every note at its default pitch, so the
    // rhythms alone still tell them apart. Each plays twice, about 1 s apart.
    static constexpr uint16_t kLowHz  = 1047;  // C6
    static constexpr uint16_t kHighHz = 8372;  // C9
    static constexpr uint16_t kMidHz  = 4186;  // C8
    static constexpr uint16_t kRootHz = 2093;  // C7
    // Each silence keeps the pitch before it, so the buzzer is not retuned for it.
    static const SDK::Message::RequestBuzzerPlay::Note kBackIn[] = {
        {120, 100, 0, kRootHz},
        {30, 0, 0, kRootHz},
        {120, 100, 0, kRootHz * 5 / 4},
        {30, 0, 0, kRootHz * 5 / 4},
        {240, 100, 0, kRootHz * 3 / 2},
    };
    static const SDK::Message::RequestBuzzerPlay::Note kBelow[] = {
        {300, 100, 0, kRootHz},
        {150, 0, 0, kRootHz},
        {300, 100, 0, kLowHz},
        {150, 0, 0, kLowHz},
        {300, 100, 0, kRootHz},
        {150, 0, 0, kRootHz},
        {300, 100, 0, kLowHz},
    };
    static const SDK::Message::RequestBuzzerPlay::Note kAbove[] = {
        {80, 100, 0, kMidHz},
        {80, 0, 0, kMidHz},
        {80, 100, 0, kHighHz},
        {80, 0, 0, kHighHz},
        {80, 100, 0, kMidHz},
        {80, 0, 0, kMidHz},
        {80, 100, 0, kHighHz},
    };

    backlightOn();
    switch (alert) {
    case SDK::Workout::ZoneAlerts::Alert::Above:  // too fast, or heart rate too high
        playAlertTwice(kAbove, sizeof(kAbove) / sizeof(kAbove[0]));
        playVibroPattern(SDK::Message::RequestVibroPlay::Effect::DOUBLE_CLICK_100);
        break;
    case SDK::Workout::ZoneAlerts::Alert::Below:  // too slow, or heart rate too low
        playAlertTwice(kBelow, sizeof(kBelow) / sizeof(kBelow[0]));
        playVibroPattern(SDK::Message::RequestVibroPlay::Effect::ALERT_750MS_100);
        break;
    case SDK::Workout::ZoneAlerts::Alert::BackIn:  // brief and cheerful
        playAlertTwice(kBackIn, sizeof(kBackIn) / sizeof(kBackIn[0]));
        playVibroPattern(SDK::Message::RequestVibroPlay::Effect::STRONG_CLICK_100);
        break;
    default:
        break;
    }
}

// -- X Run's run statistics, form and activity link (kept) ------------------------------

void Service::sendRunStats()
{
    RunVo2::RunStatsResult stats;   // all zero when there is no run or no memory for one
    if (mRunStats) {
        stats = mRunStats->result();
    }
    SDK::send_msg<CustomMessage::RunStatsUpd>(mKernel, stats);
    if (stats.activeSec > 0) {
        // Integers only. docs/experiments/fit_detail_report.py --log reads this line back.
        LOG_INFO("Run detail: %lu s; zones %lu/%lu/%lu/%lu/%lu/%lu s; best %lu/%lu/%lu ms; "
                 "half pace %u/%u s/km; GAP %u mm/s; drift %u (%d)\n",
                 static_cast<unsigned long>(stats.activeSec),
                 static_cast<unsigned long>(stats.zoneSec[0]), static_cast<unsigned long>(stats.zoneSec[1]),
                 static_cast<unsigned long>(stats.zoneSec[2]), static_cast<unsigned long>(stats.zoneSec[3]),
                 static_cast<unsigned long>(stats.zoneSec[4]), static_cast<unsigned long>(stats.zoneSec[5]),
                 static_cast<unsigned long>(stats.bestMs[0]), static_cast<unsigned long>(stats.bestMs[1]),
                 static_cast<unsigned long>(stats.bestMs[2]),
                 static_cast<unsigned>(stats.halfPace[0] * 1000.0f + 0.5f), static_cast<unsigned>(stats.halfPace[1] * 1000.0f + 0.5f),
                 static_cast<unsigned>(stats.gapSpeedMmps), static_cast<unsigned>(stats.driftStatus),
                 static_cast<int>(stats.driftX10));
    }
}

void Service::updateForm()
{
    // Unsigned delta: the ms clock wraps. The sensor stamps nothing of its own, so a stalled
    // one would otherwise leave its last value on the screen and in every record.
    const uint32_t nowMs = mKernel.sys.getTimeMs();
    const bool fresh     = mCadenceSeen && static_cast<uint32_t>(nowMs - mCadenceLastMs) <= kFormFreshMs;
    mFormCadenceOk       = fresh && mRunningCadence.cadenceValid && mRunningCadence.cadenceSpm > 0.0f;

    // Implied step length is derived SDK-side from the corrected GPS speed and the cadence (the
    // kernel no longer emits it), gated to 0.15-2.50 m.
    SDK::Calibration::StrideMath::StepLength stepLen =
        SDK::Calibration::StrideMath::impliedStepLengthM(
            mSpeedFilter.getInstantSpeed(),
            mSpeedFilter.hasCurrentSample() && !mGpsDeadReckoning,
            mRunningCadence.cadenceSpm, mFormCadenceOk);
    if (mTreadmill) {
        // HybridX Run: indoors the step is the stride model's (a stride is two steps), as the
        // SDK's Treadmill example writes it; there is no GPS speed to imply one from.
        const float step = mFormCadenceOk ? mTreadModel.treadmillStrideLengthM(mRunningCadence.cadenceSpm) / 2.0f
                                          : 0.0f;
        stepLen.valid  = step > 0.0f;
        stepLen.meters = step;
    }
    mFormStepOk = mFormCadenceOk && stepLen.valid;
    mFormStepM  = mFormStepOk ? stepLen.meters : 0.0f;

    RunVo2::FormSecond s;
    s.cadenceValid = mFormCadenceOk;
    const float x10 = mRunningCadence.cadenceSpm * 10.0f + 0.5f;
    s.cadenceX10   = mFormCadenceOk ? static_cast<uint16_t>(x10 > 65535.0f ? 65535.0f : x10) : 0;
    s.stepValid    = mFormStepOk;
    s.stepMm       = mFormStepOk ? static_cast<uint16_t>(mFormStepM * 1000.0f + 0.5f) : 0;
    if (mTrackState == Track::State::ACTIVE) {
        mForm.addSecond(s);   // a paused second is not counted
    }

    // For the screen: whole steps per minute and millimetres, 0 = none.
    mTrackData.cadenceSpm      = static_cast<uint16_t>((s.cadenceX10 + 5u) / 10u);
    mTrackData.stepLengthMm    = s.stepMm;
    mTrackData.cadenceAvgSpm   = static_cast<uint16_t>((mForm.cadenceAvgX10() + 5u) / 10u);
    mTrackData.stepLengthAvgMm = mForm.stepAvgMm();
}

void Service::feedSecond()
{
    // X Run's feedVo2 (hybridx-run Service.cpp), without its VO2max: one second for the run
    // statistics (the detail faces' zones, best splits and halves, and the training load the
    // activity link and the Saved screen carry). TP2 took it out with the VO2max and the
    // statistics were left unfed; TP4 restores it.
    const uint32_t nowMs = mKernel.sys.getTimeMs();
    // Unsigned deltas: the ms clock wraps.
    const bool hrFresh    = mHrSeen && static_cast<uint32_t>(nowMs - mHrLastMs) <= kFeedFreshMs;
    const bool speedFresh = mSpeedSeen && static_cast<uint32_t>(nowMs - mSpeedLastMs) <= kFeedFreshMs;
    const bool gradeFresh = mGradeSeen && static_cast<uint32_t>(nowMs - mGradeLastMs) <= kFeedFreshMs;

    const float hr = mHrCounter.getCurrent();

    RunVo2::Sample s;
    s.active        = (mTrackState == Track::State::ACTIVE);
    // The corrected speed (X Run R6b): the latest sample times the filter's scale.
    s.speedMs       = mSpeedFilter.getInstantSpeed();
    s.speedValid    = mSpeedFilter.hasCurrentSample() && speedFresh;
    s.speedScale    = mSpeedFilter.getScale();
    s.deadReckoning = mGpsDeadReckoning;
    s.gradePct      = mGradeData.gradePct;
    s.gradeValid    = mGradeData.gradeValid && gradeFresh;   // stale: taken as level
    s.hrBpm         = (hrFresh && hr > 0.0f && hr < 255.0f) ? static_cast<uint8_t>(hr + 0.5f) : 0;
    s.hrTrust       = mTrackData.hrTrustLevel;   // the raw value: the core applies RunLVGL's 1-3 test
    if (mTreadmill) {
        // Indoors the speed is the cadence model's and the incline unknown (X Run NOTES, "Treadmill").
        s.speedMs       = mTreadSpeedMps;
        s.speedValid    = mTreadSpeedValid;
        s.speedScale    = 1.0f;
        s.deadReckoning = false;
        s.gradeValid    = false;
    }
    if (mRunStats) {
        mRunStats->addSecond(s, mDistanceCounter.getValueActive());
    }
    if (mTreadmill) {
        return;
    }

    // TP4: the minutes X Run could use for its VO2max, built as Run builds them (its window
    // builder, copied), kept as Trail keeps them: past the warm-up, with enough good seconds,
    // the first kWindowFileMaxWindows only (two hours of steady running). Run judges them.
    mVo2Builder.addSecond(s);
    RunVo2::WindowRecord w;
    if (mVo2Builder.popWindow(w) && w.activeSec > RunVo2::Config::kWarmUpSec && w.goodSec >= kVo2MinGoodSec &&
        mVo2Windows && mVo2WindowCount < RunVo2::kWindowFileMaxWindows) {
        mVo2Windows[mVo2WindowCount++] = w;
    }
}

namespace
{

/// One of X Training's window files: the primary, else its backup, whichever has a header
/// that reads. The run ID in it, or 0. (Trail's readSlotId, with X Training's paths.)
uint32_t readVo2SlotId(SDK::Interface::IFileSystem& fs, uint8_t slot, char* buf, size_t cap)
{
    for (int backup = 0; backup < 2; ++backup) {
        const size_t len = RunVo2::SafeFile::read(fs, RunVo2::kTrainingWindowFilePaths[slot], backup != 0, buf, cap);
        if (len > 0) {
            RunVo2::WindowFileReader reader(buf, len);
            RunVo2::WindowFileInfo   info;
            if (reader.open(info)) {
                return info.runId;
            }
        }
    }
    return 0;
}

}  // namespace

void Service::saveVo2Windows()
{
    // The run's steady minutes, for HybridX Run to count when it next opens (TP4; brief 10.2):
    // one of X Training's three slot files in the shared folder, the oldest overwritten, as
    // Trail does with its own three. Its ID is the run's start, as the .fit's and the activity
    // link's. Nothing is written for a run with nothing to say, or a treadmill run. A
    // temporary 8 KB buffer, not a stack array (the service stack is small); once, at save.
    if (mTreadmill) {
        return;
    }
    const uint8_t maxHr = mVo2Builder.sustainedMaxHr();
    if (mVo2WindowCount == 0 && maxHr == 0) {
        LOG_INFO("VO2 windows: nothing to leave for X Run\n");
        return;
    }
    std::unique_ptr<char[]> buf(new (std::nothrow) char[RunVo2::kWindowFileBytes]);
    if (!buf) {
        LOG_WARNING("VO2 windows: no memory to write the file\n");
        return;
    }

    uint32_t ids[RunVo2::kWindowFileSlots] = {};
    for (uint8_t i = 0; i < RunVo2::kWindowFileSlots; ++i) {
        ids[i] = readVo2SlotId(mKernel.fs, i, buf.get(), RunVo2::kWindowFileBytes);
    }
    const uint8_t slot = RunVo2::windowFileSlotToWrite(ids);

    const uint32_t runId = static_cast<uint32_t>(mStartUtc);
    const size_t   len   = RunVo2::writeWindowFile(buf.get(), RunVo2::kWindowFileBytes, runId, maxHr,
                                                   mVo2Windows.get(), mVo2Windows ? mVo2WindowCount : 0);
    if (len == 0) {
        LOG_WARNING("VO2 windows: could not make the file\n");
        return;
    }
    mKernel.fs.mkdir("../SharedData");   // already there on a watch that has run Streak or Race
    mKernel.fs.mkdir(HybridXLink::kSharedDir);
    if (!RunVo2::SafeFile::write(mKernel.fs, RunVo2::kTrainingWindowFilePaths[slot], buf.get(), len)) {
        LOG_WARNING("VO2 windows: could not save %s\n", RunVo2::kTrainingWindowFilePaths[slot]);
        return;
    }
    LOG_INFO("VO2 windows for X Run: run %lu, %u windows, max HR %u, slot %u (%lu bytes)\n",
             static_cast<unsigned long>(runId), static_cast<unsigned>(mVo2WindowCount), maxHr, slot,
             static_cast<unsigned long>(len));
}


void Service::writeActivityLink(const ActivityWriter::TrackData& track)
{
    // The run, in the HybridX activity link's format, for HybridX Streak to count
    // (hybridx-link/docs/ACTIVITY_LINK.md). X Training's own file, act_training.json
    // (Slot::Training, TP4): one writer per file. Its start is the one the .fit is named
    // from, so Streak counts it once however it finds it. Nothing here may get in
    // the way of the save: a failure is a warning.
    using namespace HybridXLink;

    const std::tm local = mTimeTracker.getLocalTime(mStartUtc);   // as the .fit's name is made
    const uint32_t startUtc = static_cast<uint32_t>(mStartUtc);
    const int16_t  tzMin    = tzOffsetMinutes(startUtc, calendarSeconds(local.tm_year + 1900, local.tm_mon + 1, local.tm_mday,
                                                                       local.tm_hour, local.tm_min, local.tm_sec));
    const Entry    e        = makeEntry(startUtc, tzMin, track.duration, track.distance, track.hrAvg, track.hrMax, Sport::Run,
                                        mLastLoad);
    if (!valid(e)) {
        LOG_WARNING("Not telling Streak about this run: its start (%lu) is not valid\n", static_cast<unsigned long>(e.startUtc));
        return;
    }

    // Two kMaxBytes buffers (the old file, the new one) on the heap, not the 10 KB stack.
    std::unique_ptr<char[]> buf(new (std::nothrow) char[2 * kMaxBytes]);
    if (!buf) {
        LOG_WARNING("No memory to tell Streak about this run\n");
        return;
    }
    char* const oldText = buf.get();
    char* const newText = buf.get() + kMaxBytes;

    // The old file: the primary if it reads, else its backup, else none (append starts afresh).
    const char* path = slotPath(Slot::Training);
    size_t oldLen    = RunVo2::SafeFile::read(mKernel.fs, path, false, oldText, kMaxBytes);
    ActivityFile probe;   // about 330 bytes of stack: only to see that the primary reads
    if (oldLen == 0 || !decode(oldText, oldLen, probe)) {
        oldLen = RunVo2::SafeFile::read(mKernel.fs, path, true, oldText, kMaxBytes);
    }

    const size_t len = append(oldLen > 0 ? oldText : nullptr, oldLen, "HybridXTraining", e, newText, kMaxBytes);
    if (len == 0 || !mKernel.fs.mkdir(HybridXLink::kSharedDir) || !RunVo2::SafeFile::write(mKernel.fs, path, newText, len)) {
        LOG_WARNING("Could not save the activity summary for Streak\n");
    }
}

// -- X Training: the plan (docs/HYBRIDX_TRAINING_BRIEF.md sections 5, 7 and 9) ------------

namespace
{

constexpr const char* kPlanFile = "plan.json";
constexpr const char* kReviewFile = "reviews.json";   // TP8: the last reviews and the runner's feel
/// A half entered longer ago than this is not used for paces (PLANS.md 2.4).
constexpr int32_t kHalfMaxAgeDays = 183;

void copyText(char* dst, size_t cap, const char* src)
{
    std::snprintf(dst, cap, "%s", src != nullptr ? src : "");
}

/// "4:12-4:24 /km" (or per mile) for a pace band in s/km.
void paceBand(char* buf, size_t cap, uint16_t pace, uint16_t pm, bool imperial)
{
    uint32_t fast = pace > pm ? static_cast<uint32_t>(pace - pm) : pace;
    uint32_t slow = static_cast<uint32_t>(pace) + pm;
    if (imperial) {
        fast = (fast * 1609u + 500u) / 1000u;
        slow = (slow * 1609u + 500u) / 1000u;
    }
    std::snprintf(buf, cap, "%u:%02u-%u:%02u %s", static_cast<unsigned>(fast / 60), static_cast<unsigned>(fast % 60),
                  static_cast<unsigned>(slow / 60), static_cast<unsigned>(slow % 60), imperial ? "/mi" : "/km");
}

}  // namespace

void Service::loadConfig()
{
    // Read once at start, as the SDK intends (Docs/app-config-fields.md 7.2): a change on the
    // phone applies the next time the app opens. On the heap, once; kept for write-back.
    using namespace XTraining;
    mConfig.reset(new SDK::AppConfig(mKernel, TrainingConfig::kFileName, TrainingConfig::kFields,
                                     TrainingConfig::kFieldCount));
    PlanSetup& p = mPhoneSetup;
    p = PlanSetup{};
    p.plan  = static_cast<PlanId>(mConfig->getInt(TrainingConfig::kPlan));
    p.level = static_cast<uint8_t>(mConfig->getInt(TrainingConfig::kLevel));
    p.days  = 0;
    for (uint8_t d = 0; d < 7; ++d) {
        if (mConfig->getBool(TrainingConfig::kRunDay[d])) {
            p.days = static_cast<DayMask>(p.days | (1u << d));
        }
    }
    p.longDay     = static_cast<uint8_t>(mConfig->getInt(TrainingConfig::kLongRunDay) - 1);
    p.easyByHr    = mConfig->getBool(TrainingConfig::kEasyByHr);
    mSettings.easyByHr = p.easyByHr;   // the Settings menu's switch (TP3) shows the phone's value
    p.fiveKRecent = mConfig->getBool(TrainingConfig::kFiveKRecent);

    // The strings are read strictly here: the phone's patterns are not checked on the watch.
    char fiveK[TrainingConfig::kFiveKBytes] = {};
    char half[TrainingConfig::kHalfBytes]   = {};
    char race[TrainingConfig::kDateBytes]   = {};
    mConfig->getString(TrainingConfig::kFiveK, fiveK, sizeof(fiveK));
    mConfig->getString(TrainingConfig::kHalfTime, half, sizeof(half));
    mConfig->getString(TrainingConfig::kRaceDate, race, sizeof(race));
    p.fiveKSec = TimeText::parseMinSec(fiveK);
    p.halfSec  = TimeText::parseHms(half);
    p.raceDate = TimeText::parseDate(race);
    if (half[0] != '\0' && (p.halfSec < PaceConfig::kMinHalfSec || p.halfSec > PaceConfig::kMaxHalfSec)) {
        LOG_WARNING("Half marathon time '%s' not used: h:mm:ss, 0:55:00 to 3:59:59\n", half);
        p.halfSec = 0;
    }

    mSetupProblem = nullptr;
    if (p.plan != PlanId::None) {
        if (PlanData::find(p.plan) == nullptr) {
            mSetupProblem = "Choose a plan in the UNA app";
        } else if (p.fiveKSec < PaceConfig::kMin5kSec || p.fiveKSec > PaceConfig::kMax5kSec) {
            mSetupProblem = "Set your 5K in the UNA app";
        } else if (race[0] != '\0' && p.raceDate == 0) {
            mSetupProblem = "Check the race date";
        } else if (!WeekLayout::valid(p.days, p.longDay)) {
            mSetupProblem = "Choose 3 to 6 run days";
        }
    }
    LOG_INFO("Plan settings: plan %u, level %u, days 0x%02x, long day %u, 5K %lu s (%s), half %lu s, race %lu, "
             "easy by HR %u: %s\n",
             static_cast<unsigned>(p.plan), static_cast<unsigned>(p.level), static_cast<unsigned>(p.days),
             static_cast<unsigned>(p.longDay), static_cast<unsigned long>(p.fiveKSec), p.fiveKRecent ? "recent" : "old",
             static_cast<unsigned long>(p.halfSec), static_cast<unsigned long>(p.raceDate),
             static_cast<unsigned>(p.easyByHr), mSetupProblem != nullptr ? mSetupProblem : "ok");
    loadPlan();
}

void Service::loadPlan()
{
    using namespace XTraining;
    // The file's buffer on the heap, not the 10 KB stack; freed at the end.
    std::unique_ptr<char[]> buf(new (std::nothrow) char[PlanState::kMaxJsonBytes]);
    PlanState stored;
    bool have = false;
    for (int backup = 0; buf && backup < 2 && !have; ++backup) {
        const size_t len = RunVo2::SafeFile::read(mKernel.fs, kPlanFile, backup != 0, buf.get(), PlanState::kMaxJsonBytes);
        have = len > 0 && stored.fromJson(buf.get(), len);
        if (have && backup != 0) {
            LOG_WARNING("plan.json unreadable: using the backup\n");
        }
    }
    buf.reset();
    mPlan = have ? stored : PlanState{};
    loadReviews();   // TP8: the reviews that go with it

    const Ymd today = localDate();
    const PlanSetup& want = mPhoneSetup;
    bool changed = false;
    if (want.plan == PlanId::None) {
        if (mPlan.setup.plan != PlanId::None) {
            LOG_INFO("Plan ended: none chosen in the settings\n");
            mPlan.clear();
            mReviews.clear();   // TP8: the reviews were of that plan
            saveReviews();
            changed = true;
        }
    } else if (mSetupProblem == nullptr) {
        const PlanDef* def = PlanData::find(want.plan);
        PlanSetup& have = mPlan.setup;
        const bool samePlan = mPlan.active() && have.plan == want.plan && have.level == want.level
                           && have.raceDate == want.raceDate && !mForceNewPlan;
        mPhoneAsks = false;
        if (!samePlan && mPlan.active() && !mForceNewPlan) {
            // A new plan from the phone would replace the one under way: Today asks first (brief
            // 5.1). Until it is answered the plan under way stands, unchanged.
            mPhoneAsks = true;
            LOG_INFO("The phone asks for a new plan (plan %u, level %u, race %lu): asking on the watch\n",
                     static_cast<unsigned>(want.plan), static_cast<unsigned>(want.level),
                     static_cast<unsigned long>(want.raceDate));
        } else if (!samePlan) {
            if (today == 0) {
                LOG_WARNING("The watch's date is not set: the new plan waits for it\n");
            } else {
                // A new plan: the first, or one confirmed on the watch (brief 5.1).
                PlanState fresh;
                fresh.setup = want;
                fresh.setup.fiveKDate = today;
                fresh.setup.halfDate  = want.halfSec != 0 ? today : 0;
                fresh.calendar = PlanCalendar::make({today, want.raceDate, def->weekCount, def->minWeeks});
                fresh.settledTo = today;   // days before the set-up were never asked of the runner: not "missed"
                mPlan = fresh;
                mReviews.clear();   // TP8: the reviews were of the plan before
                saveReviews();
                changed = true;
                LOG_INFO("New plan: %s, level %u, from %lu, %u weeks from week %u (calendar status %u)\n", def->name,
                         static_cast<unsigned>(want.level), static_cast<unsigned long>(mPlan.calendar.start),
                         static_cast<unsigned>(mPlan.calendar.weeks), static_cast<unsigned>(mPlan.calendar.firstWeek + 1),
                         static_cast<unsigned>(mPlan.calendar.status));
            }
        } else {
            // The same plan: new run days place the weeks to come; a new time is dated today.
            if (have.days != want.days || have.longDay != want.longDay) {
                have.days = want.days;
                have.longDay = want.longDay;
                changed = true;
            }
            if (have.fiveKSec != want.fiveKSec) {
                have.fiveKSec  = want.fiveKSec;
                have.fiveKDate = today;
                changed = true;
                LOG_INFO("A new 5K: %lu s, from today\n", static_cast<unsigned long>(want.fiveKSec));
            }
            if (have.halfSec != want.halfSec) {
                have.halfSec  = want.halfSec;
                have.halfDate = want.halfSec != 0 ? today : 0;
                changed = true;
            }
            if (have.easyByHr != want.easyByHr || have.fiveKRecent != want.fiveKRecent) {
                have.easyByHr = want.easyByHr;
                have.fiveKRecent = want.fiveKRecent;
                changed = true;
            }
        }
    }
    mForceNewPlan = false;
    // Reps by distance is a watch setting (settings.json); the plan keeps a copy (plan.json).
    if (mPlan.setup.repsByDistance != mSettings.repsByDistance) {
        mPlan.setup.repsByDistance = mSettings.repsByDistance;
        changed = mPlan.setup.plan != PlanId::None;
    }
    // TP4: X Run's VO2max, for the Plan screen (brief 10.3), and the figure first seen in this
    // plan, the VO2max block's second measure. Read once here: only X Run changes it.
    readRunVo2Max();
    if (mRunVo2.x10 != 0 && mPlan.vo2StartX10 == 0 && mPlan.active() && today != 0 && today >= mPlan.calendar.start) {
        mPlan.vo2StartX10 = mRunVo2.x10;
        changed = true;
        LOG_INFO("X Run's VO2max at the plan's start: %u (x10)\n", static_cast<unsigned>(mRunVo2.x10));
    }
    if (changed) {
        savePlan();
    }

    computePaces();
    if (mPaces.ok) {
        const Paces& q = mPaces.paces;
        LOG_INFO("Paces s/km: easy %u-%u, half %u, threshold %u, 10K %u, interval %u, repetition %u\n",
                 q.easyFast, q.easySlow, q.half, q.threshold, q.tenK, q.interval, q.repetition);
    }
}

void Service::readRunVo2Max()
{
    // X Run's vo2max.json (RunVo2Max.hpp): the primary, else its backup. None without X Run.
    mRunVo2 = XTraining::RunVo2Max::Figure{};
    char buf[XTraining::RunVo2Max::kMaxBytes];
    for (int backup = 0; backup < 2 && mRunVo2.x10 == 0; ++backup) {
        const size_t len = RunVo2::SafeFile::read(mKernel.fs, XTraining::RunVo2Max::kPath, backup != 0, buf, sizeof(buf));
        if (len > 0) {
            XTraining::RunVo2Max::read(buf, len, mRunVo2);
        }
    }
    if (mRunVo2.x10 != 0) {
        LOG_INFO("X Run's VO2max: %u (x10), %u runs\n", static_cast<unsigned>(mRunVo2.x10),
                 static_cast<unsigned>(mRunVo2.runs));
    }
}

void Service::computePaces()
{
    using namespace XTraining;
    const Ymd today = localDate();
    uint32_t half = mPlan.setup.halfSec;
    if (half != 0 && (today == 0 || mPlan.setup.halfDate == 0
                      || Date::toDayNum(today) - Date::toDayNum(mPlan.setup.halfDate) > kHalfMaxAgeDays)) {
        half = 0;
    }
    mPaces = PaceModel::compute({mPlan.setup.fiveKSec, half});
}

void Service::settleToday()
{
    // The plan's memory (TP5; PlanRules.hpp): the days gone are logged missed, a missed key session
    // takes a later quality's place, a week less than half done is repeated.
    using namespace XTraining;
    const PlanDef* def = PlanData::find(mPlan.setup.plan);
    const Ymd today = localDate();
    if (def == nullptr || !mPlan.active() || !mPaces.ok || today == 0) {
        return;
    }
    if (mPlan.settledTo == 0) {
        // A plan from before the plan's memory (1.0.0's plan.json has no "st"): its past is not judged
        // now, or every unlogged day since the start would be logged missed at once.
        mPlan.settledTo = today;
        savePlan();
        LOG_INFO("Plan settled from today (%lu): no earlier days are judged\n", static_cast<unsigned long>(today));
        return;
    }
    const Ymd before = mPlan.settledTo;
    const PlanRules::Settled s = PlanRules::settle(mPlan, *def, mPaces.paces, today);
    if (s.missed > 0 || s.repeated || mPlan.settledTo != before) {
        savePlan();
    }
    if (s.missed > 0 || s.repeated || s.keyMoved > 0) {
        LOG_INFO("Plan settled: %u missed, %u key moved%s%s\n", static_cast<unsigned>(s.missed),
                 static_cast<unsigned>(s.keyMoved), s.repeated ? ", week repeated" : "",
                 s.nothingDone ? " (nothing done: the last cut-back week)" : "");
    }
}

void Service::writeFiveK()
{
    // The 5K the plan now runs on (a time trial's, or the runner's answer), written back as the
    // phone's own field, so that the phone and the watch agree (as the New plan screen does).
    char text[24] = {};
    std::snprintf(text, sizeof(text), "%u:%02u", static_cast<unsigned>(mPlan.setup.fiveKSec / 60),
                  static_cast<unsigned>(mPlan.setup.fiveKSec % 60));
    mConfig->setString(TrainingConfig::kFiveK, text);
    mConfig->setBool(TrainingConfig::kFiveKRecent, true);
    if (!mConfig->save()) {
        LOG_ERROR("Could not write the new 5K to app_config.json\n");
    }
    mPhoneSetup.fiveKSec = mPlan.setup.fiveKSec;
    mPhoneSetup.fiveKRecent = true;
}

void Service::savePlan()
{
    using namespace XTraining;
    std::unique_ptr<char[]> buf(new (std::nothrow) char[PlanState::kMaxJsonBytes]);
    if (!buf) {
        LOG_WARNING("No memory to save plan.json\n");
        return;
    }
    const size_t len = mPlan.toJson(buf.get(), PlanState::kMaxJsonBytes);
    if (len == 0 || !RunVo2::SafeFile::write(mKernel.fs, kPlanFile, buf.get(), len)) {
        LOG_ERROR("Could not save plan.json\n");
    }
}

bool Service::easeOffer(uint8_t& detail, uint8_t& line, uint8_t& n)
{
    // TP8: three judged sessions in a row too slow (ReviewInsight.hpp) offer to hold the plan, if holding it is
    // allowed now (not in the last weeks before a race, not past the plan's growth). Too fast only says so.
    using namespace XTraining;
    detail = line = n = 0;
    const PlanDef* def = PlanData::find(mPlan.setup.plan);
    const Review::Insight in = Review::analyse(mReviews);
    if (def == nullptr || !in.offerEase() || !PlanRules::canEase(mPlan, *def, localDate())) {
        return false;
    }
    const Review::Line l = Review::lineFor(in);
    line   = static_cast<uint8_t>(l);
    n      = in.offRun;
    detail = line;   // EaseTired, EaseFresh and EaseMixed are Line's SlowTired, SlowFresh and SlowMixed
    return true;
}

void Service::loadReviews()
{
    // reviews.json (TP8; ReviewLog.hpp): the last reviews. None, or an unreadable file, is an empty log.
    std::unique_ptr<char[]> buf(new (std::nothrow) char[XTraining::ReviewLog::kMaxJsonBytes]);
    mReviews.clear();
    for (int backup = 0; buf && backup < 2; ++backup) {
        const size_t len = RunVo2::SafeFile::read(mKernel.fs, kReviewFile, backup != 0, buf.get(),
                                                  XTraining::ReviewLog::kMaxJsonBytes);
        if (len > 0 && mReviews.fromJson(buf.get(), len)) {
            if (backup != 0) {
                LOG_WARNING("reviews.json unreadable: using the backup\n");
            }
            return;
        }
    }
    mReviews.clear();
}

void Service::saveReviews()
{
    std::unique_ptr<char[]> buf(new (std::nothrow) char[XTraining::ReviewLog::kMaxJsonBytes]);
    if (!buf) {
        LOG_WARNING("No memory to save reviews.json\n");
        return;
    }
    const size_t len = mReviews.toJson(buf.get(), XTraining::ReviewLog::kMaxJsonBytes);
    if (len == 0 || !RunVo2::SafeFile::write(mKernel.fs, kReviewFile, buf.get(), len)) {
        LOG_ERROR("Could not save reviews.json\n");
    }
}

void Service::updateToday(bool writeFile)
{
    using namespace XTraining;
    using Info = CustomMessage::PlanTodayInfo;
    if (mTrackState != Track::State::INACTIVE) {
        return;   // mProgram holds the session being run; keep what was sent
    }
    Info info{};
    const Ymd today = localDate();
    if (mConfigDirty) {
        writeFiveK();   // a trial's new 5K, or the runner's answer, back into the phone's fields
        mConfigDirty = false;
    }
    computePaces();     // the 5K may have changed since the paces were last worked out
    settleToday();      // TP5: the days gone are logged, a key session moved, a week repeated
    dayInfo(today, today, info, mToday);
    // TP5: what the plan has to say before the session: a pause, a trial's question, an offer.
    const PlanDef* pdef = PlanData::find(mPlan.setup.plan);
    if (pdef != nullptr && mPlan.active() && mPaces.ok && today != 0 && info.status != Info::Problem
        && info.status != Info::NoPlan) {
        if (mPlan.pausedFrom != 0 && Date::toDayNum(today) >= Date::toDayNum(mPlan.pausedFrom)) {
            info = Info{};
            info.date = today;
            info.weeks = mPlan.calendar.weeks;
            info.status = Info::Paused;
            copyText(info.name, sizeof(info.name), "Plan paused");
            char since[24];
            TimeText::dayDate(mPlan.pausedFrom, since, sizeof(since));
            std::snprintf(info.what, sizeof(info.what), "since %s", since);
            mToday = DaySession{};
        } else if (mPlan.askFiveKSec != 0) {
            info = Info{};
            info.date = today;
            info.weeks = mPlan.calendar.weeks;
            info.status = Info::PaceAsk;
            const bool jump = mPlan.askFiveKSec * 100u < mPlan.setup.fiveKSec * 94u;
            info.detail = jump ? Info::Jump : Info::Slower;
            std::snprintf(info.name, sizeof(info.name), "Your 5K: %u:%02u", static_cast<unsigned>(mPlan.askFiveKSec / 60),
                          static_cast<unsigned>(mPlan.askFiveKSec % 60));
            info.plannedSec = mPlan.askFiveKSec;     // the trial's 5K, and the 5K the paces use now,
            info.plannedM   = mPlan.setup.fiveKSec;  // as numbers for the question's two choices
            std::snprintf(info.what, sizeof(info.what), "your paces: %u:%02u", static_cast<unsigned>(mPlan.setup.fiveKSec / 60),
                          static_cast<unsigned>(mPlan.setup.fiveKSec % 60));
            mToday = DaySession{};
        } else if (info.status == Info::Session || info.status == Info::RestDay || info.status == Info::Done) {
            // A missed session offered back (not on a day already run), else TP8's offer to hold the plan.
            const PlanRules::Offer o = info.status == Info::Done ? PlanRules::Offer{}
                                                                 : PlanRules::offer(mPlan, *pdef, mPaces.paces, today);
            uint8_t easeDetail = 0, easeLine = 0, easeN = 0;
            if (o.kind == PlanRules::Offer::Kind::None && easeOffer(easeDetail, easeLine, easeN)) {
                const Info keep = info;
                info = Info{};
                info.date    = today;
                info.weeks   = keep.weeks;
                info.runWeek = keep.runWeek;
                info.status  = Info::Offer;
                info.detail  = easeDetail;
                copyText(info.name, sizeof(info.name), "Hold the plan?");
                std::snprintf(info.what, sizeof(info.what), "%u sessions too slow", static_cast<unsigned>(easeN));
                // today's own session stays in mToday: it can be started once the offer is answered
            }
            if (o.kind != PlanRules::Offer::Kind::None) {
                const Info keep = info;
                info = Info{};
                info.date = today;
                info.weeks = keep.weeks;
                info.runWeek = keep.runWeek;
                info.status = Info::Offer;
                info.kind = static_cast<uint8_t>(o.session.kind);
                info.detail = o.kind == PlanRules::Offer::Kind::LongRun ? Info::LongRun : Info::KeySession;
                copyText(info.name, sizeof(info.name), PlanText::name(o.session.kind));
                TimeText::dayDate(o.from, info.what, sizeof(info.what));
                info.key = o.kind == PlanRules::Offer::Kind::KeySession;
                // today's own session stays in mToday: it can be started once the offer is answered
            }
        }
    }
    if (mPhoneAsks) {
        // The question first; today's session (of the plan under way) once it is answered.
        const PlanDef* want = PlanData::find(mPhoneSetup.plan);
        info = Info{};
        info.date   = today;
        info.status = Info::PhoneAsks;
        copyText(info.name, sizeof(info.name), "New plan from your phone");
        std::snprintf(info.what, sizeof(info.what), "%s, level %u", want != nullptr ? want->name : "",
                      static_cast<unsigned>(mPhoneSetup.level));
        mToday = DaySession{};
    }
    // The next session: from tomorrow, or from the plan's first day before it starts.
    const PlanDef* def = PlanData::find(mPlan.setup.plan);
    if (def != nullptr && mPlan.active() && mPaces.ok && today != 0 && info.status != Info::Problem) {
        DaySession next;
        const Ymd from = info.status == Info::BeforeStart ? mPlan.calendar.start : Date::addDays(today, 1);
        if (nextSession(from, next)) {
            info.nextDate = next.date;
            info.nextKind = static_cast<uint8_t>(next.asRun.kind);
            PlanText::what(next.asRun, def->raceCm, info.nextWhat, sizeof(info.nextWhat));
        }
    }
    mTodayInfo = info;
    if (writeFile) {
        writeTodayFile();   // the glance's view of the plan, as it stands now
    }
    LOG_INFO("Today: status %u, %s %s %s (week %u of %u); next %lu %s %s\n", static_cast<unsigned>(info.status),
             info.name, info.what, info.target, static_cast<unsigned>(info.runWeek + 1),
             static_cast<unsigned>(info.weeks), static_cast<unsigned long>(info.nextDate),
             PlanText::name(static_cast<Kind>(info.nextKind)), info.nextWhat);
}

void Service::writeTodayFile()
{
#ifdef XTRAINING_DEV_BUILD
    // X Training Dev: the store app's glance reads this file; a test copy's fresh plan must not overwrite it.
    return;
#endif
    // TP6: ../SharedData/HybridX/training_today.json, which the glance reads (TodayFile.hpp). The
    // window of days is built from the plan as it stands, through PlanRules, so a move or a
    // pause is in it. Rewritten only when the text differs from the last write, so the many
    // calls (every open of Today) cost no flash. Nothing here touches mProgram or mToday.
    using namespace XTraining;
    const Ymd today = localDate();
    if (today == 0) {
        return;   // no date: what is there stands
    }
    std::unique_ptr<TodayData> data(new (std::nothrow) TodayData());
    std::unique_ptr<char[]> buf(new (std::nothrow) char[TodayFile::kMaxJsonBytes]);
    if (!data || !buf) {
        LOG_WARNING("No memory for training_today.json\n");
        return;
    }
    {
        // A spare Program for each session's pace: about 15 KB (the SDK's own figure), held only for
        // this call. Without it the file would have no paces, so a file already written stands rather
        // than being replaced by a poorer one.
        std::unique_ptr<SDK::Workout::Program> scratch(new (std::nothrow) SDK::Workout::Program());
        if (!scratch && mTodayFileHash != 0) {
            LOG_WARNING("No memory for training_today.json's paces: the last file stands\n");
            return;
        }
        TodayBuild::fill(mPlan, mPaces.ok ? &mPaces.paces : nullptr, mIsImperial, today, scratch.get(), *data);
    }
    const size_t len = TodayFile::write(*data, buf.get(), TodayFile::kMaxJsonBytes);
    if (len == 0) {
        LOG_WARNING("Could not make training_today.json\n");
        return;
    }
    uint32_t hash = 2166136261u;   // FNV-1a
    for (size_t i = 0; i < len; ++i) {
        hash = (hash ^ static_cast<uint8_t>(buf[i])) * 16777619u;
    }
    if (hash == 0) {
        hash = 1;
    }
    if (hash == mTodayFileHash) {
        return;
    }
    mKernel.fs.mkdir("../SharedData");   // already there on a watch that has run Streak or Race
    mKernel.fs.mkdir(HybridXLink::kSharedDir);
    if (RunVo2::SafeFile::write(mKernel.fs, TodayFile::kPath, buf.get(), len)) {
        mTodayFileHash = hash;
        LOG_INFO("training_today.json: plan %u, %u days, %lu bytes\n", static_cast<unsigned>(data->plan),
                 static_cast<unsigned>(data->count), static_cast<unsigned long>(len));
    } else {
        mTodayFileHash = 0;   // try again at the next change
        LOG_WARNING("Could not save training_today.json\n");
    }
}

void Service::dayInfo(SDK::Workout::Ymd date, SDK::Workout::Ymd today, CustomMessage::PlanTodayInfo& info,
                      XTraining::DaySession& day)
{
    // What the plan says of @p date, for the Today page or a row of This week. Builds the day's
    // program into mProgram for its estimates: only before a run (the callers check).
    using namespace XTraining;
    using Info = CustomMessage::PlanTodayInfo;
    info = Info{};
    day = DaySession{};
    const PlanDef* def = PlanData::find(mPlan.setup.plan);
    info.date = date;
    if (mPhoneSetup.plan == PlanId::None) {
        info.status = Info::NoPlan;
    } else if (mSetupProblem != nullptr) {
        info.status = Info::Problem;
        copyText(info.name, sizeof(info.name), mSetupProblem);
    } else if (today == 0 || date == 0) {
        info.status = Info::Problem;
        copyText(info.name, sizeof(info.name), "Set the watch's date");
    } else if (def == nullptr || !mPlan.active()) {
        info.status = Info::Problem;
        copyText(info.name, sizeof(info.name), mPlan.calendar.status == Calendar::Status::RaceGone
                                                   ? "The race is too close or past" : "Check the plan's settings");
    } else if (!mPaces.ok) {
        info.status = Info::Problem;
        copyText(info.name, sizeof(info.name), "Check your 5K time");
    } else {
        info.weeks = mPlan.calendar.weeks;
        const DayPlace where = PlanCalendar::locate(mPlan.calendar, date);
        if (where.where == DayPlace::Where::Before) {
            info.status = Info::BeforeStart;
            copyText(info.name, sizeof(info.name), "Plan starts");
            TimeText::dayDate(mPlan.calendar.start, info.what, sizeof(info.what));
        } else if (where.where != DayPlace::Where::In
                   || !PlanRules::sessionOn(mPlan, *def, mPaces.paces, date, day)) {
            info.status = Info::Finished;
            copyText(info.name, sizeof(info.name), "Plan complete");
        } else {
            info.runWeek = day.runWeek;
            // TP8: a week that runs the plan week the week before ran (a missed week repeated, or the plan held):
            // Today's title says so ("REPEAT WEEK"), where it used to say nothing.
            if (where.runWeek > 0 && where.planWeek < 255
                && PlanCalendar::planWeekOf(mPlan.calendar, where.runWeek)
                       <= PlanCalendar::planWeekOf(mPlan.calendar, static_cast<uint8_t>(where.runWeek - 1))) {
                info.repeatOf = static_cast<uint8_t>(where.planWeek + 1);
            }
            info.kind    = static_cast<uint8_t>(day.asRun.kind);
            info.key     = day.key;
            copyText(info.name, sizeof(info.name), PlanText::name(day.asRun.kind));
            if (day.asRun.kind == Kind::Rest) {
                info.status = Info::RestDay;
            } else {
                const LogEntry* done = mPlan.find(date);
                info.status = done != nullptr && (done->status == DayStatus::Done || done->status == DayStatus::PartDone)
                            ? Info::Done
                            : (done != nullptr && done->status == DayStatus::Skipped ? Info::Skipped : Info::Session);
                PlanText::what(day.asRun, def->raceCm, info.what, sizeof(info.what));
                // The estimates and the main target, from the program as it will be built.
                BuildOptions o;
                o.level = mPlan.setup.level;
                o.easyByHr = mPlan.setup.easyByHr;
                o.repsByDistance = mPlan.setup.repsByDistance;
                SessionMeta meta;
                if (PlanBuilder::build(day.asRun, mPaces.paces, o, def->raceCm, mProgram, meta)) {
                    info.plannedSec = meta.plannedSec;
                    info.plannedM   = meta.plannedM;
                    const Kind k = day.asRun.kind;
                    if (meta.targetPace != 0 && mSettings.treadmill) {
                        // A treadmill is set in km/h: the one speed assumed for the session's main steps (the middle
                        // of their band, as the builder's belt speeds), which the laps and distance are worked from.
                        const SpeedBand sb = PaceModel::band(meta.targetPace, meta.targetPlusMinus);
                        PlanText::beltTarget((sb.lowMmps + sb.highMmps) / 2u, true, 0, 0, mIsImperial, info.target,
                                             sizeof(info.target));
                    } else if (meta.targetPace != 0) {
                        paceBand(info.target, sizeof(info.target), meta.targetPace, meta.targetPlusMinus, mIsImperial);
                    } else if (k == Kind::TimeTrial5k || k == Kind::TimeTrial10k) {
                        copyText(info.target, sizeof(info.target), "flat out");   // no target (PLANS.md 2.5)
                    } else if (k == Kind::Hills) {
                        copyText(info.target, sizeof(info.target), "strong, uphill");
                    } else if (mPlan.setup.easyByHr) {
                        copyText(info.target, sizeof(info.target), "easy, zone 2");
                    } else if (mSettings.treadmill) {
                        // The easy range as a belt speed: "easy 9.8-11.0 km/h".
                        char band[24];
                        PlanText::speedBand(mPaces.paces.easyFast, mPaces.paces.easySlow, mIsImperial, band, sizeof(band));
                        std::snprintf(info.target, sizeof(info.target), "easy %s", band);
                    } else {
                        // The easy range itself (a band round its middle would round one end).
                        char band[24];
                        const uint16_t f = mPaces.paces.easyFast;
                        const uint16_t s = mPaces.paces.easySlow;
                        paceBand(band, sizeof(band), f, 0, mIsImperial);
                        char slow[24];
                        paceBand(slow, sizeof(slow), s, 0, mIsImperial);
                        // "5:27-5:27 /km" and "6:08-6:08 /km": the fast end of one, the slow of the other.
                        char* dash = std::strchr(band, '-');
                        const char* slowEnd = std::strchr(slow, '-');
                        if (dash != nullptr && slowEnd != nullptr) {
                            std::snprintf(info.target, sizeof(info.target), "easy %.*s%s",
                                          static_cast<int>(dash - band), band, slowEnd);
                        } else {
                            std::snprintf(info.target, sizeof(info.target), "easy %s", band);
                        }
                    }
                }
            }
        }
    }
}

void Service::handleEvent(const CustomMessage::PlanRequest& event)
{
    using namespace XTraining;
    using Req = CustomMessage::PlanRequest;
    if (mTrackState != Track::State::INACTIVE) {
        return;   // the plan's screens are before a run
    }
    const Ymd today = localDate();
    switch (event.what) {
    case Req::Day: {
        auto msg = SDK::make_msg<CustomMessage::PlanDay>(mKernel);
        if (msg) {
            DaySession day;
            const Ymd date = event.date != 0 ? event.date : today;
            dayInfo(date, today, msg->info, day);
            // An earlier day of this week: missed or skipped, may it be done today, and where its session runs now.
            // A later one: may it swap with today.
            const PlanDef* def = PlanData::find(mPlan.setup.plan);
            using Info = CustomMessage::PlanTodayInfo;
            if (def != nullptr && mPlan.active() && mPaces.ok && today != 0 && date != 0
                && Date::toDayNum(date) > Date::toDayNum(today) && msg->info.status == Info::Session) {
                msg->info.movable = PlanRules::canSwapWithToday(mPlan, *def, mPaces.paces, date, today)
                                        == PlanRules::MoveResult::Ok ? 2 : 0;
            }
            if (def != nullptr && mPlan.active() && mPaces.ok && today != 0 && date != 0
                && Date::toDayNum(date) < Date::toDayNum(today)
                && (msg->info.status == Info::Session || msg->info.status == Info::Skipped)) {
                const LogEntry* e = mPlan.find(date);
                msg->info.missed  = e != nullptr && e->status == DayStatus::Missed ? 1 : 0;
                msg->info.movedTo = PlanRules::movedTo(mPlan, date, today);
                msg->info.movable = PlanRules::canMoveToToday(mPlan, *def, mPaces.paces, date, today)
                                        == PlanRules::MoveResult::Ok ? 1 : 0;
            }
            msg.send();
        }
    } break;
    case Req::Week:
        sendPlanWeek(today);
        break;
    case Req::Overview:
        sendPlanOverview(today);
        break;
    case Req::Paces:
        sendPlanPaces();
        break;
    case Req::Form:
        sendPlanForm();
        break;
    case Req::Setup: {
        auto msg = SDK::make_msg<CustomMessage::PlanSetupUpd>(mKernel);
        if (msg) {
            msg->phone     = toSetupInfo(mPhoneSetup);
            msg->current   = toSetupInfo(mPlan.setup);
            msg->phoneAsks = mPhoneAsks;
            msg.send();
        }
    } break;
    default:
        break;
    }
}

CustomMessage::PlanSetupInfo Service::toSetupInfo(const XTraining::PlanSetup& s)
{
    CustomMessage::PlanSetupInfo i;
    i.plan        = static_cast<uint8_t>(s.plan);
    i.level       = s.level;
    i.days        = static_cast<uint8_t>(s.days);
    i.longDay     = s.longDay;
    i.fiveKRecent = s.fiveKRecent;
    i.fiveKSec    = s.fiveKSec;
    i.raceDate    = s.raceDate;
    return i;
}

const char* Service::checkSetup(const CustomMessage::PlanSetupInfo& i)
{
    // As loadConfig() checks the phone's values, in the watch's words.
    using namespace XTraining;
    if (PlanData::find(static_cast<PlanId>(i.plan)) == nullptr) {
        return "Choose a plan";
    }
    if (i.fiveKSec < PaceConfig::kMin5kSec || i.fiveKSec > PaceConfig::kMax5kSec) {
        return "Your 5K: 12:00 to 59:59";
    }
    if (i.level < 1 || i.level > 3) {
        return "Choose a level";
    }
    uint8_t days = 0;
    for (uint8_t d = 0; d < 7; ++d) {
        days = static_cast<uint8_t>(days + ((i.days >> d) & 1u));
    }
    if (days < 3 || days > 6) {
        return "Choose 3 to 6 run days";
    }
    if (!WeekLayout::valid(static_cast<DayMask>(i.days), i.longDay)) {
        return "Long run on a run day";
    }
    if (i.raceDate != 0 && !Date::valid(i.raceDate)) {
        return "Check the race date";
    }
    return nullptr;
}

void Service::handleEvent(const CustomMessage::NewPlan& event)
{
    using namespace XTraining;
    using Act = CustomMessage::NewPlan;
    if (mTrackState != Track::State::INACTIVE || !mConfig) {
        return;
    }
    const CustomMessage::PlanSetupInfo& i = event.info;
    switch (event.action) {
    case Act::Preview: {
        auto msg = SDK::make_msg<CustomMessage::PlanPreview>(mKernel);
        if (!msg) {
            return;
        }
        CustomMessage::PlanPreviewInfo& p = msg->info;
        p = CustomMessage::PlanPreviewInfo{};
        const char* problem = checkSetup(i);
        const Ymd today = localDate();
        const PlanDef* def = PlanData::find(static_cast<PlanId>(i.plan));
        if (problem == nullptr && today == 0) {
            problem = "Set the watch's date";
        }
        if (problem == nullptr && def != nullptr) {
            const Calendar cal = PlanCalendar::make({today, i.raceDate, def->weekCount, def->minWeeks});
            p.status    = static_cast<uint8_t>(cal.status);
            p.weeks     = cal.weeks;
            p.planWeeks = def->weekCount;
            p.start     = cal.start;
            if (!cal.usable()) {
                problem = "The race is too close or past";
            }
        }
        p.ok = problem == nullptr;
        copyText(p.problem, sizeof(p.problem), problem != nullptr ? problem : "");
        msg.send();
    } break;
    case Act::Apply: {
        if (checkSetup(i) != nullptr) {
            LOG_WARNING("New plan not started: %s\n", checkSetup(i));
            return;
        }
        writeConfig(i);
        mForceNewPlan = true;
        LOG_INFO("New plan confirmed on the watch\n");
        loadConfig();   // reads the values back, and starts the plan (loadPlan)
        updateToday();
        sendPlanToday();
    } break;
    case Act::KeepCurrent:
        if (mPhoneAsks) {
            // No to the phone: its values go back to the plan under way, so they agree again.
            writeConfig(toSetupInfo(mPlan.setup));
            LOG_INFO("The plan under way is kept; the phone's values are written back\n");
            loadConfig();
            updateToday();
            sendPlanToday();
        }
        break;
    default:
        break;
    }
}

void Service::handleEvent(const CustomMessage::PlanAction& event)
{
    // TP5: the runner's answers and moves (PlanRules.hpp). The result goes back with Today.
    using namespace XTraining;
    using A = CustomMessage::PlanAction;
    using Info = CustomMessage::PlanTodayInfo;
    if (mTrackState != Track::State::INACTIVE) {
        return;
    }
    const PlanDef* def = PlanData::find(mPlan.setup.plan);
    const Ymd today = localDate();
    if (def == nullptr || !mPlan.active() || !mPaces.ok || today == 0) {
        return;
    }
    uint8_t notice = Info::Moved;
    uint8_t whyNot = 0;   // TP8: with NotAllowed after holding the plan, PlanRules::Settled::Denied
    bool save = true;
    const auto result = [&](PlanRules::MoveResult r) {
        notice = r == PlanRules::MoveResult::Ok ? Info::Moved
               : r == PlanRules::MoveResult::NotAllowed ? Info::NotAllowed : Info::NothingToMove;
        save = r == PlanRules::MoveResult::Ok;
    };
    switch (event.what) {
    case A::AcceptOffer: {
        const PlanRules::Offer o = PlanRules::offer(mPlan, *def, mPaces.paces, today);
        if (o.kind != PlanRules::Offer::Kind::None) {
            PlanRules::acceptOffer(mPlan, o, today);
            break;
        }
        // TP8: the offer to hold the plan. Answered either way (a refusal by the rules is answered too, with
        // its reason, so that it is not asked again for the same sessions).
        const Review::Insight in = Review::analyse(mReviews);
        if (!in.offerEase()) {
            notice = Info::NothingToMove;
            save = false;
            break;
        }
        PlanRules::Settled::Denied why = PlanRules::Settled::Denied::None;
        if (PlanRules::easeNextWeek(mPlan, *def, today, &why)) {
            notice = Info::Moved;
            LOG_INFO("The plan is held: next week runs this week's plan week again\n");
        } else {
            notice = Info::NotAllowed;
            whyNot = static_cast<uint8_t>(why);
            save = false;
        }
        mReviews.handled = in.newest;
        saveReviews();
    } break;
    case A::DeclineOffer: {
        const PlanRules::Offer o = PlanRules::offer(mPlan, *def, mPaces.paces, today);
        if (o.kind != PlanRules::Offer::Kind::None) {
            PlanRules::declineOffer(mPlan, o);
            break;
        }
        const Review::Insight in = Review::analyse(mReviews);   // TP8: not now; not asked again for these sessions
        if (in.offerEase()) {
            mReviews.handled = in.newest;
            saveReviews();
        }
        notice = Info::NoNotice;
        save = false;
    } break;
    case A::Feel:
        // TP8: how the runner felt, asked after the session just saved. Skipped (0) leaves it blank.
        if (mReviewDate != 0 && event.arg != 0 && mReviews.setFeel(mReviewDate, event.arg)) {
            saveReviews();
            LOG_INFO("Felt %s after the session of %lu\n", ReviewText::feelName(event.arg),
                     static_cast<unsigned long>(mReviewDate));
        }
        mReviewDate = 0;
        updateToday(false);   // the offer's words depend on it
        sendPlanToday();
        return;
    case A::DoTomorrow:   result(PlanRules::doTomorrowToday(mPlan, *def, mPaces.paces, today)); break;
    case A::MoveTomorrow: result(PlanRules::moveTodayTomorrow(mPlan, *def, mPaces.paces, today)); break;
    case A::Skip:         result(PlanRules::skipToday(mPlan, *def, mPaces.paces, today)); break;
    case A::MoveToToday:
        result(PlanRules::moveToToday(mPlan, *def, mPaces.paces, event.date, today));
        LOG_INFO("Move %lu to today: %u\n", static_cast<unsigned long>(event.date), static_cast<unsigned>(notice));
        break;
    case A::SwapWithToday:
        result(PlanRules::swapWithToday(mPlan, *def, mPaces.paces, event.date, today));
        LOG_INFO("Swap %lu with today: %u\n", static_cast<unsigned long>(event.date), static_cast<unsigned>(notice));
        break;
    case A::Pause:        PlanRules::pause(mPlan, today); break;
    case A::Resume: {
        uint32_t days = 0;
        const PlanRules::Resumed r = PlanRules::resume(mPlan, *def, mPaces.paces, today, &days);
        LOG_INFO("Plan resumed after %lu days: %u\n", static_cast<unsigned long>(days), static_cast<unsigned>(r));
    } break;
    case A::AnswerKeep:   PlanRules::answerAsk(mPlan, false, today); break;
    case A::AnswerUpdate:
        PlanRules::answerAsk(mPlan, true, today);
        mConfigDirty = true;
        break;
    case A::EndPlan: {
        // No plan: the phone's field goes to none and the plan is read from it, which clears it.
        CustomMessage::PlanSetupInfo i = toSetupInfo(mPlan.setup);
        i.plan = 0;
        writeConfig(i);
        LOG_INFO("The plan is ended on the watch\n");
        loadConfig();
        updateToday();
        sendPlanToday();
        return;
    }
    default:
        return;
    }
    if (save) {
        savePlan();
    }
    LOG_INFO("Plan action %u: notice %u\n", static_cast<unsigned>(event.what), static_cast<unsigned>(notice));
    updateToday();
    mTodayInfo.notice = notice;
    mTodayInfo.why    = whyNot;
    sendPlanToday();
    mTodayInfo.notice = 0;
    mTodayInfo.why    = 0;
}

void Service::writeConfig(const CustomMessage::PlanSetupInfo& i)
{
    // The phone's fields for a plan (not the half, nor easy by heart rate, which stay as set).
    char text[24] = {};
    mConfig->setInt(TrainingConfig::kPlan, i.plan);
    mConfig->setInt(TrainingConfig::kLevel, i.level);
    std::snprintf(text, sizeof(text), "%u:%02u", static_cast<unsigned>(i.fiveKSec / 60),
                  static_cast<unsigned>(i.fiveKSec % 60));
    mConfig->setString(TrainingConfig::kFiveK, text);
    mConfig->setBool(TrainingConfig::kFiveKRecent, i.fiveKRecent);
    for (uint8_t d = 0; d < 7; ++d) {
        mConfig->setBool(TrainingConfig::kRunDay[d], ((i.days >> d) & 1u) != 0);
    }
    mConfig->setInt(TrainingConfig::kLongRunDay, i.longDay + 1);
    text[0] = '\0';
    if (i.raceDate != 0) {
        XTraining::TimeText::date(i.raceDate, text, sizeof(text));
    }
    mConfig->setString(TrainingConfig::kRaceDate, text);
    if (!mConfig->save()) {
        LOG_ERROR("Could not write the plan to app_config.json\n");
    }
}

void Service::sendPlanWeek(SDK::Workout::Ymd today)
{
    using namespace XTraining;
    auto msg = SDK::make_msg<CustomMessage::PlanWeek>(mKernel);
    if (!msg) {
        return;
    }
    CustomMessage::PlanWeekInfo& w = msg->info;
    w = CustomMessage::PlanWeekInfo{};
    const PlanDef* def = PlanData::find(mPlan.setup.plan);
    DaySession days[7];
    if (def != nullptr && mPlan.active() && mPaces.ok && mSetupProblem == nullptr && today != 0) {
        const uint8_t runWeek = PlanProgress::weekToShow(mPlan.calendar, today);
        if (PlanRules::week(mPlan, *def, mPaces.paces, runWeek, days)) {
            w.ok      = true;
            w.runWeek = runWeek;
            w.weeks   = mPlan.calendar.weeks;
            w.phase   = static_cast<uint8_t>(days[0].phase);
            for (uint8_t d = 0; d < 7; ++d) {
                w.day[d].date = days[d].date;
                w.day[d].kind = static_cast<uint8_t>(days[d].asRun.kind);
                w.day[d].mark = static_cast<uint8_t>(PlanProgress::mark(days[d], today, mPlan));
                w.day[d].key  = days[d].key;
            }
        }
    }
    msg.send();
}

void Service::sendPlanOverview(SDK::Workout::Ymd today)
{
    using namespace XTraining;
    using Info = CustomMessage::PlanTodayInfo;
    auto msg = SDK::make_msg<CustomMessage::PlanOverview>(mKernel);
    if (!msg) {
        return;
    }
    CustomMessage::PlanOverviewInfo& o = msg->info;
    o = CustomMessage::PlanOverviewInfo{};
    // The state, as Today has it (no plan, a problem, before, in, after).
    o.status = mTodayInfo.status;
    copyText(o.problem, sizeof(o.problem), mTodayInfo.status == Info::Problem ? mTodayInfo.name : "");
    const PlanDef* def = PlanData::find(mPlan.setup.plan);
    if (def != nullptr && mPlan.active() && mPaces.ok && mSetupProblem == nullptr && today != 0) {
        const Calendar& cal = mPlan.calendar;
        o.plan     = static_cast<uint8_t>(mPlan.setup.plan);
        o.level    = mPlan.setup.level;
        o.runDays  = WeekLayout::dayCount(mPlan.setup.days);
        o.runWeek  = PlanProgress::weekToShow(cal, today);
        o.weeks    = cal.weeks;
        o.start    = cal.start;
        o.end      = Date::addDays(cal.start, static_cast<int32_t>(cal.weeks) * 7 - 1);
        o.raceDate = mPlan.setup.raceDate;
        for (uint8_t w = 0; w < cal.weeks && w < CustomMessage::PlanOverviewInfo::kMaxWeeks; ++w) {
            const Week& wk = PlanSchedule::weekFor(*def, cal, w, mPlan.setup.fiveKRecent);
            o.phase[w] = static_cast<uint8_t>(wk.phase);
        }
        const PlanProgress::Counts c = PlanProgress::counts(mPlan, *def, mPaces.paces, today);
        o.total        = c.total;
        o.soFar        = c.soFar;
        o.done         = c.done;
        o.weekSessions = c.weekSessions;
        o.weekDone     = c.weekDone;
        // X Run's VO2max (TP4): shown, never used for paces; the start figure for the VO2max block.
        o.vo2X10      = mRunVo2.x10;
        o.vo2StartX10 = mPlan.vo2StartX10;
    }
    msg.send();
}

void Service::sendPlanForm()
{
    // TP8: the Form page: the newest reviewed sessions (oldest first) and the one line about them.
    using namespace XTraining;
    auto msg = SDK::make_msg<CustomMessage::PlanForm>(mKernel);
    if (!msg) {
        return;
    }
    CustomMessage::PlanFormInfo& f = msg->info;
    f = CustomMessage::PlanFormInfo{};
    const uint8_t n = mReviews.count();
    const uint8_t from = n > CustomMessage::PlanFormInfo::kMax ? static_cast<uint8_t>(n - CustomMessage::PlanFormInfo::kMax) : 0;
    for (uint8_t i = from; i < n; ++i) {
        const ReviewEntry& e = mReviews.at(i);
        CustomMessage::PlanFormInfo::Row& r = f.row[f.count++];
        r.date   = e.date;
        r.judged = e.judged() ? 1 : 0;
        r.inPct  = e.inPct;
        r.dir    = static_cast<uint8_t>(e.dir());
        r.feel   = e.feel;
    }
    const Review::Insight in = Review::analyse(mReviews);
    f.line  = static_cast<uint8_t>(Review::lineFor(in));
    f.lineN = in.offRun;
    msg.send();
}

void Service::sendPlanPaces()
{
    using namespace XTraining;
    auto msg = SDK::make_msg<CustomMessage::PlanPaces>(mKernel);
    if (!msg) {
        return;
    }
    CustomMessage::PlanPacesInfo& p = msg->info;
    p = CustomMessage::PlanPacesInfo{};
    if (mPhoneSetup.plan != PlanId::None && mSetupProblem == nullptr && mPaces.ok) {
        const Paces& q = mPaces.paces;
        p.ok         = true;
        p.easyFast   = q.easyFast;
        p.easySlow   = q.easySlow;
        p.marathon   = q.marathon;
        p.half       = q.half;
        p.threshold  = q.threshold;
        p.tenK       = q.tenK;
        p.interval   = q.interval;
        p.repetition = q.repetition;
        p.fiveK      = q.fiveK;
        p.fiveKSec   = mPlan.setup.fiveKSec;
        p.fiveKDate  = mPlan.setup.fiveKDate;
        p.halfSec    = mPlan.setup.halfSec;
        p.halfDate   = mPlan.setup.halfDate;
        p.halfUsed   = mPaces.halfAs5kSec != 0;
        p.halfAs5kSec       = mPaces.halfAs5kSec;
        p.gap               = mPaces.enduranceGap;
        p.predicted10kSec   = mPaces.predicted10kSec;
        p.predictedHalfSec  = mPaces.predictedHalfSec;
        p.predictedMarathonSec = mPaces.predictedMarathonSec;
    }
    msg.send();
}

bool Service::planDay(SDK::Workout::Ymd date, XTraining::DaySession& out) const
{
    using namespace XTraining;
    const PlanDef* def = PlanData::find(mPlan.setup.plan);
    if (def == nullptr || !mPlan.active() || !mPaces.ok || date == 0) {
        return false;
    }
    return PlanRules::sessionOn(mPlan, *def, mPaces.paces, date, out);   // the plan's memory applied (TP5)
}

bool Service::nextSession(SDK::Workout::Ymd from, XTraining::DaySession& out) const
{
    // At most two weeks on: every week of every plan has a run in it.
    using namespace XTraining;
    for (int32_t d = 0; d < 14; ++d) {
        if (planDay(Date::addDays(from, d), out) && out.asRun.kind != Kind::Rest) {
            return true;
        }
    }
    return false;
}

bool Service::buildPlanDay(SDK::Workout::Ymd date)
{
    // A day's session into mProgram, for the GUI's step list. Only before a run.
    using namespace XTraining;
    const PlanDef* def = PlanData::find(mPlan.setup.plan);
    DaySession day;
    if (mTrackState != Track::State::INACTIVE || def == nullptr || !planDay(date, day)
        || day.asRun.kind == Kind::Rest) {
        return false;
    }
    BuildOptions o;
    o.level = mPlan.setup.level;
    o.easyByHr = mPlan.setup.easyByHr;
    o.repsByDistance = mPlan.setup.repsByDistance;
    // The meta stays (mSessionMeta, which only a run reads, and not before it is started again): the step
    // list shows a treadmill's belt speeds from it.
    return PlanBuilder::build(day.asRun, mPaces.paces, o, def->raceCm, mProgram, mSessionMeta);
}

void Service::sendPlanToday()
{
    SDK::send_msg<CustomMessage::PlanToday>(mKernel, mTodayInfo);
}

bool Service::startPlannedSession()
{
    using namespace XTraining;
    updateToday(false);   // the day may have changed since the GUI started (the glance's file waits for the run's end)
    using Info = CustomMessage::PlanTodayInfo;
    if (mTodayInfo.status != Info::Session && mTodayInfo.status != Info::Done) {
        LOG_WARNING("No planned session today; this is a free run\n");
        return false;
    }
    const PlanDef* def = PlanData::find(mPlan.setup.plan);
    BuildOptions o;
    o.level = mPlan.setup.level;
    o.easyByHr = mPlan.setup.easyByHr;
    o.repsByDistance = mPlan.setup.repsByDistance;
    if (def == nullptr || !PlanBuilder::build(mToday.asRun, mPaces.paces, o, def->raceCm, mProgram, mSessionMeta)) {
        LOG_WARNING("Today's session could not be built; this is a free run\n");
        return false;
    }
    mEngine.start(mProgram, 0, 0);
    mLeadIn.stepStarted();
    startWorkoutStep();
    mRepResult[0] = '\0';
    mRepAim[0]    = '\0';
    mRepVerdict   = 0;
    mReviewAcc.reset();   // TP8
    mReviewDate   = 0;
    mPlannedRun  = true;
    mPlannedDate = mToday.date;
    mTrialSec    = 0;   // a trial's time is set when its effort runs out (onWorkoutStepEnded)
    LOG_INFO("Planned session started: %s, %u steps, about %lu s and %lu m (week %u of %u)\n", mProgram.name,
             static_cast<unsigned>(mProgram.stepCount), static_cast<unsigned long>(mSessionMeta.plannedSec),
             static_cast<unsigned long>(mSessionMeta.plannedM), static_cast<unsigned>(mToday.runWeek + 1),
             static_cast<unsigned>(mPlan.calendar.weeks));
    return true;
}

void Service::recordPlannedRun(const ActivityWriter::TrackData& track)
{
    using namespace XTraining;
    using Saved = CustomMessage::PlanSavedInfo;
    mPlannedRun = false;
    // Done, part done, or too short to count (PlanState.hpp, judgeSession()).
    DayStatus status = DayStatus::Missed;
    uint8_t outcome = Saved::TooShort;
    // TP5: a time trial or race whose effort ran its whole distance counts, however short its warm-up
    // and cool-down (the estimate takes typical ones): the effort is the session.
    const bool effortRan = mTrialSec != 0;
    Review::Result review;   // TP8: how it kept to its paces; not judged unless it counted
    const bool counted = judgeSession(mWorkoutReachedEnd, static_cast<uint32_t>(track.duration),
                                      mSessionMeta.plannedSec, status);
    if (!counted && effortRan) {
        status = mWorkoutReachedEnd ? DayStatus::Done : DayStatus::PartDone;
    }
    if (!counted && !effortRan) {
        LOG_INFO("Planned session too short to count: %lu of %lu s\n", static_cast<unsigned long>(track.duration),
                 static_cast<unsigned long>(mSessionMeta.plannedSec));
    } else {
        mPlan.record({mPlannedDate, mSessionMeta.session.kind, status, static_cast<uint32_t>(mStartUtc)});
        savePlan();
        outcome = status == DayStatus::Done ? Saved::Done : Saved::PartDone;
        LOG_INFO("Planned session %s: %lu, %s\n", status == DayStatus::Done ? "done" : "part done",
                 static_cast<unsigned long>(mPlannedDate), PlanText::name(mSessionMeta.session.kind));
        // TP8: the review of how it went, kept with the runner's feel (asked next, on the Feel screen).
        // A treadmill's speed is assumed, so it is not judged; its feel is still asked.
        review = mTreadmill ? Review::Result{} : mReviewAcc.finish();
        mReviews.record(ReviewEntry::from(mPlannedDate, mSessionMeta.session.kind, review));
        saveReviews();
        mReviewDate = mPlannedDate;
        LOG_INFO("Review: %s, %u s judged, %u%% in band, %u%% fast, gap %d s/km, fade %d, %u of %u reps in band\n",
                 review.judged ? "judged" : "not judged", static_cast<unsigned>(review.judgedSec),
                 static_cast<unsigned>(review.inPct), static_cast<unsigned>(review.fastPct),
                 static_cast<int>(review.gapSecKm), static_cast<int>(review.fadeSecKm),
                 static_cast<unsigned>(review.unitsIn), static_cast<unsigned>(review.units));
        // TP5: a time trial or race recalibrates the paces: faster applies, slower or a big jump asks.
        mTrialOutcome = Saved::NoTrial;
        mTrialFiveK = 0;
        if (mTrialSec != 0 && !mTreadmill) {   // a treadmill's distance is an estimate: its time says nothing of a 5K
            const PlanDef* td = PlanData::find(mPlan.setup.plan);
            const PlanRules::Recal r = PlanRules::onTrial(mPlan, mSessionMeta.session.kind,
                                                          td != nullptr ? td->raceCm / 100u : 0u, mTrialSec, mPlannedDate);
            savePlan();
            mTrialFiveK = static_cast<uint16_t>(r.fiveKSec > 3599u ? 3599u : r.fiveKSec);
            if (r.fiveKSec != 0) {
                mTrialOutcome = r.action == PlanRules::Recal::Action::Apply ? Saved::Applied
                              : r.action == PlanRules::Recal::Action::Ask ? (r.jump ? Saved::AsksJump : Saved::Asks)
                                                                            : Saved::Kept;
            }
            mConfigDirty = mConfigDirty || r.action == PlanRules::Recal::Action::Apply;
            LOG_INFO("Trial %lu s = a 5K of %lu s: action %u\n", static_cast<unsigned long>(mTrialSec),
                     static_cast<unsigned long>(r.fiveKSec), static_cast<unsigned>(r.action));
        }
    }
    mTrialSec = 0;
    // The Saved screen's lines (brief 8.3): how it counts, the week, and the next session.
    auto msg = SDK::make_msg<CustomMessage::PlanSaved>(mKernel);
    if (!msg) {
        return;
    }
    Saved& s = msg->info;
    s = Saved{};
    s.outcome = outcome;
    s.trial = mTrialOutcome;
    s.trialSec = mTrialFiveK;
    if (outcome == Saved::Done || outcome == Saved::PartDone) {
        s.askFeel = 1;
        if (review.judged) {
            s.reviewJudged = 1;
            s.inPct        = review.inPct;
            s.fastPct      = review.fastPct;
            s.gapSecKm     = review.gapSecKm;
            s.fadeSecKm    = review.fadeSecKm;
            s.units        = review.units;
            s.unitsIn      = review.unitsIn;
        }
        const Review::Insight in = Review::analyse(mReviews);
        s.offRun = in.offRun;
        s.asks   = in.offerEase() ? 1 : 0;
    }
    mTrialOutcome = Saved::NoTrial;
    mTrialFiveK = 0;
    const PlanDef* def = PlanData::find(mPlan.setup.plan);
    // The day the session was for, not the day it was saved: a run that crosses midnight still counts
    // in its own week and the next session is the one after it.
    const Ymd today = mPlannedDate != 0 ? mPlannedDate : localDate();
    if (def != nullptr && mPlan.active() && mPaces.ok && today != 0) {
        const PlanProgress::Counts c = PlanProgress::counts(mPlan, *def, mPaces.paces, today);
        s.runWeek      = PlanProgress::weekToShow(mPlan.calendar, today);
        s.weekDone     = c.weekDone;
        s.weekSessions = c.weekSessions;
        DaySession next;
        if (nextSession(Date::addDays(today, 1), next)) {
            s.nextDate = next.date;
            s.nextKind = static_cast<uint8_t>(next.asRun.kind);
        }
    }
    msg.send();
}

void Service::judgeRep(uint16_t endedStep, bool lapSaved, bool ranOut)
{
    // A short rep (its alerts held to the end, PLANS.md 2.5) is judged by its lap: the next
    // step's card says "Last rep 1:36, aim 1:34-1:40" (brief 8.2). Anything else clears it.
    using namespace XTraining;
    mRepResult[0] = '\0';
    mRepAim[0]    = '\0';
    mRepVerdict   = 0;
    if (!mPlannedRun || !lapSaved || endedStep >= SDK::Workout::kMaxSteps
        || mSessionMeta.alert[endedStep] != AlertMode::AtEnd || mSummary.laps.empty()) {
        return;
    }
    const LapSummary& lap = mSummary.laps.back();
    const SDK::Workout::Step& s = mProgram.steps[endedStep];
    const RepJudge::Result r = RepJudge::judge(s, static_cast<uint32_t>(lap.duration),
                                               static_cast<uint32_t>(lap.distance + 0.5f), ranOut);
    if (!r.ok) {
        return;
    }
    // A pace per mile in imperial; a rep's time is a time.
    const auto unit = [this](uint32_t v, bool time) {
        const uint32_t u = time || !mIsImperial
                         ? v : static_cast<uint32_t>((static_cast<uint64_t>(v) * 1609344u + 500000u) / 1000000u);
        return u > 5999u ? 5999u : u;   // 99:59 at most, as the text has room for
    };
    const uint32_t v = unit(r.value, r.byTime);
    char text[48];   // the compiler cannot see the 99:59 cap; the copy cuts to the field
    if (r.byTime) {
        std::snprintf(text, sizeof(text), "Last rep %u:%02u", static_cast<unsigned>(v / 60), static_cast<unsigned>(v % 60));
    } else {
        std::snprintf(text, sizeof(text), "Last rep %u:%02u %s", static_cast<unsigned>(v / 60),
                      static_cast<unsigned>(v % 60), mIsImperial ? "/mi" : "/km");
    }
    copyText(mRepResult, sizeof(mRepResult), text);
    if (r.fastEnd != 0) {
        const uint32_t a = unit(r.fastEnd, r.byTime);
        const uint32_t b = unit(r.slowEnd, r.byTime);
        std::snprintf(text, sizeof(text), "aim %u:%02u-%u:%02u", static_cast<unsigned>(a / 60),
                      static_cast<unsigned>(a % 60), static_cast<unsigned>(b / 60), static_cast<unsigned>(b % 60));
        copyText(mRepAim, sizeof(mRepAim), text);
    }
    mRepVerdict = static_cast<uint8_t>(r.verdict);
    if (!mTreadmill) {   // TP8: the rep counts in the session's review, by its time
        mReviewAcc.addRep(Review::repCls(r.verdict), Review::repGapSecKm(s, r), static_cast<uint32_t>(lap.duration));
    }
    LOG_INFO("Rep judged: %s %s (verdict %u)\n", mRepResult, mRepAim, static_cast<unsigned>(mRepVerdict));
}

bool Service::holdToStart(const SDK::Workout::Step& s) const
{
    // The open warm-up before a time trial or race: the lap button starts the effort, so a
    // stray press must not (the coach review; NOTES "TP3").
    using XTraining::Kind;
    const Kind k = mSessionMeta.session.kind;
    return mPlannedRun && (k == Kind::TimeTrial5k || k == Kind::TimeTrial10k || k == Kind::Race)
        && s.intensity == SDK::Workout::Intensity::Warmup && s.end == SDK::Workout::StepEnd::Open;
}

bool Service::zoneAlertAllowed(SDK::Workout::ZoneAlerts::Alert alert)
{
    using XTraining::AlertMode;
    using Alert = SDK::Workout::ZoneAlerts::Alert;
    if (!mPlannedRun) {
        return true;   // a workout from UNA's library alerts as UNA's does
    }
    const uint16_t step = mEngine.status().step;
    AlertMode mode = step < SDK::Workout::kMaxSteps ? mSessionMeta.alert[step] : AlertMode::Both;
    // The race itself follows the Race alerts setting (TP3): off, too fast in the first 2 km, or both.
    if (mSessionMeta.session.kind == XTraining::Kind::Race && step < SDK::Workout::kMaxSteps
        && mProgram.steps[step].intensity == SDK::Workout::Intensity::Active) {
        mode = XTraining::raceAlertMode(mSettings.raceAlerts, mEngine.status().stepDistanceCm, mode, kRaceAlertCm);
    }
    switch (alert) {
    case Alert::Above:
        if (mode == AlertMode::None || mode == AlertMode::AtEnd) {
            return false;
        }
        mOutAlerted = true;
        return true;
    case Alert::Below:
        if (mode != AlertMode::Both) {
            return false;   // easy steps never say "too slow" (REVIEW.md C3)
        }
        mOutAlerted = true;
        return true;
    case Alert::BackIn: {
        // Only after an alert that played: a held-back "too slow" has no "back in".
        const bool ok = mOutAlerted;
        mOutAlerted = false;
        return ok;
    }
    default:
        return true;
    }
}
