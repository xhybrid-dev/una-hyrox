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
#include "MapZoom.hpp"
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
    enum class HoldConfirmMode { Finish, Discard };
    void setHoldConfirmMode(HoldConfirmMode mode);
    HoldConfirmMode getHoldConfirmMode() const;

    /// Button lock for the live run (R2 held 3 s toggles it, TrackScreen). It outlives
    /// the screen, so an alert screen in between does not unlock; the main menu clears it.
    void setButtonsLocked(bool locked) { mButtonsLocked = locked; }
    bool buttonsLocked() const { return mButtonsLocked; }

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

    // HybridX Trail: routes (copies of the service's, see Commands.hpp)
    uint8_t                         routeCount() const { return mRouteCount; }
    const Trail::RouteInfo&         routeAt(uint8_t i) const { return mRoutes[i < mRouteCount ? i : 0]; }
    int8_t                          selectedRoute() const { return mSelectedRoute; }
    /// This app's folder in Apps/ (where Routes/ is), as the service worked it out.
    const char*                     appFolder() const { return mAppFolder; }
    bool                            hasRoute() const { return mRoutePointCount >= 2; }
    const Trail::RouteInfo&         route() const { return mRouteInfo; }
    const Trail::GeoPoint*          routePoints() const { return mRoutePoints; }
    uint16_t                        routePointCount() const { return mRoutePointCount; }
    const Trail::Navigator::Status& nav() const { return mNav; }
    const Trail::ElevationProfile&  profile() const { return mProfile; }
    void                            selectRoute(int8_t index);   ///< -1: no route
    /// The route list entry being previewed (RoutePreviewScreen).
    void    setPreviewRoute(int8_t index) { mPreviewRoute = index; }
    int8_t  previewRoute() const { return mPreviewRoute; }
    /// The run map's zoom level (MapZoom.hpp), kept across screens.
    uint8_t mapZoom() const { return mMapZoom; }
    void    mapZoomIn() { mMapZoom = MapZoom::in(mMapZoom); }
    void    mapZoomOut() { mMapZoom = MapZoom::out(mMapZoom); }
    /// The data screen the runner was last on, for R2 to flip back to from the map
    /// (kNoFace: none yet).
    static constexpr uint16_t kNoFace = 0xFFFF;
    uint16_t lastDataFace() const { return mLastDataFace; }
    void     setLastDataFace(uint16_t id) { mLastDataFace = id; }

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
    bool                   mButtonsLocked         = false;
    bool                   mPendingIntervalsMode  = false;
    Track::IntervalsData   mPendingAlertIntervals {};  ///< Snapshot from last INTERVALS_PHASE_ALERT
    Track::State           mTrackState            {};
    const ActivitySummary* mActivitySummary = nullptr;
    Track::Data            mTrackData             {};

    // HybridX Trail. The route is copied here (16 KB, in the Model, which is
    // static): the service's array must not be read after the message goes.
    Trail::RouteInfo         mRoutes[Trail::Navigator::kMaxRoutes] {};
    uint8_t                  mRouteCount      = 0;
    int8_t                   mSelectedRoute   = -1;
    char                     mAppFolder[24]   = {};
    int8_t                   mPreviewRoute    = -1;
    uint8_t                  mMapZoom         = MapZoom::kDefault;
    uint16_t                 mLastDataFace    = kNoFace;
    Trail::RouteInfo         mRouteInfo       {};
    Trail::ElevationProfile  mProfile         {};
    Trail::GeoPoint          mRoutePoints[Trail::Navigator::kMaxPoints] {};
    uint16_t                 mRoutePointCount = 0;
    Trail::Navigator::Status mNav             {};
};

#endif // MODEL_HPP
