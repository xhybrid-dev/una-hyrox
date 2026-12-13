/**
 ******************************************************************************
 * @file    Service.cpp
 * @brief   HybridX Ride background logic: runs a ride and records it
 *          (see the header).
 ******************************************************************************
 */

#include "Service.hpp"

#include <cstdio>
#include <cstring>
#include <memory>
#include <new>

#include "ActivityLink.hpp"
#include "SafeFile.hpp"
#include "StreakNow.hpp"
#include "TrainingLoad.hpp"
#include "RideAltitude.hpp"
#include "RideFit.hpp"
#include "RideText.hpp"

#include "SDK/Messages/AccessoryMessages.hpp"
#include "SDK/Messages/CommandMessages.hpp"
#include "SDK/Messages/MessageGuard.hpp"
#include "SDK/Messages/SensorLayerMessages.hpp"
#include "SDK/SensorLayer/DataParsers/SensorDataParserBatteryLevel.hpp"
#include "SDK/SensorLayer/DataParsers/SensorDataParserGpsDistance.hpp"
#include "SDK/SensorLayer/DataParsers/SensorDataParserGpsLocation.hpp"
#include "SDK/SensorLayer/DataParsers/SensorDataParserGpsSpeed.hpp"
#include "SDK/SensorLayer/DataParsers/SensorDataParserHeartRateEx.hpp"
#include "SDK/SensorLayer/DataParsers/SensorDataParserPressure.hpp"
#include "SDK/SensorLayer/DataParsers/SensorDataParserWristMotion.hpp"
#include "SDK/Tools/FirmwareVersion.hpp"

#define LOG_MODULE_PRX      "Service"
#define LOG_MODULE_LEVEL    LOG_LEVEL_DEBUG
#include "SDK/UnaLogger/Logger.h"

namespace
{
/// The ride and its laps (about 4.4 KB) live in static storage, not on the
/// service's small stack.
Ride::RideModel sModel;
Ride::FitLap       sFitLaps[Ride::kMaxLaps];
/// The indoor plan over the model (a free ride: no plan, the button laps).
Ride::PlanRunner   sRunner;

/// The app's folder name: what Streak shows and keys sessions by.
constexpr const char* kAppFolder = "HybridXRide";

/// Metres to centimetres, rounded, never negative, capped at what a uint32 holds.
uint32_t toCm(float metres)
{
    if (!(metres > 0.0f)) {
        return 0;
    }
    const float cm = metres * 100.0f + 0.5f;
    return cm >= 4294967040.0f ? UINT32_MAX : static_cast<uint32_t>(cm);
}

#if defined(SIMULATOR)
/// The simulator's GPS never stops (the SDK's loop rides on at 20 to 30 km/h), so to show
/// auto-pause a capture puts a file named sim_stopped in the app's folder: while it is there
/// the speed reads 0, as at the lights. The simulator only; never on a watch.
bool simStopped(SDK::Kernel &kernel)
{
    auto file = kernel.fs.file("sim_stopped");
    if (!file || !file->open(false, false)) {
        return false;
    }
    file->close();
    return true;
}
#endif
} // namespace

Service::Service(SDK::Kernel &kernel)
    : mKernel(SDK::KernelProviderService::GetInstance().getKernel())
    , mWriter(mKernel, "Activity")
    , mTimeTracker(mKernel.sys)
    , mHrSensor(SDK::Sensor::Type::HEART_RATE_EX, skSamplePeriod, skSampleLatency)
    , mBatterySensor(SDK::Sensor::Type::BATTERY_LEVEL)
    , mWristSensor(SDK::Sensor::Type::WRIST_MOTION)
    , mGpsLocation(SDK::Sensor::Type::GPS_LOCATION, skSamplePeriod, skSampleLatency)
    , mGpsSpeed(SDK::Sensor::Type::GPS_SPEED, skSamplePeriod, skSampleLatency)
    , mGpsDistance(SDK::Sensor::Type::GPS_DISTANCE, skSamplePeriod, skSampleLatency)
    , mPressure(SDK::Sensor::Type::PRESSURE, skSamplePeriod, skSampleLatency)
    , mAltitudeFilter(skAltitudeAlpha)
{
    (void)kernel;
    mDistance.init();
    mAltitude.init(skAltitudeMinChangeM);
}

bool Service::sessionActive() const
{
    const Ride::RunState s = sModel.state();
    return s == Ride::RunState::Running || s == Ride::RunState::Paused;
}

