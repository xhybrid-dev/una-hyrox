/**
 ******************************************************************************
 * @file    Model.cpp
 * @brief   GUI-side state of the Run app and its link to the service process.
 ******************************************************************************
 */

#include "gui/model/Model.hpp"
#include "gui/model/ModelListener.hpp"

#include <cstring>

#define LOG_MODULE_PRX      "Model"
#define LOG_MODULE_LEVEL    LOG_LEVEL_INFO
#include "SDK/UnaLogger/Logger.h"

#include "SDK/Kernel/KernelProviderGUI.hpp"
#include "SDK/Messages/MessageGuard.hpp"
#include "SDK/Port/LVGL/LvglPort.hpp"

Model::Model()
    : modelListener(nullptr)
    , mKernel(SDK::KernelProviderGUI::GetInstance().getKernel())
{
    SDK::LVGL::Port::GetInstance().setAppLifeCycleCallback(this);
    SDK::LVGL::Port::GetInstance().setCustomMessageHandler(this);

    memcpy(mHrThresholds, CustomMessage::kHrThresholdsDefault, sizeof(mHrThresholds));
}

// Controls
void Model::handleKeyEvent(uint8_t key)
{
    LOG_DEBUG("key = %c\n", static_cast<char>(key));
    if (isClick(key)) {
        resetIdleTimer();
    }
}

void Model::resetIdleTimer()
{
    mIdleTimer = App::Config::kScreenTimeoutSteps;
}

void Model::exitApp()
{
    LOG_INFO("Manually exiting the application\n");
    SDK::LVGL::Port::GetInstance().setAppLifeCycleCallback(nullptr);
    SDK::LVGL::Port::GetInstance().setCustomMessageHandler(nullptr);
    mKernel.sys.exit();
}

// Date/Time
void Model::getDate(uint8_t& month, uint8_t& day, uint8_t& weekday) const
{
    month   = static_cast<uint8_t>(mTime.tm_mon);
    day     = static_cast<uint8_t>(mTime.tm_mday);
    weekday = static_cast<uint8_t>(mTime.tm_wday);
}

void Model::getTime(uint8_t& h, uint8_t& m, uint8_t& s) const
{
    h = static_cast<uint8_t>(mTime.tm_hour);
    m = static_cast<uint8_t>(mTime.tm_min);
    s = static_cast<uint8_t>(mTime.tm_sec);
}

// Power
uint8_t Model::getBatteryLevel() const
{
    return mBatteryLevel;
}

// Settings
bool Model::isUnitsImperial() const
{
    return mUnitsImperial;
}

bool Model::is12HourFormat() const
{
    return mTimeFormat12h;
}

const uint8_t* Model::getHrThresholds() const
{
    return mHrThresholds;
}

uint8_t Model::getHrThresholdsCount() const
{
    return mHrThresholdsCount;
}

const Settings& Model::getSettings() const
{
    return mSettings;
}

void Model::saveSettings(const Settings& sett)
{
    mSettings = sett;
    SDK::send_msg<CustomMessage::SettingsSave>(mKernel, mSettings);
}

void Model::saveVo2Profile(uint16_t birthYear, uint8_t birthMonth, uint8_t maxHr, uint8_t restHr, bool tuningLog)
{
    // Shown at once; the service's reply brings the resolved profile.
    mVo2Info.birthYear  = birthYear;
    mVo2Info.birthMonth = birthMonth;
    mVo2Info.setMaxHr   = maxHr;
    mVo2Info.setRestHr  = restHr;
    mVo2Info.tuningLog  = tuningLog;
    if (auto msg = SDK::make_msg<CustomMessage::Vo2ProfileSave>(mKernel)) {
        msg->birthYear  = birthYear;
        msg->birthMonth = birthMonth;
        msg->maxHr      = maxHr;
        msg->restHr     = restHr;
        msg->tuningLog  = tuningLog;
        msg.send();
    }
}

