/**
 ******************************************************************************
 * @file    Model.cpp
 * @brief   GUI-side state of X Energy (see the header).
 ******************************************************************************
 */

#include "gui/model/Model.hpp"
#include "gui/model/ModelListener.hpp"

#define LOG_MODULE_PRX   "Model"
#define LOG_MODULE_LEVEL LOG_LEVEL_INFO
#include "SDK/UnaLogger/Logger.h"

#include "SDK/Kernel/KernelProviderGUI.hpp"
#include "SDK/Messages/MessageGuard.hpp"
#include "SDK/Port/LVGL/LvglPort.hpp"

Model::Model()
    : mKernel(SDK::KernelProviderGUI::GetInstance().getKernel())
{
    SDK::LVGL::Port::GetInstance().setAppLifeCycleCallback(this);
    SDK::LVGL::Port::GetInstance().setCustomMessageHandler(this);
}

void Model::handleKeyEvent(uint8_t key)
{
    if (isClick(key)) {
        resetIdleTimer();
    }
}

void Model::resetIdleTimer()
{
    mIdleTimer = kScreenTimeoutSteps;
}

void Model::exitApp()
{
    // The GUI closes; the service carries on recording (it never exits on GUI stop).
    LOG_INFO("Exiting\n");
    SDK::LVGL::Port::GetInstance().setAppLifeCycleCallback(nullptr);
    SDK::LVGL::Port::GetInstance().setCustomMessageHandler(nullptr);
    mKernel.sys.exit();
}

// -- Snapshots ------------------------------------------------------------------

void Model::setHome(const CustomMessage::HomeData& d)
{
    mHome = d;
    if (mListener) {
        mListener->onHome();
    }
}

void Model::setNight(const CustomMessage::NightData& d)
{
    mNight = d;
    if (mListener) {
        mListener->onNight();
    }
}

void Model::setToday(const CustomMessage::TodayData& d)
{
    mToday = d;
    if (mListener) {
        mListener->onToday();
    }
}

void Model::setTrends(const CustomMessage::TrendsData& d)
{
    mTrends = d;
    if (mListener) {
        mListener->onTrends();
    }
}

void Model::setRegularity(const CustomMessage::RegularityData& d)
{
    mReg = d;
    if (mListener) {
        mListener->onRegularity();
    }
}

void Model::setSettings(const CustomMessage::SettingsData& d)
{
    mSettings = d;
    if (mListener) {
        mListener->onSettings();
    }
}

// -- Commands ---------------------------------------------------------------------

void Model::checkIn(uint8_t feel, uint8_t tags)
{
    if (auto m = SDK::make_msg<CustomMessage::CheckIn>(mKernel)) {
        m->feel = feel;
        m->tags = tags;
        m.send();
    }
}

void Model::setSaver(bool on)
{
    if (auto m = SDK::make_msg<CustomMessage::SetSaver>(mKernel)) {
        m->on = on ? 1 : 0;
        m.send();
    }
}

void Model::setNeed(uint16_t minutes)
{
    if (auto m = SDK::make_msg<CustomMessage::SetNeed>(mKernel)) {
        m->minutes = minutes;
        m.send();
    }
}

void Model::refresh()
{
    SDK::send_msg<CustomMessage::Refresh>(mKernel);
}

// -- Lifecycle ----------------------------------------------------------------

void Model::onStart()
{
    mIsRunning = true;
    resetIdleTimer();
}

void Model::onFrame()
{
    if (mIsRunning && mIdleTimer > 0u) {
        if (--mIdleTimer == 0u && mListener) {
            mListener->onIdleTimeout();
        }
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
    if (mListener) {
        mListener->onSuspend();
    }
}

void Model::onStop()
{
    mIsRunning = false;
}

bool Model::isClick(uint8_t key)
{
    namespace Btn = SDK::GUI::Button;
    return key == Btn::L1 || key == Btn::L2 || key == Btn::R1 || key == Btn::R2;
}

// -- Messages from the service --------------------------------------------------

bool Model::customMessageHandler(SDK::MessageBase* message)
{
    if (ignoreService) {
        return true;
    }
    switch (message->getType()) {
        case CustomMessage::HOME:
            setHome(static_cast<CustomMessage::Home*>(message)->d);
            break;
        case CustomMessage::NIGHT:
            setNight(static_cast<CustomMessage::Night*>(message)->d);
            break;
        case CustomMessage::TODAY:
            setToday(static_cast<CustomMessage::Today*>(message)->d);
            break;
        case CustomMessage::TRENDS:
            setTrends(static_cast<CustomMessage::Trends*>(message)->d);
            break;
        case CustomMessage::REGULARITY:
            setRegularity(static_cast<CustomMessage::Regularity*>(message)->d);
            break;
        case CustomMessage::SETTINGS:
            setSettings(static_cast<CustomMessage::Settings*>(message)->d);
            break;
        default:
            break;
    }
    // The port responds to and releases every custom message itself.
    return true;
}