void Service::run()
{
    LOG_INFO("thread started\n");
    mTimeTracker.init();

    // Finish anything a previous boot left half-written before a new ride
    // can start.
    if (mWriter.recoverInterrupted()) {
        LOG_INFO("Recovered an interrupted activity\n");
        notifyNewActivity();
    }
    loadSettings();

    const uint32_t bootMs = mKernel.sys.getTimeMs();

    while (true) {
        SDK::MessageBase *msg = nullptr;
        if (mKernel.comm.getMessage(msg, skWaitMs)) {
            switch (msg->getType()) {
            case SDK::MessageType::COMMAND_APP_STOP:
                LOG_INFO("Force exit from the application\n");
                // The kernel is taking the app down: bank what we have.
                finish(true, true);
                disconnectSensors();
                releaseGps();
                mKernel.comm.releaseMessage(msg);
                return;

            case SDK::MessageType::COMMAND_APP_NOTIF_GUI_RUN:
                LOG_INFO("GUI is now running\n");
                mGuiStarted  = true;
                mGuiGoneAtMs = 0;
                if (!mWristSensor.isConnected()) {
                    mWristSensor.connect();
                }
                // Heart rate (and the strap, when external HR is on in the watch's
                // settings) from the start screen on, so both are ready by Start.
                if (!mHrSensor.isConnected()) {
                    mHrSensor.connect();
                }
                requestAccessoryPrepare();
                readSystemSettings();
                // Outdoors the GPS starts looking now, so the fix is there by Start.
                mGpsWanted = mSettings.outdoor;
                mGpsSentState = 255;
                sendSettings();
                sendUpdate();
                break;

            case SDK::MessageType::COMMAND_APP_NOTIF_GUI_STOP:
                LOG_INFO("GUI has stopped\n");
                mGuiStarted = false;
                // A screen that has gone cannot be lit by a wrist raise.
                mWristSensor.disconnect();
                if (!sessionActive()) {
                    // Nothing is running and nothing else will reclaim the
                    // service: leave, as Knitting does.
                    requestAccessoryRelease();
                    mKernel.comm.releaseMessage(msg);
                    disconnectSensors();
                    releaseGps();
                    return;
                }
                // A ride is running: keep recording. Saved if the screen stays away.
                mGuiGoneAtMs = mKernel.sys.getTimeMs();
                if (mGuiGoneAtMs == 0) {
                    mGuiGoneAtMs = 1;
                }
                break;

            case SDK::MessageType::EVENT_SENSOR_LAYER_DATA: {
                auto *event = static_cast<SDK::Message::Sensor::EventData *>(msg);
                SDK::Sensor::DataBatch batch(event->data, event->count, event->stride);
                onSensorData(event->handle, batch);
            } break;

            case SDK::MessageType::EVENT_ACCESSORY_STATUS: {
                auto *evt = static_cast<SDK::Message::Accessory::EventStatus *>(msg);
                LOG_INFO("Accessory status: state %u\n", static_cast<unsigned>(evt->state));
                auto out = SDK::make_msg<CustomMessage::AccessoryStatusUpd>(mKernel);
                if (out) {
                    out->state = static_cast<uint8_t>(evt->state);
                    std::strncpy(out->name, evt->name, sizeof(out->name) - 1u);
                    out.send();
                }
            } break;

            case CustomMessage::SESSION_START:
                startSession();
                break;

            case CustomMessage::SESSION_LAP:
                lap();
                break;

            case CustomMessage::SESSION_PAUSE:
                pause();
                break;

            case CustomMessage::SESSION_RESUME:
                resume();
                break;

            case CustomMessage::SESSION_STOP: {
                auto *m = static_cast<CustomMessage::SessionStop *>(msg);
                finish(m->save != 0, false);
            } break;

            case CustomMessage::SESSION_LAPS_REQUEST: {
                auto *m = static_cast<CustomMessage::SessionLapsRequest *>(msg);
                sendLaps(m->first);
            } break;

            case CustomMessage::SET_AUTO_LAP: {
                auto *m = static_cast<CustomMessage::SetAutoLap *>(msg);
                setAutoLap(m->minutes, m->km);
            } break;

            case CustomMessage::SET_AUTO_PAUSE: {
                auto *m = static_cast<CustomMessage::SetAutoPause *>(msg);
                setAutoPause(m->on != 0);
            } break;

            case CustomMessage::SET_PLAN: {
                auto *m = static_cast<CustomMessage::SetPlan *>(msg);
                setPlan(m->plan);
            } break;

            case CustomMessage::SET_MODE: {
                auto *m = static_cast<CustomMessage::SetMode *>(msg);
                setMode(m->outdoor != 0);
            } break;

            default:
                // Unknown messages are ignored, but still released
                // (Docs/service-lifecycle.md).
                break;
            }

            mKernel.comm.releaseMessage(msg);
        }

        // Unsigned subtraction stays right across the millisecond clock's wrap.
        const uint32_t nowMs = mKernel.sys.getTimeMs();
        maintainGps(nowMs);
        tick();
        if (!mGuiStarted) {
            if (sessionActive()) {
                if (mGuiGoneAtMs != 0 && nowMs - mGuiGoneAtMs >= kGuiGoneGraceMs) {
                    LOG_INFO("GUI gone %lu ms with a ride running: saving and exiting\n",
                             static_cast<unsigned long>(nowMs - mGuiGoneAtMs));
                    finish(true, true);
                    return;
                }
            } else if (nowMs - bootMs >= skNoGuiGraceMs) {
                LOG_INFO("No ride and no GUI: exiting\n");
                disconnectSensors();
                releaseGps();
                return;
            }
        }
    }
}

// -- The ride ---------------------------------------------------------------

void Service::startSession()
{
    if (sessionActive()) {
        return;
    }

    Ride::RideConfig cfg;
    cfg.zones     = mZones;
    cfg.weightG   = mWeightG;
    cfg.autoLapMs = static_cast<uint32_t>(mSettings.autoLapMin) * 60000u;
    cfg.outdoor   = mSettings.outdoor;
    // Outdoors the auto lap can be a distance instead (one at a time: RideSettings).
    cfg.autoLapDistCm = cfg.outdoor && mSettings.autoLapMin == 0
                            ? static_cast<uint32_t>(mSettings.autoLapKm) * 100000u : 0u;
    // A plan is indoors only: outdoors the road decides.
    Ride::PlanConfig plan = mSettings.plan;
    if (cfg.outdoor) {
        plan.type = Ride::SessionType::Plain;
    }

    // The GPS counters start from nothing: this ride's distance and climb only.
    mDistance.reset();
    mAltitude.reset();
    mAltitudeFilter.reset();
    mSentDistCm = mSentAscentCm = mSentDescentCm = 0;
    mBadAltitude = 0;
    mSpeedNowMmS = 0;
    mSpeedValid  = false;
    mSpeedSeqSeen = mSpeedSeq;
    mAutoPause.reset();
    mAutoPauseOn = cfg.outdoor && mSettings.autoPause;
    mAutoPaused  = false;
    mAutoPauses  = 0;

    mStartUtc = mTimeTracker.getExpectedUTC();
    // X Energy's Energy and this morning's readiness at the start (none without a fresh file).
    HybridXLink::energyAtStart(readEnergy(), mEnergy);
    mSecond.reset();
    mLogOk    = true;
    mBattery  = Ride::kBatteryUnknown;

    connectSensors();

    ActivityWriter::AppInfo info {};
    info.timestamp        = mStartUtc;
    info.appVersion       = SDK::ParseVersion(BUILD_VERSION).u32;
    info.devID            = DEV_ID;
    info.appID            = APP_ID;
    info.sportProfileName = "Ride";   // Race 5.28's experiment: whether anything honours it is unknown
    info.outdoor          = cfg.outdoor;
    mWriter.start(info);
    mFitOpen = true;

    const uint32_t nowMs = mKernel.sys.getTimeMs();
    sRunner.start(plan, sModel, nowMs, cfg);   // starts the model too
    LOG_INFO("Ride started (%s): auto lap %u min / %u km, auto-pause %s, plan %u (%u steps), weight %lu g\n",
             cfg.outdoor ? "outdoor" : "indoor", static_cast<unsigned>(mSettings.autoLapMin),
             static_cast<unsigned>(cfg.autoLapDistCm / 100000u), mAutoPauseOn ? "on" : "off",
             static_cast<unsigned>(sRunner.config().type), static_cast<unsigned>(Ride::stepCount(sRunner.config())),
             static_cast<unsigned long>(mWeightG));
    sendUpdate();
}