// GPS
bool Model::hasGpsFix() const
{
    return mGpsFix;
}

uint8_t Model::getAccessoryState() const
{
    return mAccessoryState;
}

// Track
void Model::setHoldConfirmMode(HoldConfirmMode mode)
{
    mHoldConfirmMode = mode;
}

Model::HoldConfirmMode Model::getHoldConfirmMode() const
{
    return mHoldConfirmMode;
}

void Model::setPendingIntervalsMode(bool mode)
{
    mPendingIntervalsMode = mode;
}

bool Model::isPendingIntervalsMode() const
{
    return mPendingIntervalsMode;
}

const Track::IntervalsData& Model::getPendingAlertIntervals() const
{
    return mPendingAlertIntervals;
}

// mTrackData.intervals is pre-populated from settings so that the destination
// screen has valid data before the first TRACK_DATA_UPDATE arrives from the
// Service (~1 s after start). Mirrors Service::startTrack().
void Model::trackStart(bool intervalsMode)
{
    mStreakShow     = false;   // a new activity: the last one's Streak line goes
    mPlanSaved      = CustomMessage::PlanSavedInfo{};   // X Training: and the plan's lines
    mStreakLine1[0] = '\0';
    mStreakLine2[0] = '\0';
    mStreakForm[0] = '\0';
    // An armed workout is followed unless Intervals were chosen; either way
    // it is used up by this run.
    // HybridX Run: a treadmill run follows no workout from UNA's library (NOTES, "Treadmill"); the
    // service reads the same setting. X Training: today's planned session does run on a treadmill
    // (NOTES "Treadmill sessions"; it was outdoors only, brief decision 9, until 16 November 2026).
    const bool    treadmill = mSettings.treadmill && !intervalsMode;
    const int16_t workout   = (intervalsMode || (treadmill && mArmedWorkout != kPlanSession)) ? kNoWorkout
                                                                                              : mArmedWorkout;
    mArmedWorkout = kNoWorkout;

    mTrackData.intervalsMode = intervalsMode;
    mTrackData.workoutMode   = workout != kNoWorkout;
    mTrackData.treadmill     = treadmill;
    mTreadEstimateM          = 0.0f;
    if (mTrackData.workoutMode) {
        mMenu.track.set(App::MenuNav::TrackView::ID_WORKOUT_GAUGE);
    } else if (intervalsMode) {
        mMenu.track.set(App::MenuNav::TrackView::ID_INTERVALS);
    }
    mStepCard    = false;
    mWorkoutFace = WorkoutFace{};
    mWorkoutStep = WorkoutStepInfo{};
    mWorkoutNext = WorkoutStepInfo{};

    if (intervalsMode) {
        const Settings::Intervals& cfg = mSettings.intervals;
        Track::IntervalsData& iv       = mTrackData.intervals;

        iv = Track::IntervalsData{};
        // totalRepeats is the literal repeat count chosen by the user; 0 == 'Open'.
        iv.totalRepeats = cfg.repeatsNum;

        if (cfg.warmUp) {
            iv.phase  = Track::IntervalsPhase::WARM_UP;
            iv.metric = Track::IntervalsMetric::TIME_OPEN;
        } else {
            iv.phase  = Track::IntervalsPhase::RUN;
            iv.repeat = 1;
            switch (cfg.runMetric) {
                case Settings::Intervals::TIME:
                    iv.metric        = Track::IntervalsMetric::TIME_REMAINING;
                    iv.phaseTimerSec = static_cast<time_t>(cfg.runTime);
                    break;
                case Settings::Intervals::DISTANCE:
                    iv.metric        = Track::IntervalsMetric::DISTANCE;
                    iv.distRemaining = cfg.runDistance;
                    break;
                default:
                    iv.metric = Track::IntervalsMetric::TIME_OPEN;
                    break;
            }
            // warmUp=false: the GUI goes straight to the alert screen before any
            // INTERVALS_PHASE_ALERT arrives, so give it the same data now.
            mPendingAlertIntervals = iv;
        }
    }

    SDK::send_msg<CustomMessage::TrackStart>(mKernel, intervalsMode, workout);
}

