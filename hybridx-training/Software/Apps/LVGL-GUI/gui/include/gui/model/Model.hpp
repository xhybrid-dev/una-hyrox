/**
 ******************************************************************************
 * @file    Model.hpp
 * @brief   GUI-side state of the Run app and its link to the service process.
 *
 * Ported from the TouchGFX Run app's Model. The service <-> GUI contract
 * (Commands.hpp) is unchanged; what differs is how the model plugs into the
 * toolkit: it registers with SDK::LVGL::Port for lifecycle and custom
 * messages, and screens are plain ModelListeners that own an LVGL screen.
 ******************************************************************************
 */

#ifndef MODEL_HPP
#define MODEL_HPP

#include <cstdint>
#include <ctime>

#include "SDK/Kernel/Kernel.hpp"
#include "SDK/Interfaces/IGuiLifeCycleCallback.hpp"
#include "SDK/Interfaces/ICustomMessageHandler.hpp"
#include "SDK/Utils/Utils.hpp"
#include "SDK/GUI/Config.hpp"
#include "SDK/GUI/Button.hpp"

#include "Commands.hpp"
#include "Settings.hpp"
#include "ActivitySummary.hpp"
#include "Track.hpp"
#include "AppMenu.hpp"

// ---------------------------------------------------------------------------
// App::Config -- application-level constants (timing, frame rate).
// ---------------------------------------------------------------------------
namespace App::Config
{
constexpr uint32_t kFrameRate = SDK::GUI::Config::kFrameRate;

constexpr uint32_t kMenuAnimationMs    = 400;                                    // wheel slide
constexpr uint32_t kScreenTimeoutSteps = SDK::Utils::secToTicks(30, kFrameRate);  // 30 s

// HR thresholds
constexpr uint8_t kHrThresholdsCount = CustomMessage::kHrThresholdsCount;
} // namespace App::Config

// ---------------------------------------------------------------------------
// App::Display -- minimum valid values for on-screen display.
// Below these thresholds the widget shows "---" instead of a number.
// ---------------------------------------------------------------------------
namespace App::Display
{
constexpr float kMinDist = 0.0f;   ///< km or mi  -- negative = no data
constexpr float kMinPace = 30.0f;  ///< sec/km or sec/mi -- below any human running pace
constexpr float kMinHR = 20.0f;    ///< bpm -- below physiological minimum
} // namespace App::Display


class ModelListener;