void Service::lap()
{
    const uint32_t nowMs = mKernel.sys.getTimeMs();
    if (sRunner.hasPlan()) {
        // The plan's steps end by themselves: the button does nothing.
        onCue(sRunner.press(sModel, nowMs));
        sendUpdate();
        return;
    }
    const Ride::LapResult r = sModel.lap(nowMs);
    if (r == Ride::LapResult::Ok) {
        lapEnded(nowMs, false);
    } else if (r == Ride::LapResult::Full) {
        LOG_WARNING("Lap refused: the ride is full\n");
        buzz(SDK::Message::RequestVibroPlay::SHORT_DOUBLE_CLICK_STRONG_1_100);
    }
    sendUpdate();
}

void Service::lapEnded(uint32_t nowMs, bool autoEnded)
{
    (void)nowMs;
    if (sModel.lapCount() < 2) {
        return;
    }
    (void)autoEnded;   // the lap itself says so
    buzz(SDK::Message::RequestVibroPlay::STRONG_CLICK_100);
    backlightOn();
    sendLapEvent(static_cast<uint8_t>(sModel.lapCount() - 2u), Ride::Cue::Round);
}

void Service::onCue(Ride::Cue cue)
{
    switch (cue) {
    case Ride::Cue::None:
        return;
    case Ride::Cue::Warning:
        buzzCue(cue);
        backlightOn();
        return;
    case Ride::Cue::Done:
        // The runner has paused the model: the file's timer stops here too.
        mWriter.pause(mTimeTracker.getExpectedUTC());
        mDistance.pause();
        mAltitude.pause();
        mSpeedNowMmS = 0;
        LOG_INFO("Plan done: %u laps; End or Discard to finish\n", static_cast<unsigned>(sModel.lapCount()));
        buzzCue(cue);
        backlightOn();
        sendLapEvent(static_cast<uint8_t>(sModel.lapCount() - 1u), cue);
        return;
    default:
        // A work or rest step began, or a free ride's lap was taken.
        buzzCue(cue);
        backlightOn();
        if (sModel.lapCount() >= 2) {
            sendLapEvent(static_cast<uint8_t>(sModel.lapCount() - 2u), cue);
        }
        return;
    }
}

void Service::sendLapEvent(uint8_t index, Ride::Cue cue)
{
    const Ride::LapStats &l = sModel.lapAt(index);
    Ride::LapEventData ev;
    ev.finishedLap = static_cast<uint8_t>(index + 1u);
    ev.autoEnded   = l.autoEnded ? 1u : 0u;
    ev.byDistance  = l.byDistance ? 1u : 0u;
    ev.cue         = static_cast<uint8_t>(cue);
    ev.kind        = l.kind;
    ev.round       = l.round;
    ev.durationMs  = l.activeMs;
    ev.hrAvg       = l.hrAvg();
    ev.distCm      = l.distCm;
    ev.avgSpeedMmS = l.avgSpeedMmS();
    SDK::send_msg<CustomMessage::SessionLapEvent>(mKernel, ev);
}

void Service::buzzCue(Ride::Cue cue)
{
    // HybridX Workout's patterns: one per cue, each different to the hand. The
    // warning is a countdown: three ticks a second apart, 3, 2, 1.
    using V = SDK::Message::RequestVibroPlay;
    auto vibro = SDK::make_msg<V>(mKernel);
    if (!vibro) {
        return;
    }
    uint32_t n = 0;
    auto note = [&](uint8_t effect, uint32_t pauseMs) {
        if (n < V::skMaxNotes) {
            vibro->notes[n].effect = effect;
            vibro->notes[n].pause  = pauseMs;
            ++n;
        }
    };
    switch (cue) {
    case Ride::Cue::Work:  note(V::LONG_DOUBLE_SHARP_CLICK_STRONG_1_100, 0); break;
    case Ride::Cue::Rest:  note(V::SHORT_DOUBLE_CLICK_MEDIUM_1_100, 0); break;
    case Ride::Cue::Round: note(V::STRONG_CLICK_100, 0); break;
    case Ride::Cue::Done:  note(V::ALERT_1000MS_100, 0); break;
    case Ride::Cue::Warning:
        note(V::SHARP_TICK_1_100, 0);
        note(0, 900);
        note(V::SHARP_TICK_1_100, 0);
        note(0, 900);
        note(V::SHARP_TICK_1_100, 0);
        break;
    case Ride::Cue::None:
    default:
        return;
    }
    vibro->notesCount = n;
    vibro.send();
}

void Service::pause()
{
    if (mAutoPaused) {
        // The rider asked while auto-pause held the ride: the pause is theirs now, so
        // moving off cannot resume it under the menu (the SDK Cycling example's rule).
        mAutoPaused = false;
        LOG_INFO("Auto-pause taken over by the rider\n");
        sendUpdate();
        return;
    }
    pauseBy(mKernel.sys.getTimeMs(), false);
}

void Service::resume()
{
    if (sRunner.done()) {
        // The plan is over: resuming would stretch its last step's lap.
        LOG_INFO("Resume refused: the plan is done\n");
        return;
    }
    resumeBy(mKernel.sys.getTimeMs(), false);
}

void Service::pauseBy(uint32_t nowMs, bool autoTrigger)
{
    if (sModel.pause(nowMs)) {
        mDistance.pause();
        mAltitude.pause();
        mSpeedNowMmS = 0;
        mAutoPaused  = autoTrigger;
        mWriter.pause(mTimeTracker.getExpectedUTC(), autoTrigger);
        sendUpdate();
    }
}