void Model::intervalsNextPhase()
{
    SDK::send_msg<CustomMessage::IntervalsNextPhase>(mKernel);
}

bool Model::isTrackActive() const
{
    return mTrackState != Track::State::INACTIVE;
}

void Model::trackPause()
{
    SDK::send_msg<CustomMessage::TrackPause>(mKernel);
}

void Model::trackResume()
{
    SDK::send_msg<CustomMessage::TrackResume>(mKernel);
}

bool Model::isTrackPaused() const
{
    return mTrackState == Track::State::PAUSED;
}

const Track::Data& Model::getTrackData() const
{
    return mTrackData;
}

void Model::saveLap()
{
    SDK::send_msg<CustomMessage::ManualLap>(mKernel);
}

void Model::saveTrack()
{
    SDK::send_msg<CustomMessage::TrackStop>(mKernel, false);
}

void Model::discardTrack()
{
    SDK::send_msg<CustomMessage::TrackStop>(mKernel, true);
}

void Model::sendTreadmillDistance(float metres)
{
    SDK::send_msg<CustomMessage::TreadmillDistance>(mKernel, metres);
}

bool Model::isTrackSummaryAvailable() const
{
    return mActivitySummary != nullptr && mActivitySummary->time != 0;
}

const ActivitySummary& Model::getTrackSummary() const
{
    return *mActivitySummary;
}

// Structured workouts
uint32_t Model::getTodayYmd() const
{
    if (mTime.tm_year + 1900 < 2020) {
        return 0;
    }
    return static_cast<uint32_t>(mTime.tm_year + 1900) * 10000u
         + static_cast<uint32_t>(mTime.tm_mon + 1) * 100u
         + static_cast<uint32_t>(mTime.tm_mday);
}

const SDK::Workout::Library* Model::getWorkoutLibrary() const
{
    return mWorkoutLibrary;
}

bool Model::takeTodayPrompt()
{
    if (mTodayPrompted || mWorkoutLibrary == nullptr || isTrackActive()
        || mTodayWorkout == CustomMessage::WorkoutList::kNoToday
        || mTodayWorkout >= mWorkoutLibrary->size()) {
        return false;
    }
    mTodayPrompted = true;
    return true;
}

uint16_t Model::getTodayWorkout() const
{
    return mTodayWorkout;
}

void Model::setChosenWorkout(uint16_t index)
{
    mChosenWorkout = index;
}

uint16_t Model::getChosenWorkout() const
{
    return mChosenWorkout;
}

void Model::armWorkout(int16_t index)
{
    mArmedWorkout = index;
}

int16_t Model::getArmedWorkout() const
{
    return mArmedWorkout;
}

void Model::requestWorkoutDetails(uint16_t index)
{
    mWorkoutDetails = nullptr;
    SDK::send_msg<CustomMessage::WorkoutDetailsRequest>(mKernel, index);
}

void Model::newPlan(uint8_t action, const CustomMessage::PlanSetupInfo& info)
{
    mPlanPreview = CustomMessage::PlanPreviewInfo{};
    SDK::send_msg<CustomMessage::NewPlan>(mKernel, action, info);
}

void Model::planAction(uint8_t what, uint8_t arg, uint32_t date)
{
    SDK::send_msg<CustomMessage::PlanAction>(mKernel, what, arg, date);
}

void Model::requestPlan(uint8_t what, uint32_t date)
{
    SDK::send_msg<CustomMessage::PlanRequest>(mKernel, what, date);
}