class Model : public SDK::Interface::IGuiLifeCycleCallback,
              public SDK::Interface::ICustomMessageHandler
{
public:
    Model();

    /// The screen that receives model events. Exactly one is bound at a time.
    void bind(ModelListener* listener) { modelListener = listener; }

    /// Remembered menu / face positions, so a screen reopens where it was left.
    App::MenuNav::Nav& menu() { return mMenu; }

    // Controls
    void handleKeyEvent(uint8_t key);
    void resetIdleTimer();
    void exitApp();

    // Date/Time
    void getDate(uint8_t& month, uint8_t& day, uint8_t& weekday) const;
    void getTime(uint8_t& h, uint8_t& m, uint8_t& s) const;
    /// Today's local date as YYYYMMDD, as workout dates are; 0 before the
    /// clock is known.
    uint32_t getTodayYmd() const;

    // Power
    uint8_t getBatteryLevel() const;

    // Settings
    bool isUnitsImperial() const;
    bool is12HourFormat() const;
    const uint8_t* getHrThresholds() const;
    uint8_t        getHrThresholdsCount() const;
    const Settings& getSettings() const;
    void saveSettings(const Settings& sett);

    // GPS
    bool hasGpsFix() const;

    // Latest external-HR link status (SDK::Accessory::State); the kernel only
    // sends on change, so screens read this on activate to show the current icon.
    uint8_t getAccessoryState() const;

    // Hold-to-confirm: which action the shared TrackHoldConfirmation screen performs.
    enum class HoldConfirmMode { Finish, Discard, EndWorkout };
    void setHoldConfirmMode(HoldConfirmMode mode);
    HoldConfirmMode getHoldConfirmMode() const;

    // Track
    void setPendingIntervalsMode(bool mode);
    bool isPendingIntervalsMode() const;
    const Track::IntervalsData& getPendingAlertIntervals() const;
    void trackStart(bool intervalsMode);
    /// The Streak line after a save (hybridx-link StreakNow); empty until one comes.
    bool        hasStreakLine() const { return mStreakShow; }
    const char* streakLine1() const { return mStreakLine1; }
    const char* streakLine2() const { return mStreakLine2; }
    const char* streakForm() const { return mStreakForm; }   ///< empty: no form to show
    /// The saved session's training load (0: none), sent with the Streak line.
    uint16_t    sessionLoad() const { return mSessionLoad; }
    void intervalsNextPhase();
    bool isTrackActive() const;
    void trackPause();
    void trackResume();
    bool isTrackPaused() const;
    const Track::Data& getTrackData() const;
    void saveLap();
    void saveTrack();
    void discardTrack();
    bool isTrackSummaryAvailable() const;
    const ActivitySummary& getTrackSummary() const;

    // HybridX Run: the VO2max figures (all zero until the service sends them).
    const CustomMessage::Vo2Info& getVo2Info() const { return mVo2Info; }
    /// HybridX Run: the run detail page's numbers (all zero until the service sends them).
    const RunVo2::RunStatsResult& getRunStats() const { return mRunStats; }
    /// HybridX Run: a treadmill run waits for the console's distance after Save. The estimate
    /// comes from the service (0 until it has); send the answer, 0 to keep the estimate.
    float treadmillEstimateM() const { return mTreadEstimateM; }
    /// HybridX Run: the personal bests (all zero until the service sends them).
    const CustomMessage::BestsUpd& getBests() const { return mBests; }
    void  sendTreadmillDistance(float metres);
    /// The athlete's numbers set on the watch (R5): sent to the service, which
    /// saves them and answers with a fresh Vo2Info.
    void saveVo2Profile(uint16_t birthYear, uint8_t birthMonth, uint8_t maxHr, uint8_t restHr, bool tuningLog);

    // Structured workouts
    static constexpr int16_t kNoWorkout = CustomMessage::TrackStart::kNoWorkout;
    /// X Training: armed when today's planned session is the one Start runs.
    static constexpr int16_t kPlanSession = CustomMessage::TrackStart::kPlanSession;
    /// X Training: today's session, as the service last sent it.
    const CustomMessage::PlanTodayInfo& getPlanToday() const { return mPlanToday; }
    /// The title's "CHANGED" / "NOT ALLOWED" answers one action: forget it once Today is left.
    void clearPlanNotice() { mPlanToday.notice = 0; }
    // X Training (TP3): the plan's screens. requestPlan() asks the service; the answer comes
    // as onPlanDay(), onPlanWeek(), onPlanOverview() or onPlanPaces().
    void requestPlan(uint8_t what, uint32_t date = 0);
    /// TP5: an offer answered, a day moved or skipped, the plan paused, resumed or ended
    /// (CustomMessage::PlanAction::What). The service answers with Today.
    void planAction(uint8_t what, uint8_t arg = 0, uint32_t date = 0);   ///< (TP8: arg is the feel for PlanAction::Feel)
    const CustomMessage::PlanTodayInfo&    getPlanDay() const { return mPlanDay; }
    const CustomMessage::PlanWeekInfo&     getPlanWeek() const { return mPlanWeek; }
    const CustomMessage::PlanOverviewInfo& getPlanOverview() const { return mPlanOverview; }
    const CustomMessage::PlanPacesInfo&    getPlanPaces() const { return mPlanPaces; }
    /// The day This week opened (0 for none).
    void     setChosenDay(uint32_t date) { mChosenDay = date; }
    uint32_t getChosenDay() const { return mChosenDay; }
    /// The missed day the day page asks to do today (the offer screen's question); 0 for none.
    void     setMoveDay(uint32_t date) { mMoveDay = date; }
    uint32_t getMoveDay() const { return mMoveDay; }
    // X Training (TP3): New plan. The draft is made on the watch, from the phone's set-up.
    const CustomMessage::PlanSetupInfo&   getPhoneSetup() const { return mPhoneSetup; }
    const CustomMessage::PlanSetupInfo&   getCurrentSetup() const { return mCurrentSetup; }
    bool                                   phoneAsks() const { return mPhoneAsks; }
    const CustomMessage::PlanPreviewInfo& getPlanPreview() const { return mPlanPreview; }
    /// After a save: how the planned session counts (outcome None if it was not one).
    const CustomMessage::PlanSavedInfo&   getPlanSaved() const { return mPlanSaved; }
    const CustomMessage::PlanFormInfo&    getPlanForm() const { return mPlanForm; }   ///< TP8: the Form page
    CustomMessage::PlanSetupInfo&          draft() { return mDraft; }
    bool  draftReady() const { return mDraftReady; }
    void  setDraftReady(bool ready) { mDraftReady = ready; }
    /// Send the draft (or @p info) to the service: Preview, Apply or KeepCurrent.
    void  newPlan(uint8_t action, const CustomMessage::PlanSetupInfo& info);
#if defined(SIMULATOR)
    // The text-fit audit (AuditDriver): worst cases put in as if the service had sent them.
    void injectPlanToday(const CustomMessage::PlanTodayInfo& i);
    void injectPlanDay(const CustomMessage::PlanTodayInfo& i);
    void injectPlanWeek(const CustomMessage::PlanWeekInfo& i);
    void injectPlanOverview(const CustomMessage::PlanOverviewInfo& i);
    void injectPlanPaces(const CustomMessage::PlanPacesInfo& i);
    void injectPlanPreview(const CustomMessage::PlanPreviewInfo& i);
    void injectPlanSaved(const CustomMessage::PlanSavedInfo& i);
    void injectPlanForm(const CustomMessage::PlanFormInfo& i);
    struct WorkoutStepInfo;   // below
    void injectWorkoutStep(const WorkoutStepInfo& i);
#endif
    /// Today's date as the service last said (0 if not set).
    uint32_t todayDate() const { return mPlanToday.date; }

    /// What the workout faces show, from the latest WORKOUT_DATA.
    struct WorkoutFace {
        uint32_t remainingMs = 0;
        uint32_t remainingCm = 0;
        uint32_t stepTimeMs  = 0;
        uint32_t rep         = 0;
        uint32_t reps        = 0;
        float    value       = 0.0f;  ///< m/s or bpm; 0 with no target
        float    arc         = 0.0f;  ///< 0-1 along the gauge
        uint8_t  stepEnd     = 0;     ///< SDK::Workout::StepEnd
        uint8_t  target      = 0;     ///< SDK::Workout::Target
        uint8_t  zone        = 0;     ///< SDK::Workout::Zone
        uint8_t  intensity   = 0;     ///< SDK::Workout::Intensity
        bool     leadIn      = false;
    };

    /// A step for the next-step card and faces, from WORKOUT_STEP.
    struct WorkoutStepInfo {
        char     notes[SDK::Workout::kStepNotesBytes] = {};
        char     duration[24] = {};
        char     target[32]   = {};
        uint32_t rep       = 0;
        uint32_t reps      = 0;
        uint8_t  intensity = 0;
        bool     none      = true;  ///< No step (next: nothing follows)
        // X Training (TP3), the current step only:
        char     result[24] = {};   ///< "Last rep 1:36", or empty
        char     aim[24]    = {};   ///< "aim 1:34-1:40", or empty
        uint8_t  verdict    = 0;    ///< XTraining::RepJudge::Verdict
        bool     holdToStart = false;   ///< R2 must be held to end this warm-up
    };

    /// The workout list from the service; null until it arrives. The service
    /// builds it when the GUI starts, and sends WORKOUT_LIST again after a
    /// run, with the same list, for today's workout.
    const SDK::Workout::Library* getWorkoutLibrary() const;
    /// True once, if today's scheduled workout should be offered at launch.
    bool takeTodayPrompt();
    uint16_t getTodayWorkout() const;

    /// The workout the list or the today prompt is showing.
    void     setChosenWorkout(uint16_t index);
    uint16_t getChosenWorkout() const;

    /// Where Details goes back to: the today prompt, or the workout's menu.
    void setDetailsFromToday(bool today) { mDetailsFromToday = today; }
    bool isDetailsFromToday() const { return mDetailsFromToday; }

    /// The workout the next run follows; kNoWorkout for none.
    void    armWorkout(int16_t index);
    int16_t getArmedWorkout() const;

    /// Ask for a workout in full; onWorkoutDetails() follows.
    void requestWorkoutDetails(uint16_t index);
    /// X Training: the plan's session on @p date (0: today) as a program, answered as
    /// onWorkoutDetails() with getWorkoutDetails() (null on a rest day).
    void requestPlanDay(uint32_t date);
    /// The workout asked for, or null if it could not be read. Valid until
    /// the next request or run.
    const SDK::Workout::Program* getWorkoutDetails() const;
    /// X Training: the details program's belt speeds, mm/s a step (0 = the cadence estimate), or null
    /// (a UNA workout). Used by the step list on a treadmill.
    const uint16_t* getWorkoutBelt() const { return mWorkoutBelt; }

    void endWorkout();
    const WorkoutFace&     getWorkoutFace() const;
    const WorkoutStepInfo& getWorkoutStep(bool next) const;
    /// True once after a step starts, for the next-step card.
    bool takeStepCard();
    /// A step card is waiting to be shown; unlike takeStepCard() it stays.
    bool hasStepCard() const { return mStepCard; }

private:
    bool mStreakShow      = false;   ///< the Streak line (STREAK_LINE)
    char mStreakLine1[24] = {};
    char mStreakLine2[20] = {};
    char mStreakForm[24]  = {};   ///< "Form now +12, fresh" (Streak NOTES "S10")
    uint16_t mSessionLoad = 0;   ///< the saved session's training load (STREAK_LINE)
    // Fields required for GUI <-> Service communication
    ModelListener*           modelListener;
    const SDK::Kernel&       mKernel;

    // IGuiLifeCycleCallback
    void onStart()   override;
    void onFrame()   override;
    void onResume()  override;
    void onSuspend() override;
    void onStop()    override;

    // ICustomMessageHandler
    bool customMessageHandler(SDK::MessageBase* message) override;

    void decIdleTimer();
    static bool isClick(uint8_t key);

    // State
    bool     mIsRunning  = false;
    uint32_t mIdleTimer  = 0;

    App::MenuNav::Nav mMenu {};
    std::tm           mTime {};

    // Settings (mirrored from Service)
    bool mUnitsImperial = false;
    bool mTimeFormat12h = false;
    uint8_t mHrThresholds[App::Config::kHrThresholdsCount] = {};
    uint8_t mHrThresholdsCount = App::Config::kHrThresholdsCount;
    Settings mSettings {};

    // Kernel state
    bool    mGpsFix         = false;
    uint8_t mBatteryLevel   = 0;
    uint8_t mAccessoryState = 0;   // SDK::Accessory::State (0 = UNAVAILABLE)

    // Track
    HoldConfirmMode        mHoldConfirmMode       = HoldConfirmMode::Discard;
    bool                   mPendingIntervalsMode  = false;
    Track::IntervalsData   mPendingAlertIntervals {};  ///< Snapshot from last INTERVALS_PHASE_ALERT
    Track::State           mTrackState            {};
    const ActivitySummary* mActivitySummary = nullptr;
    Track::Data            mTrackData             {};
    CustomMessage::Vo2Info mVo2Info              {};   ///< HybridX Run
    RunVo2::RunStatsResult mRunStats             {};   ///< HybridX Run: the run detail page
    float                  mTreadEstimateM       = 0.0f;   ///< HybridX Run: the treadmill run's estimate, metres
    CustomMessage::BestsUpd mBests               {};       ///< HybridX Run: personal bests

    // Structured workouts
    const SDK::Workout::Library* mWorkoutLibrary = nullptr;
    const SDK::Workout::Program* mWorkoutDetails = nullptr;
    const uint16_t*              mWorkoutBelt    = nullptr;
    uint16_t        mTodayWorkout   = CustomMessage::WorkoutList::kNoToday;
    bool            mTodayPrompted  = false;
    uint16_t        mChosenWorkout  = 0;
    int16_t         mArmedWorkout   = kNoWorkout;
    CustomMessage::PlanTodayInfo mPlanToday {};   ///< X Training
    CustomMessage::PlanTodayInfo     mPlanDay {};
    CustomMessage::PlanWeekInfo      mPlanWeek {};
    CustomMessage::PlanOverviewInfo  mPlanOverview {};
    CustomMessage::PlanPacesInfo     mPlanPaces {};
    uint32_t                         mChosenDay = 0;
    uint32_t                         mMoveDay = 0;
    CustomMessage::PlanSetupInfo     mPhoneSetup {};
    CustomMessage::PlanSetupInfo     mCurrentSetup {};
    CustomMessage::PlanSetupInfo     mDraft {};
    CustomMessage::PlanPreviewInfo   mPlanPreview {};
    CustomMessage::PlanSavedInfo     mPlanSaved {};
    CustomMessage::PlanFormInfo      mPlanForm {};
    bool                             mPhoneAsks  = false;
    bool                             mDraftReady = false;
    bool            mStepCard       = false;
    bool            mDetailsFromToday = false;
    WorkoutFace     mWorkoutFace    {};
    WorkoutStepInfo mWorkoutStep    {};
    WorkoutStepInfo mWorkoutNext    {};
};

#endif // MODEL_HPP