void Service::resumeBy(uint32_t nowMs, bool autoTrigger)
{
    if (sModel.resume(nowMs)) {
        mDistance.resume();
        mAltitude.resume();
        mAutoPaused = false;
        mWriter.resume(mTimeTracker.getExpectedUTC(), autoTrigger);
        sendUpdate();
    }
}

void Service::updateAutoPause(uint32_t nowMs)
{
    if (!mAutoPauseOn || sRunner.done()) {
        return;
    }
    // A new valid GPS speed since the last look (the SDK's freshness: the tick and the
    // samples are not phase-locked, so a tick may see none or two).
    const bool fresh = mSpeedSeq != mSpeedSeqSeen && mSpeedValid;
    mSpeedSeqSeen = mSpeedSeq;
    const float    v   = mSpeedMs < 0.0f ? 0.0f : (mSpeedMs > skMaxSpeedMs ? skMaxSpeedMs : mSpeedMs);
    const uint32_t mms = static_cast<uint32_t>(v * 1000.0f + 0.5f);
    using AP = Ride::AutoPause;
    const AP::RideState state = sModel.state() == Ride::RunState::Running
                                    ? AP::RideState::Running
                                    : (mAutoPaused ? AP::RideState::AutoPaused : AP::RideState::ManuallyPaused);
    const AP::Action a = mAutoPause.tick(fresh, mms, state);
    // Vibro only, no backlight: it happens at every traffic light. One pulse on pause,
    // two on resume, so the two can be told apart without looking (the SDK example's).
    using V = SDK::Message::RequestVibroPlay;
    if (a == AP::Action::Pause) {
        ++mAutoPauses;
        LOG_INFO("Auto-pause: paused at %lu mm/s\n", static_cast<unsigned long>(mms));
        pauseBy(nowMs, true);
        buzz(V::STRONG_CLICK_100);
    } else if (a == AP::Action::Resume) {
        LOG_INFO("Auto-pause: resumed at %lu mm/s\n", static_cast<unsigned long>(mms));
        resumeBy(nowMs, true);
        auto vibro = SDK::make_msg<V>(mKernel);
        if (vibro) {
            vibro->notes[0].effect = V::STRONG_CLICK_100;
            vibro->notes[0].pause  = 150;
            vibro->notes[1].effect = V::STRONG_CLICK_100;
            vibro->notesCount      = 2;
            vibro.send();
        }
    }
}

void Service::finish(bool save, bool bank)
{
    if (!sessionActive()) {
        return;
    }
    const uint32_t nowMs = mKernel.sys.getTimeMs();
    sModel.stop(nowMs);
    mAutoPaused = false;
    if (mAutoPauses > 0) {
        LOG_INFO("Auto-pause paused this ride %u times\n", static_cast<unsigned>(mAutoPauses));
    }
    // The session's training load (hybridx-link TrainingLoad.hpp): Edwards' TRIMP from
    // the time in each of the watch's zones, for Streak and the Saved screen.
    mLastLoad = HybridXLink::edwardsLoadMs(sModel.summary().zoneMs);
    mBatterySensor.disconnect();
    // The ride is over: the GPS is no longer wanted until the main menu asks again.
    releaseGps();
    mSpeedNowMmS = 0;

    if (!save) {
        mWriter.discard();
        mFitOpen = false;
        LOG_INFO("Ride discarded\n");
        sendSaved(false);
        sendUpdate();
        return;
    }

    Ride::FitSession fs;
    const uint8_t n = Ride::buildFit(sModel, sFitLaps, Ride::kMaxLaps, fs);
    for (uint8_t i = 0; i < n; ++i) {
        ActivityWriter::LapData lap {};
        lap.timeStart   = mStartUtc + static_cast<std::time_t>(sFitLaps[i].startSec);
        lap.timestamp   = mStartUtc + static_cast<std::time_t>(sFitLaps[i].startSec + sFitLaps[i].elapsedSec);
        lap.elapsed     = sFitLaps[i].elapsedSec;
        lap.duration    = sFitLaps[i].activeSec;
        lap.hrAvg       = sFitLaps[i].hrAvg;
        lap.hrMax       = sFitLaps[i].hrMax;
        lap.kcal        = sFitLaps[i].kcal;
        lap.restingKcal = sFitLaps[i].restingKcal;
        lap.autoEnded   = sFitLaps[i].autoEnded;
        lap.byDistance  = sFitLaps[i].byDistance;
        lap.rest        = sFitLaps[i].kind == static_cast<uint8_t>(Ride::StepKind::Rest);
        lap.distCm      = sFitLaps[i].distCm;
        lap.avgSpeedMmS = sFitLaps[i].avgSpeedMmS;
        lap.maxSpeedMmS = sFitLaps[i].maxSpeedMmS;
        lap.ascentM     = sFitLaps[i].ascentM;
        lap.descentM    = sFitLaps[i].descentM;
        mWriter.addLap(lap);
    }

    ActivityWriter::TrackData track {};
    track.timeStart     = mStartUtc;
    track.timestamp     = mStartUtc + static_cast<std::time_t>(fs.elapsedSec);
    track.elapsed       = fs.elapsedSec;
    track.duration      = fs.timerSec;
    track.hrAvg         = fs.hrAvg;
    track.hrMax         = fs.hrMax;
    track.kcal          = fs.kcal;
    track.metabolicKcal = fs.restingKcal;
    track.sport         = static_cast<uint8_t>(SDK::Fit::Sport::Cycling);
    track.subSport      = static_cast<uint8_t>(sModel.config().outdoor ? SDK::Fit::SubSport::Generic
                                                                        : SDK::Fit::SubSport::IndoorCycling);
    track.distCm        = fs.distCm;
    track.avgSpeedMmS   = fs.avgSpeedMmS;
    track.maxSpeedMmS   = fs.maxSpeedMmS;
    track.ascentM       = fs.ascentM;
    track.descentM      = fs.descentM;
    // X Energy's figures: Energy now, beside the start's.
    HybridXLink::energyAtEnd(readEnergy(), mEnergy);
    track.energyStart   = mEnergy.energyStart;
    track.energyEnd     = mEnergy.energyEnd;
    track.readiness     = mEnergy.readiness;

    const bool ok = mWriter.stop(track);
    mFitOpen = false;
    if (ok) {
        notifyNewActivity();
        LOG_INFO("Ride saved: %u laps, %u kcal%s\n", static_cast<unsigned>(n), static_cast<unsigned>(fs.kcal),
                 bank ? " (banked: the app was stopped)" : "");
        if (mBadAltitude > 0) {
            LOG_WARNING("%lu barometer readings were unusable and ignored\n", static_cast<unsigned long>(mBadAltitude));
        }
        writeActivityLink(fs);   // only for a ride whose .fit is safely saved
        sendStreakLine();
    } else {
        LOG_ERROR("Failed to write the activity file\n");
    }
    sendSaved(ok);
    sendUpdate();
}