void Model::requestPlanDay(uint32_t date)
{
    mWorkoutDetails = nullptr;
    mChosenWorkout  = CustomMessage::WorkoutDetailsRequest::kPlanDay;   // the answer's index
    SDK::send_msg<CustomMessage::WorkoutDetailsRequest>(mKernel, CustomMessage::WorkoutDetailsRequest::kPlanDay, date);
}

const SDK::Workout::Program* Model::getWorkoutDetails() const
{
    return mWorkoutDetails;
}

void Model::endWorkout()
{
    // As trackStart() sets it: the Track screen should not wait for the
    // service's next update to drop the workout faces.
    mTrackData.workoutMode = false;
    SDK::send_msg<CustomMessage::WorkoutEnd>(mKernel);
}

const Model::WorkoutFace& Model::getWorkoutFace() const
{
    return mWorkoutFace;
}

const Model::WorkoutStepInfo& Model::getWorkoutStep(bool next) const
{
    return next ? mWorkoutNext : mWorkoutStep;
}

bool Model::takeStepCard()
{
    const bool card = mStepCard;
    mStepCard = false;
    return card;
}

// Private
void Model::decIdleTimer()
{
    if (mIdleTimer > 0) {
        if (--mIdleTimer == 0 && modelListener) {
            modelListener->onIdleTimeout();
        }
    }
}

bool Model::isClick(uint8_t key)
{
    return key == SDK::GUI::Button::L1 ||
           key == SDK::GUI::Button::L2 ||
           key == SDK::GUI::Button::R1 ||
           key == SDK::GUI::Button::R2;
}

// IGuiLifeCycleCallback
void Model::onStart()
{
    LOG_INFO("Started\n");
}

void Model::onFrame()
{
    if (mIsRunning) {
        decIdleTimer();
    }
}

void Model::onResume()
{
    mIsRunning = true;
    resetIdleTimer();
}

void Model::onSuspend()
{
    mIsRunning = false;
    if (modelListener) {
        modelListener->onSuspend();
    }
}

void Model::onStop()
{
    LOG_INFO("Force exit from the application\n");
}

