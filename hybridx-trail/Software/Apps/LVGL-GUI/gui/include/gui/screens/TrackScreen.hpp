/**
 ******************************************************************************
 * @file    TrackScreen.hpp
 * @brief   The live activity screen: the totals, lap and status faces, plus the
 *          intervals face when the workout is in intervals mode. L1/L2 page
 *          faces, R1 opens the action menu, R2 marks a lap (or advances the
 *          interval phase).
 *
 * Port of the Run app's TrackView/TrackPresenter and its TrackFace* containers.
 *
 * HybridX Trail adds two map faces (near and far) and a navigation face, and a
 * banner over every face for off course, wrong way, back on course, right way,
 * turns and route complete: a cap across the top of the face (T4), so the map
 * below it still shows the runner and the route.
 * Only the face on display exists: paging deletes it and builds the next.
 * RunLVGL built every face up front, but its four faces take some 24 KB of
 * LVGL's 40 KB pool (SDK lv_conf.h), which leaves no room for the map.
 ******************************************************************************
 */

#ifndef TRACK_SCREEN_HPP
#define TRACK_SCREEN_HPP

#include <memory>

#include "MapZoom.hpp"
#include "gui/screens/Screen.hpp"
#include "gui/widgets/ElevationChart.hpp"
#include "gui/widgets/RouteMap.hpp"
#include "gui/widgets/Widgets.hpp"

class TrackScreen : public Screen
{
public:
    explicit TrackScreen(Model& model);
    ~TrackScreen() override;

    // Screen
    void onShow() override;
    void onHide() override;
    void onKey(uint8_t code) override;

    // ModelListener
    void onTrackData(const Track::Data& data) override;
    void onBatteryLevel(uint8_t level) override;
    void onTime(uint8_t hour, uint8_t minute, uint8_t sec) override;
    void onLapChanged(uint8_t lapEnd) override;
    void onIntervalsPhaseAlert() override;
    void onIntervalsWorkoutCompleted() override;
    void onGpsFix(bool acquired) override;
    void onAccessoryStatus(uint8_t state, const char* name) override;
    // HybridX Trail
    void onNav(const Trail::Navigator::Status& s) override;
    void onNavAlert(Trail::OffCourse::Event e) override;
    void onTurnCue(int16_t angleDeg) override;

protected:
    void build() override;

private:
    using FaceId = App::MenuNav::TrackView::Id;

    /// What a face shows: both map faces are one kind at two zooms.
    enum class Kind : uint8_t { None, Intervals, Total, Lap, Status, Map, Nav, Profile };
    static Kind kindOf(uint16_t id);

    void dropFace();
    void buildFace(Kind kind);
    void fillFace();
    void buildFaceMap();
    void buildFaceNav();
    void buildFaceProfile();
    void updateProfile(const Trail::Navigator::Status& s);
    /// The banner's arrow before its detail line, pointing @p screenDeg
    /// clockwise from the top of the screen; with @p show false, the detail alone, centred.
    void setBannerArrow(bool show, float screenDeg);
    void buildBanner();
    /// Hide the map face's top lines while the cap is up; show them again after.
    void syncMapLabels();
    void updateMap(const Trail::Navigator::Status& s);
    void updateNav(const Trail::Navigator::Status& s);
    void showBanner(const char* title, const char* sub, uint32_t colour, uint32_t forMs);
    static void bannerTimerCb(lv_timer_t* t);
    uint8_t faceIndex(uint16_t id) const;
    void buildFaceIntervals();
    void buildFaceTotal();
    void buildFaceLap();
    void buildFaceStatus();
    void showFace(uint16_t id);
    uint16_t firstFace() const;
    void setTime(uint8_t h, uint8_t m);
    void updateHrIcon();
    /// Button lock: R2 held kLockHoldMs toggles it; while locked every other key is ignored.
    static constexpr uint32_t kLockHoldMs = 3000;
    static void lockTimerCb(lv_timer_t* t);
    void toggleLock();
    void syncLockHint();
    void setIntervalsPhase(const Track::IntervalsData& iv);

    // The face on display (240 x 240), behind the indicator, buttons and banner
    lv_obj_t* mFace = nullptr;
    Kind      mKind = Kind::None;

