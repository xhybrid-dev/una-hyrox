/**
 ******************************************************************************
 * @file    Model.hpp
 * @brief   Hybrid Clock's GUI model: the last view and time the service sent, the GUI's own
 *          frame count and its report to the service.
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
#include "FaceView.hpp"

class ModelListener;

class Model : public SDK::Interface::IGuiLifeCycleCallback,
              public SDK::Interface::ICustomMessageHandler
{
public:
    /// A report goes to the service every this many frames (5 s at the watch's 10 a second).
    static constexpr uint32_t kReportEvery = 50;

    Model();

    void bind(ModelListener* listener) { modelListener = listener; }

    const HybridClock::FaceView&  view() const { return mView; }
    const HybridClock::ClockData& clock() const { return mClock; }
    bool                          haveView() const { return mHaveView; }

    /// LVGL calls this once per frame (a 1 ms timer fires on every lv_timer_handler call).
    static void frameTimerCb(lv_timer_t* timer);

protected:
    ModelListener*     modelListener;
    const SDK::Kernel& mKernel;

    HybridClock::FaceView  mView {};
    HybridClock::ClockData mClock {};
    bool                   mHaveView = false;
    bool                   mDemo     = false;   ///< the simulator's scenario: the service is ignored

    volatile bool mResumed   = false;
    volatile bool mSuspended = false;
    uint32_t      mFrames    = 0;
    uint16_t      mResumes   = 0;
    uint16_t      mSuspends  = 0;

    void tick();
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