// ICustomMessageHandler
bool Model::customMessageHandler(SDK::MessageBase* message)
{
    // State is always updated; with no screen bound the notifications go to a
    // listener that ignores them.
    static ModelListener sNullListener;
    ModelListener* modelListener = this->modelListener ? this->modelListener : &sNullListener;

    switch (message->getType()) {
        case CustomMessage::SETTINGS_UPDATE: {
            LOG_DEBUG("SETTINGS_UPDATE\n");
            auto* msg          = static_cast<CustomMessage::SettingsUpd*>(message);
            mSettings          = msg->settings;
            mUnitsImperial     = msg->unitsImperial;
            mTimeFormat12h     = msg->timeFormat12h;
            memcpy(mHrThresholds, msg->hrThresholds, sizeof(mHrThresholds));
            mHrThresholdsCount = msg->hrThresholdsCount;
            modelListener->onSettings(mSettings);
        } break;

        case CustomMessage::LOCAL_TIME: {
            auto* msg = static_cast<CustomMessage::Time*>(message);
            std::tm newTime = msg->localTime;

            const bool dateChanged = newTime.tm_year  != mTime.tm_year  ||
                                     newTime.tm_mon   != mTime.tm_mon   ||
                                     newTime.tm_mday  != mTime.tm_mday;
            const bool timeChanged = newTime.tm_hour  != mTime.tm_hour  ||
                                     newTime.tm_min   != mTime.tm_min   ||
                                     newTime.tm_sec   != mTime.tm_sec;
            mTime = newTime;

            if (dateChanged) {
                modelListener->onDate(static_cast<uint16_t>(mTime.tm_year + 1900),
                                      static_cast<uint8_t>(mTime.tm_mon + 1),
                                      static_cast<uint8_t>(mTime.tm_mday),
                                      static_cast<uint8_t>(mTime.tm_wday));
            }
            if (timeChanged) {
                modelListener->onTime(static_cast<uint8_t>(mTime.tm_hour),
                                      static_cast<uint8_t>(mTime.tm_min),
                                      static_cast<uint8_t>(mTime.tm_sec));
            }
        } break;

        case CustomMessage::BATTERY: {
            auto* msg = static_cast<CustomMessage::Battery*>(message);
            if (mBatteryLevel != msg->level) {
                mBatteryLevel = msg->level;
                modelListener->onBatteryLevel(mBatteryLevel);
            }
        } break;

        case CustomMessage::GPS_FIX: {
            auto* msg = static_cast<CustomMessage::GpsFix*>(message);
            if (mGpsFix != msg->state) {
                mGpsFix = msg->state;
                modelListener->onGpsFix(mGpsFix);
            }
        } break;

        case CustomMessage::TRACK_STATE_UPDATE: {
            auto* msg = static_cast<CustomMessage::TrackStateUpd*>(message);
            if (mTrackState != msg->state) {
                mTrackState = msg->state;
                modelListener->onTrackState(mTrackState);
            }
        } break;

        case CustomMessage::TRACK_DATA_UPDATE: {
            auto* msg  = static_cast<CustomMessage::TrackDataUpd*>(message);
            mTrackData = msg->data;
            modelListener->onTrackData(mTrackData);
        } break;

        case CustomMessage::LAP_END: {
            auto* msg = static_cast<CustomMessage::LapEnded*>(message);
            modelListener->onLapChanged(static_cast<uint8_t>(msg->lapNum));
        } break;

        case CustomMessage::INTERVALS_PHASE_ALERT: {
            auto* msg              = static_cast<CustomMessage::IntervalsPhaseAlert*>(message);
            mPendingAlertIntervals = msg->intervals;
            modelListener->onIntervalsPhaseAlert();
        } break;

        case CustomMessage::INTERVALS_WORKOUT_COMPLETED: {
            modelListener->onIntervalsWorkoutCompleted();
        } break;

        case CustomMessage::SUMMARY: {
            auto* msg = static_cast<CustomMessage::Summary*>(message);
            if (msg->summary) {
                mActivitySummary = msg->summary;
                modelListener->onActivitySummary(*mActivitySummary);
            }
        } break;

        case CustomMessage::VO2_UPDATE: {   // HybridX Run
            mVo2Info = static_cast<CustomMessage::Vo2Upd*>(message)->info;
            modelListener->onVo2Info(mVo2Info);
        } break;

        case CustomMessage::RUN_STATS_UPDATE: {   // HybridX Run
            mRunStats = static_cast<CustomMessage::RunStatsUpd*>(message)->stats;
            modelListener->onRunStats(mRunStats);
        } break;

        case CustomMessage::BESTS_UPDATE: {   // HybridX Run
            const auto* b = static_cast<CustomMessage::BestsUpd*>(message);
            std::memcpy(mBests.ms, b->ms, sizeof(mBests.ms));
            std::memcpy(mBests.utc, b->utc, sizeof(mBests.utc));
            std::memcpy(mBests.day, b->day, sizeof(mBests.day));
            std::memcpy(mBests.month, b->month, sizeof(mBests.month));
            mBests.newMask = b->newMask;
            modelListener->onBests();
        } break;

        case CustomMessage::TREADMILL_ASK: {   // HybridX Run
            mTreadEstimateM = static_cast<CustomMessage::TreadmillAsk*>(message)->estimateM;
            modelListener->onTreadmillAsk(mTreadEstimateM);
        } break;

        case CustomMessage::PLAN_TODAY: {   // X Training: today's planned session
            // The Today screen starts the session (it arms kPlanSession); the main menu's
            // Today item shows what it is (TP3).
            mPlanToday = static_cast<CustomMessage::PlanToday*>(message)->info;
            modelListener->onWorkoutList();
        } break;

        case CustomMessage::PLAN_DAY: {   // X Training (TP3)
            mPlanDay = static_cast<CustomMessage::PlanDay*>(message)->info;
            modelListener->onPlanDay();
        } break;

        case CustomMessage::PLAN_WEEK: {
            mPlanWeek = static_cast<CustomMessage::PlanWeek*>(message)->info;
            modelListener->onPlanWeek();
        } break;

        case CustomMessage::PLAN_OVERVIEW: {
            mPlanOverview = static_cast<CustomMessage::PlanOverview*>(message)->info;
            modelListener->onPlanOverview();
        } break;

        case CustomMessage::PLAN_PACES: {
            mPlanPaces = static_cast<CustomMessage::PlanPaces*>(message)->info;
            modelListener->onPlanPaces();
        } break;

        case CustomMessage::PLAN_SETUP: {
            const auto* m = static_cast<CustomMessage::PlanSetupUpd*>(message);
            mPhoneSetup   = m->phone;
            mCurrentSetup = m->current;
            mPhoneAsks    = m->phoneAsks;
            modelListener->onPlanSetup();
        } break;

        case CustomMessage::PLAN_FORM: {   // X Training (TP8): the Form page
            mPlanForm = static_cast<CustomMessage::PlanForm*>(message)->info;
            modelListener->onPlanForm();
        } break;

        case CustomMessage::PLAN_SAVED: {
            mPlanSaved = static_cast<CustomMessage::PlanSaved*>(message)->info;
            modelListener->onPlanSaved();
        } break;

        case CustomMessage::PLAN_PREVIEW: {
            mPlanPreview = static_cast<CustomMessage::PlanPreview*>(message)->info;
            modelListener->onPlanPreview();
        } break;

        case CustomMessage::WORKOUT_LIST: {
            LOG_DEBUG("WORKOUT_LIST\n");
            auto* msg       = static_cast<CustomMessage::WorkoutList*>(message);
            mWorkoutLibrary = msg->library;
            mTodayWorkout   = msg->today;
            modelListener->onWorkoutList();
        } break;

        case CustomMessage::WORKOUT_DETAILS: {
            LOG_DEBUG("WORKOUT_DETAILS\n");
            auto* msg = static_cast<CustomMessage::WorkoutDetails*>(message);
            // An answer to an earlier request, for a workout since left.
            if (msg->index != mChosenWorkout) {
                break;
            }
            mWorkoutDetails = msg->program;
            mWorkoutBelt    = msg->belt;
            modelListener->onWorkoutDetails();
        } break;

        case CustomMessage::WORKOUT_DATA: {
            auto* msg = static_cast<CustomMessage::WorkoutData*>(message);
            mWorkoutFace.remainingMs = msg->remainingMs;
            mWorkoutFace.remainingCm = msg->remainingCm;
            mWorkoutFace.stepTimeMs  = msg->stepTimeMs;
            mWorkoutFace.rep         = msg->rep;
            mWorkoutFace.reps        = msg->reps;
            mWorkoutFace.value       = msg->value;
            mWorkoutFace.arc         = msg->arc;
            mWorkoutFace.stepEnd     = msg->stepEnd;
            mWorkoutFace.target      = msg->target;
            mWorkoutFace.zone        = msg->zone;
            mWorkoutFace.intensity   = msg->intensity;
            mWorkoutFace.leadIn      = msg->leadIn;
            modelListener->onWorkoutData(mWorkoutFace);
        } break;

        case CustomMessage::WORKOUT_STEP: {
            LOG_DEBUG("WORKOUT_STEP\n");
            auto* msg = static_cast<CustomMessage::WorkoutStep*>(message);
            WorkoutStepInfo& step = msg->next ? mWorkoutNext : mWorkoutStep;
            memcpy(step.notes, msg->notes, sizeof(step.notes));
            step.notes[sizeof(step.notes) - 1] = '\0';
            memcpy(step.duration, msg->duration, sizeof(step.duration));
            step.duration[sizeof(step.duration) - 1] = '\0';
            memcpy(step.target, msg->target, sizeof(step.target));
            step.target[sizeof(step.target) - 1] = '\0';
            step.rep       = msg->rep;
            step.reps      = msg->reps;
            step.intensity = msg->intensity;
            step.none      = msg->none;
            memcpy(step.result, msg->result, sizeof(step.result));
            step.result[sizeof(step.result) - 1] = '\0';
            memcpy(step.aim, msg->aim, sizeof(step.aim));
            step.aim[sizeof(step.aim) - 1] = '\0';
            step.verdict     = msg->verdict;
            step.holdToStart = msg->holdToStart;
            if (!msg->next) {
                mStepCard = true;   // the card shows once the Track screen sees it
            }
            modelListener->onWorkoutStep(msg->next);
        } break;

        case CustomMessage::STREAK_LINE: {   // the Streak line after a save
            const auto* msg = static_cast<CustomMessage::StreakLineUpd*>(message);
            mStreakShow = msg->show;
            mSessionLoad = msg->load;
            std::memcpy(mStreakLine1, msg->line1, sizeof(mStreakLine1));
            std::memcpy(mStreakLine2, msg->line2, sizeof(mStreakLine2));
            mStreakLine1[sizeof(mStreakLine1) - 1] = '\0';
            mStreakLine2[sizeof(mStreakLine2) - 1] = '\0';
            std::memcpy(mStreakForm, msg->form, sizeof(mStreakForm));
            mStreakForm[sizeof(mStreakForm) - 1] = '\0';
            modelListener->onStreakLine();
        } break;

        case CustomMessage::ACCESSORY_STATUS: {
            auto* msg = static_cast<CustomMessage::AccessoryStatusUpd*>(message);
            if (mAccessoryState != msg->state) {
                mAccessoryState = msg->state;
                modelListener->onAccessoryStatus(msg->state, msg->name);
            }
        } break;

        default:
            break;
    }
    return true;
}

