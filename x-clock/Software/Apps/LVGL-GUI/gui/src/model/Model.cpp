/**
 ******************************************************************************
 * @file    Model.cpp
 * @brief   Hybrid Clock's GUI model (see the header).
 ******************************************************************************
 */

#include "gui/model/Model.hpp"
#include "gui/Audit.hpp"
#include "gui/model/ModelListener.hpp"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "Demo.hpp"

#include "SDK/Kernel/KernelProviderGUI.hpp"
#include "SDK/Messages/MessageGuard.hpp"
#include "SDK/Port/LVGL/LvglPort.hpp"

#define LOG_MODULE_PRX      "Model"
#define LOG_MODULE_LEVEL    LOG_LEVEL_INFO
#include "SDK/UnaLogger/Logger.h"

Model::Model()
    : modelListener(nullptr)
    , mKernel(SDK::KernelProviderGUI::GetInstance().getKernel())
{
    SDK::LVGL::Port::GetInstance().setAppLifeCycleCallback(this);
    SDK::LVGL::Port::GetInstance().setCustomMessageHandler(this);
#ifdef HYBRIDCLOCK_SIMULATOR
    // The text-fit audit: measure every row with the real fonts, print, and leave (docs/experiments/audit.sh).
    if (std::getenv("HYBRIDCLOCK_AUDIT") != nullptr) {
        const int status = runTextAudit();
        std::fflush(stdout);
        std::_Exit(status);   // not exit(): the service thread is running and a clean shutdown can wait on it
    }
    // Design and captures: HYBRIDCLOCK_DEMO=n draws a made-up face (Demo.hpp) and ignores the service.
    if (const char* demo = std::getenv("HYBRIDCLOCK_DEMO")) {
        if (std::strcmp(demo, "blank") == 0) {
            // The face before the service has said anything (also how the face selector's preview starts): no time, no view.
            mDemo = true;
            return;
        }
        const int n = std::atoi(demo);
        mView     = HybridClock::demoView(n);
        mNow      = HybridClock::demoClock(n);
        mViewDay  = mNow.day;
        mHaveView = true;
        mDemo     = true;
        mShown    = HybridClock::ageView(mView, mViewDay, mNow);
    }
#endif
    if (!mDemo) {
        readOwnClock();   // the time on the first frame, before the service has said anything
        refresh();
        LOG_INFO("own clock: %s %02u:%02u\n", mNow.valid ? "set" : "unset", static_cast<unsigned>(mNow.hour),
                 static_cast<unsigned>(mNow.minute));
    }
}

void Model::readOwnClock()
{
    const HybridClock::ClockData c = HybridClock::readLocalClock(mIs12h != 0, mMonthFirst != 0);
    if (c.valid) {
        mFaceClock.set(c, lv_tick_get());
    }
}

void Model::frameTimerCb(lv_timer_t* timer)
{
    static_cast<Model*>(lv_timer_get_user_data(timer))->tick();
}

void Model::changed()
{
    if (modelListener) {
        modelListener->onChanged();
    }
}

bool Model::refresh()
{
    if (mDemo) {
        return false;
    }
    HybridClock::ClockData now = mFaceClock.now(lv_tick_get());
    now.second = 0;   // the face shows minutes: only a turn of the minute (or the day) is a change
    bool changed = std::memcmp(&now, &mNow, sizeof(now)) != 0;
    mNow = now;
    if (mViewDay == kNoDay && mNow.valid) {
        mViewDay = mNow.day;   // the view came before the first time
        changed  = true;
    }
    if (changed && mHaveView) {
        mShown = HybridClock::ageView(mView, mViewDay == kNoDay ? mNow.day : mViewDay, mNow);
    }
    return changed;
}

void Model::tick()
{
    ++mFrames;
    if (refresh()) {
        this->changed();
    }
    // Nothing yet: the service may have started a moment after this GUI, or its first messages may have been dropped
    // while this GUI was not yet being drained. Ask now, every two seconds for the first minute, then once a minute (a
    // service that never came, as in the face selector's preview, costs a message and nothing else).
    if (!mDemo && (!mNow.valid || !mHaveView)) {
        const uint32_t every = mFrames < 600u ? 20u : 600u;
        if (mFrames == 1u || static_cast<uint32_t>(mFrames - mLastBlankAsk) >= every) {
            mLastBlankAsk = mFrames;
            SDK::send_msg<CustomMessage::GuiRefresh>(mKernel);
        }
    }
    // The service is silent (it can be dead for an hour or more after another app): if the day has moved on
    // from what it last told us, ask again now and then. A live service answers; a dead one costs nothing.
    if (!mDemo && mNow.valid && mHaveView && mViewDay != kNoDay && mNow.day != mViewDay &&
        static_cast<uint32_t>(mFrames - mLastStaleAsk) >= kStaleAskFrames) {
        mLastStaleAsk = mFrames;
        SDK::send_msg<CustomMessage::GuiRefresh>(mKernel);
    }
    if (mResumed) {
        mResumed = false;
        ++mResumes;
        // The watch's clock at once (the service's answer follows): the time is right on the first frame back.
        readOwnClock();
        if (refresh()) {
            this->changed();
        }
        sendLife(1);
        // Whatever the kernel drew over the face is still in the framebuffer, and the service's last
        // messages may have been dropped while this GUI was off screen: ask for everything again.
        SDK::send_msg<CustomMessage::GuiRefresh>(mKernel);
    }
    if (mSuspended) {
        mSuspended = false;
        ++mSuspends;
        sendLife(2);
    }
    if (modelListener) {
        modelListener->onFrame();
    }
    if (mFrames % kReportEvery == 0) {
        sendReport();
    }
}

void Model::sendLife(uint8_t kind)
{
    auto m = SDK::make_msg<CustomMessage::GuiLife>(mKernel);
    if (m) {
        m->kind   = kind;
        m->frames = mFrames;
        m.send();
    }
}

void Model::sendReport()
{
    auto m = SDK::make_msg<CustomMessage::GuiReport>(mKernel);
    if (m) {
        m->frames   = mFrames;
        m->resumes  = mResumes;
        m->suspends = mSuspends;
        m.send();
    }
}

bool Model::customMessageHandler(SDK::MessageBase* msg)
{
    if (mDemo) {
        return true;   // the simulator's scenario holds the screen
    }
    switch (msg->getType()) {
        case CustomMessage::FACE_VIEW:
            refresh();
            mView     = static_cast<CustomMessage::FaceView*>(msg)->d;
            mViewDay  = mNow.valid ? mNow.day : kNoDay;
            mHaveView = true;
            mShown    = HybridClock::ageView(mView, mViewDay == kNoDay ? mNow.day : mViewDay, mNow);
            break;
        case CustomMessage::FACE_CLOCK: {
            const HybridClock::ClockData& d = static_cast<CustomMessage::FaceClock*>(msg)->d;
            if (!mServiceClock) {
                mServiceClock = true;
                LOG_INFO("service clock: first\n");   // how long after "own clock" (docs/experiments/load_check.sh)
            }
            mIs12h      = d.is12h;
            mMonthFirst = d.monthFirst;
            mFaceClock.set(d, lv_tick_get());
            refresh();
            if (mHaveView) {
                mShown = HybridClock::ageView(mView, mViewDay == kNoDay ? mNow.day : mViewDay, mNow);
            }
        } break;
        case CustomMessage::FACE_WAKE:
            LOG_INFO("wake flourish\n");
            if (modelListener) {
                modelListener->onWake();
            }
            return true;
        default:
            return true;
    }
    changed();
    return true;
}