// -- Once a second ---------------------------------------------------------------

void Service::tick()
{
    if (!sessionActive()) {
        return;
    }
    // Each new UTC second, however the 200 ms polling falls: a timer of "a
    // second since the last" drifted slow and dropped about one second in
    // twenty from X Sauna's file.
    const std::time_t utc = mTimeTracker.getExpectedUTC();
    if (!mSecond.take(static_cast<int64_t>(utc))) {
        return;
    }
    const uint32_t nowMs = mKernel.sys.getTimeMs();
    const uint16_t hr = currentHr(nowMs);

    // Before the sample, as the SDK example: a ride that has just stopped records no more.
    // At this tick's nowMs, the sample's: a resume at a later reading of the clock left the
    // model's last time ahead of the sample's, and the unsigned difference wrapped to 49.7
    // days of active time (Jon's ride, 12 December 2026: 99:59:59 on every face).
    updateAutoPause(nowMs);

    if (sModel.state() == Ride::RunState::Running) {
        // The sample first, so the record can carry the distance up to this second.
        const Ride::Motion motion = motionNow(nowMs);
        mSpeedNowMmS = motion.speedMmS;
        const bool autoLapped = sModel.addSample(nowMs, hr, motion);

        ActivityWriter::RecordData rec {};
        rec.timestamp = utc;
        rec.heartRate = static_cast<uint8_t>(hr > 255u ? 255u : hr);
        if (sModel.config().outdoor) {
            rec.hasPosition = mFix && nowMs - mFixAtMs <= skGpsMaxAgeMs;
            rec.latitude    = mLat;
            rec.longitude   = mLon;
            rec.hasAltitude = mAltitude.isValid();
            rec.altitudeM   = mAltitude.getCurrent();
            rec.hasSpeed    = mSpeedValid && nowMs - mSpeedAtMs <= skGpsMaxAgeMs;
            rec.speedMmS    = motion.speedMmS;
            rec.distCm      = sModel.distCm();
        }
        if (!mWriter.addRecord(rec)) {
            mLogOk = false;
        }
        if (autoLapped) {
            LOG_INFO("Auto lap: lap %u\n", static_cast<unsigned>(sModel.lapCount() - 1u));
            lapEnded(nowMs, true);
        }
        // An indoor plan: a step whose time is up ends, or warns that it soon will.
        onCue(sRunner.tick(sModel, nowMs));
    }

    if (mGuiStarted) {
        sendUpdate();
    }
}

// -- Sensors ---------------------------------------------------------------------

void Service::connectSensors()
{
    if (!mHrSensor.isConnected()) {
        mHrSensor.connect();
    }
    if (!mBatterySensor.isConnected()) {
        mBatterySensor.connect();
    }
    if (mSettings.outdoor) {
        // Idempotent, so a subscribe that lost the start-up race is retried on the next call.
        if (!mGpsLocation.isConnected()) { mGpsLocation.connect(); }
        if (!mGpsSpeed.isConnected())    { mGpsSpeed.connect(); }
        if (!mGpsDistance.isConnected()) { mGpsDistance.connect(); }
        if (!mPressure.isConnected())    { mPressure.connect(); }
        mGpsWanted = true;
    }
}

void Service::disconnectSensors()
{
    mHrSensor.disconnect();
    mBatterySensor.disconnect();
    mGpsSpeed.disconnect();
    mGpsDistance.disconnect();
    mPressure.disconnect();
}

void Service::releaseGps()
{
    // disconnect() is a no-op if never subscribed, and releases a listener whose connect
    // acknowledgement timed out (isConnected() would be false then).
    mGpsWanted = false;
    mGpsLocation.disconnect();
    mGpsSpeed.disconnect();
    mGpsDistance.disconnect();
    mPressure.disconnect();
    mFix = false;
}

void Service::maintainGps(uint32_t nowMs)
{
    if (mGpsWanted && mSettings.outdoor && !mGpsLocation.isConnected() &&
        nowMs - mGpsRetryAtMs >= skGpsRetryMs) {
        mGpsRetryAtMs = nowMs;
        mGpsLocation.connect();
    }
    if (mGuiStarted) {
        sendGps(nowMs);
    }
}

Ride::GpsState Service::gpsState(uint32_t nowMs) const
{
    if (!mSettings.outdoor || !mGpsWanted) {
        return Ride::GpsState::Off;
    }
    return mFix && nowMs - mFixAtMs <= skGpsMaxAgeMs ? Ride::GpsState::Fix : Ride::GpsState::Searching;
}

void Service::sendGps(uint32_t nowMs)
{
    const uint8_t state = static_cast<uint8_t>(gpsState(nowMs));
    if (state != mGpsSentState) {
        mGpsSentState = state;
        SDK::send_msg<CustomMessage::GpsStatusUpd>(mKernel, state);
    }
}

Ride::Motion Service::motionNow(uint32_t nowMs)
{
    Ride::Motion m;
    if (!sModel.config().outdoor) {
        return m;
    }
    // What the counters hold now, less what the model has already been given.
    const uint32_t dist = toCm(mDistance.getValueActive());
    if (dist > mSentDistCm) {
        m.distCm    = dist - mSentDistCm;
        mSentDistCm = dist;
    }
    const uint32_t up = toCm(mAltitude.getAscent());
    if (up > mSentAscentCm) {
        m.ascentCm    = up - mSentAscentCm;
        mSentAscentCm = up;
    }
    const uint32_t down = toCm(mAltitude.getDescent());
    if (down > mSentDescentCm) {
        m.descentCm    = down - mSentDescentCm;
        mSentDescentCm = down;
    }
    // Raw GPS speed while it is current and plausible; slower than walking is standing still.
    if (mSpeedValid && nowMs - mSpeedAtMs <= skGpsMaxAgeMs && mSpeedMs >= skMinSpeedMs &&
        mSpeedMs <= skMaxSpeedMs) {
        m.speedMmS = static_cast<uint32_t>(mSpeedMs * 1000.0f + 0.5f);
    }
    return m;
}