#if defined(SIMULATOR)
// The text-fit audit (AuditDriver): worst cases put in as if the service had sent them.
void Model::injectPlanToday(const CustomMessage::PlanTodayInfo& i)
{
    mPlanToday = i;
    if (modelListener) {
        modelListener->onWorkoutList();
    }
}

void Model::injectPlanDay(const CustomMessage::PlanTodayInfo& i)
{
    mPlanDay = i;
    if (modelListener) {
        modelListener->onPlanDay();
    }
}

void Model::injectPlanWeek(const CustomMessage::PlanWeekInfo& i)
{
    mPlanWeek = i;
    if (modelListener) {
        modelListener->onPlanWeek();
    }
}

void Model::injectPlanOverview(const CustomMessage::PlanOverviewInfo& i)
{
    mPlanOverview = i;
    if (modelListener) {
        modelListener->onPlanOverview();
    }
}

void Model::injectPlanPaces(const CustomMessage::PlanPacesInfo& i)
{
    mPlanPaces = i;
    if (modelListener) {
        modelListener->onPlanPaces();
    }
}

void Model::injectPlanPreview(const CustomMessage::PlanPreviewInfo& i)
{
    mPlanPreview = i;
    if (modelListener) {
        modelListener->onPlanPreview();
    }
}

void Model::injectPlanForm(const CustomMessage::PlanFormInfo& i)
{
    mPlanForm = i;
    if (modelListener) {
        modelListener->onPlanForm();
    }
}

void Model::injectPlanSaved(const CustomMessage::PlanSavedInfo& i)
{
    mPlanSaved = i;
    if (modelListener) {
        modelListener->onPlanSaved();
    }
}

void Model::injectWorkoutStep(const Model::WorkoutStepInfo& i)
{
    mWorkoutStep = i;
}
#endif
