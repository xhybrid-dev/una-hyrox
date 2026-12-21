/**
 ******************************************************************************
 * @file    FaceScreen.hpp
 * @brief   Hybrid Clock's one screen: the face (Libs/Core/Header/FaceView.hpp for what it shows).
 *
 * A face has one screen and no buttons (the kernel owns them), so everything shows at once:
 * the week on the rim, the time with the blade X for a colon, one headline and one line, a form
 * band and the VO2max. Everything it draws comes from the service's view and the model's time;
 * it reads no file itself.
 *
 * Every colour is on the watch's grid (gui/Palette.hpp) and every edge is hard: the panel has
 * four levels a channel, so nothing is blended (Docs/writing-a-clockface.md).
 ******************************************************************************
 */

#ifndef FACE_SCREEN_HPP
#define FACE_SCREEN_HPP

#include <cstdint>

#include "lvgl.h"

#include "FaceView.hpp"
#include "gui/model/Model.hpp"
#include "gui/model/ModelListener.hpp"

class FaceScreen : public ModelListener
{
public:
    explicit FaceScreen(Model& model);
    ~FaceScreen();

    FaceScreen(const FaceScreen&)            = delete;
    FaceScreen& operator=(const FaceScreen&) = delete;

    lv_obj_t* root() const { return mRoot; }

    void onChanged() override;
    void onWake() override;
    void onFrame() override;

private:
    void draw();
    void drawRim(const HybridClock::FaceView& v, bool night);
    void drawTime(const HybridClock::ClockData& c, const HybridClock::FaceView& v, bool night);
    void drawBottom(const HybridClock::FaceView& v, bool night);
    void drawEnergy(const HybridClock::FaceView& v, bool night);

    Model&    mModel;
    lv_obj_t* mRoot = nullptr;

    /// The wake flourish: the week's bars draw in, one day after another, for the first second after a raise lit
    /// the screen. -1 when it is not playing; otherwise the frames since it began.
    static constexpr int32_t kWakeFrames = 10;
    int32_t mWake = -1;

    // The rim.
    lv_obj_t* mTrack[HybridClock::kDays] = {};
    lv_obj_t* mBar[HybridClock::kDays]   = {};
    lv_obj_t* mMove[HybridClock::kDays]  = {};
    lv_obj_t* mToday = nullptr;

    // The middle.
    lv_obj_t* mDate  = nullptr;
    lv_obj_t* mHour  = nullptr;
    lv_obj_t* mMin   = nullptr;
    lv_obj_t* mColon = nullptr;
    lv_obj_t* mX     = nullptr;
    lv_obj_t* mAmPm  = nullptr;
    lv_obj_t* mHead  = nullptr;
    lv_obj_t* mLine  = nullptr;

    // The bottom.
    lv_obj_t* mBand[4]   = {};
    lv_obj_t* mMarker    = nullptr;
    lv_obj_t* mVo2       = nullptr;
    lv_obj_t* mTrend[HybridClock::kTrendMax] = {};
    // X Energy (F5)
    lv_obj_t* mGaugeTrack = nullptr;
    lv_obj_t* mGaugeFill  = nullptr;
    lv_obj_t* mMorning    = nullptr;   ///< the night: time asleep and the shortfall
    lv_obj_t* mReady      = nullptr;   ///< readiness, coloured by its level
};

#endif // FACE_SCREEN_HPP