void Service::onSensorData(uint16_t handle, SDK::Sensor::DataBatch &batch)
{
    if (batch.size() == 0) {
        return;
    }
    if (mHrSensor.matchesDriver(handle)) {
        SDK::SensorDataParser::HeartRateEx p(batch[0]);
        if (p.isDataValid()) {
            mHrBpm   = p.getBpm();
            mHrTrust = static_cast<uint8_t>(p.getTrustLevel());
            mHrAtMs  = mKernel.sys.getTimeMs();
            mHaveHr  = true;
        }
    } else if (mBatterySensor.matchesDriver(handle)) {
        SDK::SensorDataParser::BatteryLevel p(batch[0]);
        if (p.isDataValid()) {
            const float level = p.getCharge();
            mBattery = level < 0.0f ? 0u : (level > 100.0f ? 100u : static_cast<uint8_t>(level + 0.5f));
        }
    } else if (mGpsLocation.matchesDriver(handle)) {
        SDK::SensorDataParser::GpsLocation p(batch[0]);
        if (p.isDataValid()) {
            mFix = p.isCoordinatesValid();
            if (mFix) {   // keep the last position when the fix goes
                float alt = 0.0f;
                p.getCoordinates(mLat, mLon, alt);
                mFixAtMs = mKernel.sys.getTimeMs();
            }
        }
    } else if (mGpsSpeed.matchesDriver(handle)) {
        SDK::SensorDataParser::GpsSpeed p(batch[0]);
        if (p.isDataValid()) {
            mSpeedMs    = p.getSpeed();
            mSpeedValid = p.isSpeedValid();   // already excludes dead reckoning
#if defined(SIMULATOR)
            if (simStopped(mKernel)) {
                mSpeedMs = 0.0f;
            }
#endif
            mSpeedAtMs  = mKernel.sys.getTimeMs();
            ++mSpeedSeq;                      // for auto-pause: one more sample
        }
    } else if (mGpsDistance.matchesDriver(handle)) {
        SDK::SensorDataParser::GpsDistance p(batch[0]);
        if (p.isDataValid()) {
            mDistance.add(p.getDistance());
        }
    } else if (mPressure.matchesDriver(handle)) {
        SDK::SensorDataParser::Pressure p(batch[0]);
        if (p.isDataValid()) {
            // The first good reading sets the ride's zero (its sea-level pressure). A reading
            // with no usable pressure or sea-level pressure is dropped before it can reach the
            // filter or the climb counter (NaN would spoil both for the whole ride).
            const bool first = !mAltitude.isValid();
            const float p0   = first ? p.getP0() : mSeaLevelPa;
            const float pa   = p.getPressure();
            if (Ride::usablePressurePa(pa) && Ride::usablePressurePa(p0)) {
                const float alt = SDK::SensorDataParser::Pressure::getAltitude(pa, p0);
                if (Ride::usableAltitudeM(alt)) {
                    if (first) {
                        mSeaLevelPa = p0;
                    }
                    mAltitude.add(mAltitudeFilter.execute(alt));
                } else {
                    ++mBadAltitude;
                }
            } else {
                ++mBadAltitude;
            }
        }
    } else if (mWristSensor.matchesDriver(handle)) {
        SDK::SensorDataParser::WristMotion p(batch[0]);
        if (p.isDataValid()) {
            backlightOn();
        }
    }
}

uint16_t Service::currentHr(uint32_t nowMs) const
{
    // The gate HybridX Race applies to what goes in the file: a real reading
    // with a trust level of 1 to 3, and not stale.
    if (!mHaveHr || nowMs - mHrAtMs > skHrMaxAgeMs) {
        return 0;
    }
    if (mHrBpm <= skHrMinValid || mHrTrust < 1u || mHrTrust > 3u) {
        return 0;
    }
    const int32_t bpm = static_cast<int32_t>(mHrBpm + 0.5f);
    return bpm > 255 ? 255u : static_cast<uint16_t>(bpm);
}

// -- Settings ----------------------------------------------------------------------

void Service::readSystemSettings()
{
    // As the SDK's Workout example (sendInitialInfoToGui): the profile's weight
    // when it has one, and its zone thresholds, the missing ones filled 20 bpm
    // apart. Read when the screen opens, so a change in the watch's settings
    // applies from the next ride.
    auto msg = SDK::make_msg<SDK::Message::RequestSystemSettings>(mKernel);
    if (!msg || !msg.send(100) || !msg.ok()) {
        LOG_WARNING("System settings not read: the defaults stand\n");
        return;
    }
    mImperial = msg->imperialUnits;
    if (msg->weightKg > 0.0f && msg->weightKg < 1000.0f) {
        mWeightG = static_cast<uint32_t>(msg->weightKg * 1000.0f + 0.5f);
    }
    const uint8_t count = msg->heartRateCount > Ride::kThresholdCount ? Ride::kThresholdCount
                                                                          : msg->heartRateCount;
    if (count > 0) {
        uint8_t i = 0;
        for (; i < count; ++i) {
            mZones.th[i] = msg->heartRateTh[i];
        }
        for (; i < Ride::kThresholdCount; ++i) {
            const unsigned next = mZones.th[i - 1] + 20u;
            mZones.th[i] = static_cast<uint8_t>(next > 255u ? 255u : next);
        }
        mZones.count = Ride::kThresholdCount;
    }
    LOG_INFO("Weight %lu g; zones %u %u %u %u %u %u\n", static_cast<unsigned long>(mWeightG),
             mZones.th[0], mZones.th[1], mZones.th[2], mZones.th[3], mZones.th[4], mZones.th[5]);
}