    // Intervals face
    std::unique_ptr<Widgets::Title>          mIntervalsTitle;
    std::unique_ptr<Widgets::IntervalsTimer> mIntervalsTimer;
    lv_obj_t* mIvRepeats   = nullptr;
    lv_obj_t* mIvRunIcon   = nullptr;
    lv_obj_t* mIvPaceIcon  = nullptr;
    lv_obj_t* mIvHeartIcon = nullptr;
    lv_obj_t* mIvPace      = nullptr;
    lv_obj_t* mIvHr        = nullptr;

    // Totals face
    std::unique_ptr<Widgets::Title> mRunTitle;
    lv_obj_t* mPaceUnit      = nullptr;
    lv_obj_t* mTotalHr       = nullptr;
    lv_obj_t* mTotalLap      = nullptr;
    lv_obj_t* mPaceValue     = nullptr;
    lv_obj_t* mDistanceValue = nullptr;
    lv_obj_t* mDistanceUnits = nullptr;
    lv_obj_t* mTimerValue    = nullptr;

    // Lap face
    lv_obj_t* mHrValue       = nullptr;
    lv_obj_t* mLapPaceValue  = nullptr;
    lv_obj_t* mLapDistValue  = nullptr;
    lv_obj_t* mLapTimerValue = nullptr;
    std::unique_ptr<Widgets::HeartRateZone> mHrZone;

    // Status face
    lv_obj_t* mDayTime  = nullptr;
    lv_obj_t* mMeridiem = nullptr;
    lv_obj_t* mPercent  = nullptr;
    std::unique_ptr<Widgets::Battery>         mBattery;
    std::unique_ptr<Widgets::SensorStatusRow> mSensorRow;

    std::unique_ptr<Widgets::Buttons>         mButtons;
    std::unique_ptr<Widgets::ScrollIndicator> mIndicator;

    // HybridX Trail: map faces
    std::unique_ptr<Widgets::RouteMap> mMap;
    lv_obj_t* mMapToGo  = nullptr;   ///< "8.25 km to go"
    lv_obj_t* mMapTurn  = nullptr;   ///< "Right 120 m": the next turn
    // Elevation face
    std::unique_ptr<Widgets::ElevationChart> mChart;
    lv_obj_t* mProfMax    = nullptr;
    lv_obj_t* mProfAscent = nullptr;
    lv_obj_t* mProfNext   = nullptr;
    lv_obj_t* mProfNow    = nullptr;
    // Navigation face
    lv_obj_t* mNavTop      = nullptr;   ///< "To go", or "Time" after the finish
    lv_obj_t* mNavToGo     = nullptr;
    lv_obj_t* mNavToGoUnit = nullptr;
    lv_obj_t* mNavDone   = nullptr;
    lv_obj_t* mNavTotal  = nullptr;
    lv_obj_t* mNavStatus = nullptr;
    lv_obj_t* mNavFoot   = nullptr;
    // The banner over every face: off course and wrong way (stay), the rest (timed)
    lv_obj_t*   mBanner      = nullptr;
    lv_obj_t*   mBannerText  = nullptr;
    lv_obj_t*   mBannerSub   = nullptr;
    lv_obj_t*   mBannerArrow = nullptr;   ///< the way back to the line, in the off-course band
    lv_point_precise_t mArrowPts[5] {};
    lv_timer_t* mBannerTimer = nullptr;
    lv_timer_t* mLockTimer   = nullptr;   ///< running while R2 is held
    bool        mSwallowR2   = false;     ///< the click after a lock hold is not a lap
    bool        mStandingBanner = false;   ///< off course or wrong way: shown until it clears
    // The faces this run has, in order (the map ones only with a route)
    uint16_t mFaces[App::MenuNav::TrackView::ID_COUNT] {};
    uint8_t  mFaceCount = 0;

    bool     mIntervalsMode = false;
    bool     mHasRoute      = false;
    uint16_t mFaceId        = FaceId::ID_TRACK1;
    bool     mIsImperial    = false;
    bool     mIs12Hour      = false;
    uint8_t  mHrThresholds[App::Config::kHrThresholdsCount] = {};
    uint8_t  mHrThresholdCount = 0;
    uint8_t  mAccessoryState   = 0;
    uint8_t  mHrSource         = 0;
};

#endif // TRACK_SCREEN_HPP
