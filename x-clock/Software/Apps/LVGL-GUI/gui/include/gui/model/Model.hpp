/**
 ******************************************************************************
 * @file    Model.hpp
 * @brief   Hybrid Clock's GUI model: the last view the service sent, the GUI's own clock, its own
 *          frame count and its report to the service.
 *
 * The time never depends on the service being alive (it has been dead for an hour or more after some
 * apps): the service pushes the local time once a minute, and this model advances it by the kernel's
 * tick (FaceClock), rolls the day over itself and re-draws when the minute turns. What the service last
 * said about the rest is aged to the model's own clock before it is drawn (ViewAge.hpp): night, today's
 * mark, and the day's facts. If the day has moved on from the view, it asks the service again, at most
 * every fifteen minutes.
 *
 * It counts frames (one LVGL timer firing per kernel tick), notes each resume and suspend
 * and reports to the service: at once for a resume or suspend, and every 50 frames otherwise.
 * The service takes a report that does not arrive to mean "another app is in front", which is
 * how it decides not to light the screen (Docs/service-lifecycle.md section 6).
 *
 * onResume() and onSuspend() may not be on the drawing thread (Docs/writing-a-clockface.md,
 * step 6), so they only raise a flag; the frame timer acts on it.
 *
 * In the simulator, HYBRIDCLOCK_DEMO=n draws Demo.hpp's scenario n and ignores the service.
 ******************************************************************************
 */

#ifndef MODEL_HPP
#define MODEL_HPP

#include <cstdint>

#include "lvgl.h"

#include "SDK/Interfaces/ICustomMessageHandler.hpp"
#include "SDK/Interfaces/IGuiLifeCycleCallback.hpp"
#include "SDK/Kernel/Kernel.hpp"

#include "Commands.hpp"
#include "FaceClock.hpp"
#include "FaceView.hpp"
#include "LocalClock.hpp"
#include "ViewAge.hpp"

class ModelListener;

class Model : public SDK::Interface::IGuiLifeCycleCallback,
              public SDK::Interface::ICustomMessageHandler
{
public:
    /// A report goes to the service every this many frames (5 s at the watch's 10 a second).
    static constexpr uint32_t kReportEvery = 50;

    Model();

    void bind(ModelListener* listener) { modelListener = listener; }

    /// What to draw now: the service's last view, aged to this model's own clock.
    const HybridClock::FaceView&  view() const { return mShown; }
    /// The local time now (to the minute), from the model's own clock.
    const HybridClock::ClockData& clock() const { return mNow; }
    bool                          haveView() const { return mHaveView; }

    /// LVGL calls this once per frame (a 1 ms timer fires on every lv_timer_handler call).
    static void frameTimerCb(lv_timer_t* timer);

protected:
    ModelListener*     modelListener;
    const SDK::Kernel& mKernel;

    static constexpr int32_t  kNoDay       = INT32_MIN;
    static constexpr uint32_t kStaleAskFrames = 9000;   ///< 15 minutes at 10 frames a second

    HybridClock::FaceView  mView {};       ///< as the service sent it
    HybridClock::FaceView  mShown {};      ///< ... aged to the model's own clock
    HybridClock::FaceClock mFaceClock;
    HybridClock::ClockData mNow {};
    int32_t                mViewDay = kNoDay;   ///< the local day the view arrived on
    uint32_t               mLastStaleAsk = 0;
    uint32_t               mLastBlankAsk = 0;   ///< frame of the last request made because there is still no time or view
    bool                   mHaveView = false;
    uint8_t                mIs12h      = 0;   ///< the kernel's settings, as the service last sent them
    uint8_t                mMonthFirst = 0;   ///< (24 hours and day first until it has)
    bool                   mServiceClock = false;   ///< a FACE_CLOCK has come (logged once)
    bool                   mDemo     = false;   ///< the simulator's scenario: the service is ignored

    volatile bool mResumed   = false;
    volatile bool mSuspended = false;
    uint32_t      mFrames    = 0;
    uint16_t      mResumes   = 0;
    uint16_t      mSuspends  = 0;

    void tick();
    /// Set the model's clock from the watch's own (time() and localtime_r(), as the SDK's faces read it), so the
    /// face shows the time without waiting for the service (NOTES "Loading faster"). Nothing if the clock is unset.
    void readOwnClock();
    /// Re-read the model's clock and age the view; true if what is drawn has changed.
    bool refresh();
    void sendLife(uint8_t kind);
    void sendReport();
    void changed();

    void onStart() override {}
    void onResume() override { mResumed = true; }
    void onSuspend() override { mSuspended = true; }
    void onStop() override {}
    bool customMessageHandler(SDK::MessageBase* msg) override;
};

#endif // MODEL_HPP