void Service::loadSettings()
{
    char buf[Ride::RideSettings::kMaxJsonBytes];
    for (int backup = 0; backup < 2; ++backup) {
        const size_t len = Ride::SafeFile::read(mKernel.fs, Ride::kSettingsPath, backup != 0, buf, sizeof(buf));
        if (len > 0 && mSettings.fromJson(buf, len)) {
            return;
        }
    }
    mSettings = Ride::RideSettings();
}

void Service::saveSettings()
{
    char buf[Ride::RideSettings::kMaxJsonBytes];
    const size_t len = mSettings.toJson(buf, sizeof(buf));
    if (len == 0 || !Ride::SafeFile::write(mKernel.fs, Ride::kSettingsPath, buf, len)) {
        LOG_WARNING("Could not save the settings\n");
    }
}

void Service::setAutoLap(uint8_t minutes, uint8_t km)
{
    // Only one of the examples' choices, and one at a time (time wins); the next ride takes it up.
    mSettings.autoLapMin = Ride::kAutoLapMinutes[Ride::autoLapIndex(minutes)];
    uint8_t k = 0;
    for (uint8_t i = 1; i < Ride::kAutoLapKmCount && mSettings.autoLapMin == 0; ++i) {
        if (Ride::kAutoLapKm[i] == km) {
            k = km;
        }
    }
    mSettings.autoLapKm = k;
    saveSettings();
    sendSettings();
}

void Service::setAutoPause(bool on)
{
    // For the next ride: one under way keeps what it started with.
    mSettings.autoPause = on;
    saveSettings();
    sendSettings();
}

void Service::setPlan(const Ride::PlanConfig &plan)
{
    // For the next ride: one under way keeps the plan it started with.
    mSettings.plan = Ride::clamp(plan);
    saveSettings();
    sendSettings();
}

void Service::setMode(bool outdoor)
{
    if (sessionActive()) {
        return;   // the mode of a ride under way does not change
    }
    if (outdoor != mSettings.outdoor) {
        mSettings.outdoor = outdoor;
        saveSettings();
    }
    // Outdoors the GPS looks now (also when the main menu is back after a ride); indoors it is off.
    if (outdoor) {
        mGpsWanted = mGuiStarted;
    } else {
        releaseGps();
    }
    sendSettings();
    sendGps(mKernel.sys.getTimeMs());
}

// -- The strap ---------------------------------------------------------------------

void Service::requestAccessoryPrepare()
{
    // HybridX Race's: ask the kernel for the heart-rate strap. It does nothing
    // unless external HR is switched on in the watch's settings.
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
        msg->kinds = 0;
        mKernel.comm.sendMessage(msg);
        mKernel.comm.releaseMessage(msg);
    }
}

// -- HybridX Streak ------------------------------------------------------------------

void Service::writeActivityLink(const Ride::FitSession &fs)
{
    // The ride, in the HybridX activity link's format, for HybridX Streak to
    // count (hybridx-link/docs/ACTIVITY_LINK.md). Its start is the one the .fit
    // is named from. Nothing here may get in the way of the save: a failure is a
    // warning. As Race's and Run's.
    using namespace HybridXLink;

    const std::tm  local    = mTimeTracker.getLocalTime(mStartUtc);
    const uint32_t startUtc = static_cast<uint32_t>(mStartUtc);
    const int16_t  tzMin    = tzOffsetMinutes(startUtc, calendarSeconds(local.tm_year + 1900, local.tm_mon + 1, local.tm_mday,
                                                                       local.tm_hour, local.tm_min, local.tm_sec));
    const Entry e = makeEntry(startUtc, tzMin, static_cast<float>(fs.timerSec),
                              static_cast<float>(fs.distCm) / 100.0f, static_cast<float>(fs.hrAvg),
                              static_cast<float>(fs.hrMax), Sport::Ride, mLastLoad);
    if (!valid(e)) {
        LOG_WARNING("Not telling Streak about this ride: its start (%lu) is not valid\n",
                    static_cast<unsigned long>(e.startUtc));
        return;
    }

    // Two kMaxBytes buffers (the old file, the new one) on the heap, not the service stack.
    std::unique_ptr<char[]> buf(new (std::nothrow) char[2 * kMaxBytes]);
    if (!buf) {
        LOG_WARNING("No memory to tell Streak about this ride\n");
        return;
    }
    char* const oldText = buf.get();
    char* const newText = buf.get() + kMaxBytes;

    // The old file: the primary if it reads, else its backup, else none (append starts afresh).
    const char* path = slotPath(Slot::Ride);
    size_t oldLen    = Ride::SafeFile::read(mKernel.fs, path, false, oldText, kMaxBytes);
    ActivityFile probe;   // about 330 bytes of stack: only to see that the primary reads
    if (oldLen == 0 || !decode(oldText, oldLen, probe)) {
        oldLen = Ride::SafeFile::read(mKernel.fs, path, true, oldText, kMaxBytes);
    }

    const size_t len = append(oldLen > 0 ? oldText : nullptr, oldLen, kAppFolder, e, newText, kMaxBytes);
    if (len == 0 || !mKernel.fs.mkdir(kSharedDir) || !Ride::SafeFile::write(mKernel.fs, path, newText, len)) {
        LOG_WARNING("Could not save the activity summary for Streak\n");
    }
}

HybridXLink::EnergyFigures Service::readEnergy()
{
    // X Energy's energy_now.json (hybridx-link EnergyNow), its main copy then its backup: nothing
    // if X Energy is not on the watch, has stopped (the file is over 45 minutes old) or the clock
    // is unset. 192 bytes on the stack; at the start and the finish only.
    using namespace HybridXLink;
    const std::time_t now = std::time(nullptr);
    const std::tm t = mTimeTracker.getLocalTime(now);
    const int32_t today = static_cast<int32_t>(
        calendarSeconds(t.tm_year + 1900, t.tm_mon + 1, t.tm_mday, 0, 0, 0) / 86400);
    char buf[kEnergyNowMaxBytes];
    EnergyFigures f;
    for (int backup = 0; backup < 2 && !f.hasEnergy; ++backup) {
        const size_t len = Ride::SafeFile::read(mKernel.fs, kEnergyNowPath, backup != 0, buf, sizeof(buf));
        f = energyFiguresFromText(buf, len, now > 0 ? static_cast<uint32_t>(now) : 0u, today);
    }
    LOG_INFO("Energy: %u (readiness %u)\n", f.hasEnergy ? f.energy : 255u, f.hasReadiness ? f.readiness : 255u);
    return f;
}

void Service::sendStreakLine()
{
    // The Streak line (hybridx-link StreakNow): this week as HybridX Streak last saved it, plus
    // what the HybridX apps saved since, this one included, by Streak's own rules. Once, after a
    // save; the buffer is on the heap (the service stack is small). As Race's.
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
        const size_t len = Ride::SafeFile::read(mKernel.fs, kStreakNowPath, backup != 0, buf.get(), kMaxBytes);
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
                const size_t len = Ride::SafeFile::read(mKernel.fs, kSlotPaths[s], backup != 0, buf.get(), kMaxBytes);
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
        // At most 18 characters: the Saved screen's load label sits low on the disc, where "Form now
        // +100, steady" (21) would reach the bezel arcs (the audit's widest is "Form +1000, steady").
        formatStreakForm(line, msg->form, sizeof(msg->form), 18);
        LOG_INFO("Streak form: \"%s\"\n", msg->form);
    } else {
        LOG_INFO("Streak line: none (no streak_now.json)\n");
    }
    msg.send();
}

// -- To the screen ---------------------------------------------------------------

void Service::sendUpdate()
{
    const uint32_t nowMs = mKernel.sys.getTimeMs();
    Ride::SessionSnapshot s;
    s.state      = static_cast<uint8_t>(sModel.state());
    s.logOk      = mLogOk ? 1u : 0u;
    s.battery    = mBattery;
    s.laps       = sModel.lapCount();
    s.autoLapMin = static_cast<uint8_t>(sModel.config().autoLapMs / 60000u);
    s.hr         = currentHr(nowMs);
    s.zone       = mZones.zoneOf(s.hr);
    s.lapMs      = sModel.lapActiveMs(nowMs);
    s.activeMs   = sModel.activeMs(nowMs);
    s.elapsedMs  = sModel.elapsedMs(nowMs);
    s.outdoor    = mSettings.outdoor ? 1u : 0u;
    s.gps        = static_cast<uint8_t>(gpsState(nowMs));
    s.speedMmS   = sessionActive() ? mSpeedNowMmS : 0u;
    s.distCm     = sModel.distCm();
    s.ascentCm   = sModel.ascentCm();
    s.lapDistCm  = sModel.current().distCm;
    s.lapAvgSpeedMmS = sModel.current().avgSpeedMmS();
    s.autoPaused = mAutoPaused ? 1u : 0u;
    s.autoLapKm  = static_cast<uint8_t>(sModel.config().autoLapDistCm / 100000u);
    s.plan       = sRunner.view(sModel, nowMs);

    const Ride::SessionSummary sum = sModel.summary();
    s.avgSpeedMmS = sum.avgSpeedMmS;
    s.kcalX10 = sum.kcalX10;
    for (uint8_t z = 0; z < Ride::kZoneCount; ++z) {
        s.zoneMs[z] = sum.zoneMs[z];
    }

    const std::tm local = mTimeTracker.getExpectedLocalTime();
    s.hour   = static_cast<uint8_t>(local.tm_hour < 0 ? 0 : (local.tm_hour > 23 ? 23 : local.tm_hour));
    s.minute = static_cast<uint8_t>(local.tm_min < 0 ? 0 : (local.tm_min > 59 ? 59 : local.tm_min));
    SDK::send_msg<CustomMessage::SessionUpdate>(mKernel, s);
}

void Service::sendSettings()
{
    auto msg = SDK::make_msg<CustomMessage::SettingsUpdate>(mKernel);
    if (!msg) {
        return;
    }
    msg->autoLapMin = mSettings.autoLapMin;
    msg->outdoor    = mSettings.outdoor ? 1u : 0u;
    msg->imperial   = mImperial ? 1u : 0u;
    msg->autoLapKm  = mSettings.autoLapKm;
    msg->autoPause  = mSettings.autoPause ? 1u : 0u;
    msg->plan       = mSettings.plan;
    msg.send();
}

void Service::sendSaved(bool saved)
{
    Ride::SavedSession s;
    s.saved    = saved ? 1u : 0u;
    s.outdoor  = sModel.config().outdoor ? 1u : 0u;
    s.type     = static_cast<uint8_t>(sRunner.config().type);
    s.planDone = sRunner.done() ? 1u : 0u;
    s.summary  = sModel.summary();
    s.activeMs = sModel.activeMs(mKernel.sys.getTimeMs());
    SDK::send_msg<CustomMessage::SessionSaved>(mKernel, s);
}

void Service::sendLaps(uint8_t first)
{
    Ride::LapsPageData page;
    page.total = sModel.lapCount();
    page.first = first < page.total ? first : 0;
    for (uint8_t i = page.first; i < page.total && page.count < Ride::kLapsPerPage; ++i) {
        const Ride::LapStats &l = sModel.lapAt(i);
        Ride::LapRow &row = page.rows[page.count++];
        row.autoEnded  = l.autoEnded ? 1u : 0u;
        row.kind       = l.kind;
        row.round      = l.round;
        row.hrAvg      = l.hrAvg();
        row.hrMax      = l.hrMax;
        row.kcal       = Ride::detail::kcalOf(sModel.lapKcalX10(i));
        row.durationMs = l.activeMs;
        row.distCm     = l.distCm;
    }
    SDK::send_msg<CustomMessage::SessionLapsPage>(mKernel, page);
}

void Service::notifyNewActivity()
{
    auto *msg = mKernel.comm.allocateMessage<SDK::Message::CommandAppNewActivity>();
    if (msg) {
        mKernel.comm.sendMessage(msg);
        mKernel.comm.releaseMessage(msg);
    }
}

void Service::buzz(uint8_t effect)
{
    auto vibro = SDK::make_msg<SDK::Message::RequestVibroPlay>(mKernel);
    if (!vibro) {
        return;
    }
    vibro->notes[0].effect = effect;
    vibro->notesCount = 1;
    vibro.send();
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
