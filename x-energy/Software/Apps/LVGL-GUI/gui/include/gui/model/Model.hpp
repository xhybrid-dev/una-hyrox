/**
 ******************************************************************************
 * @file    Model.hpp
 * @brief   GUI-side state of X Energy and its link to the service.
 *
 * HybridX Streak's Model's shape (itself from RunLVGL): registered with the
 * SDK's LVGL port for lifecycle and custom messages; screens are plain
 * ModelListeners. It keeps the latest of each snapshot the service sends and
 * carries the wearer's check-ins and settings back. The service owns the
 * rules; the GUI only shows them.
 ******************************************************************************
 */

#ifndef XENERGY_GUI_MODEL_HPP
#define XENERGY_GUI_MODEL_HPP

#include <cstdint>

#include "SDK/GUI/Button.hpp"
#include "SDK/GUI/Config.hpp"
#include "SDK/Interfaces/ICustomMessageHandler.hpp"
#include "SDK/Interfaces/IGuiLifeCycleCallback.hpp"
#include "SDK/Kernel/Kernel.hpp"
#include "SDK/Utils/Utils.hpp"

#include "Commands.hpp"
#include "gui/screens/ScreenManager.hpp"

class ModelListener;

class Model : public SDK::Interface::IGuiLifeCycleCallback,
              public SDK::Interface::ICustomMessageHandler
{
public:
    Model();

    static constexpr uint32_t kFrameRate          = SDK::GUI::Config::kFrameRate;
    static constexpr uint32_t kScreenTimeoutSteps = SDK::Utils::secToTicks(30, kFrameRate);

    void bind(ModelListener* listener) { mListener = listener; }

    void handleKeyEvent(uint8_t key);
    void resetIdleTimer();
    void exitApp();

    // -- What the service sent ----------------------------------------------------
    const CustomMessage::HomeData&       home() const { return mHome; }
    const CustomMessage::NightData&      night() const { return mNight; }
    const CustomMessage::TodayData&      today() const { return mToday; }
    const CustomMessage::TrendsData&     trends() const { return mTrends; }
    const CustomMessage::RegularityData& regularity() const { return mReg; }
    const CustomMessage::SettingsData&   settings() const { return mSettings; }

    /// Set a snapshot here (the audit's worst cases) and tell the bound screen.
    void setHome(const CustomMessage::HomeData& d);
    void setNight(const CustomMessage::NightData& d);
    void setToday(const CustomMessage::TodayData& d);
    void setTrends(const CustomMessage::TrendsData& d);
    void setRegularity(const CustomMessage::RegularityData& d);
    void setSettings(const CustomMessage::SettingsData& d);

    // -- Commands to the service ------------------------------------------------------
    void checkIn(uint8_t feel, uint8_t tags);
    void setSaver(bool on);
    void setNeed(uint16_t minutes);
    void refresh();

    // -- Navigation memory ----------------------------------------------------------------
    uint16_t menuAt      = 0;
    uint16_t settingsAt  = 0;
    uint8_t  trendsPage  = 0;
    uint8_t  detailPage  = 0;
    uint8_t  listPage    = 0;
    uint8_t  checkFeel   = 0;   ///< the check-in's answer so far (1 to 5), between its two steps
    uint8_t  checkTags   = 0;
    uint16_t needDraft   = 480; ///< the sleep need being edited

    /// The simulator's audit and captures set this to keep their own snapshots on show.
    bool ignoreService = false;

private:
    // IGuiLifeCycleCallback
    void onStart() override;
    void onFrame() override;
    void onResume() override;
    void onSuspend() override;
    void onStop() override;

    // ICustomMessageHandler
    bool customMessageHandler(SDK::MessageBase* message) override;

    static bool isClick(uint8_t key);

    ModelListener*     mListener = nullptr;
    const SDK::Kernel& mKernel;

    bool     mIsRunning = false;
    uint32_t mIdleTimer = 0;

    CustomMessage::HomeData       mHome {};
    CustomMessage::NightData      mNight {};
    CustomMessage::TodayData      mToday {};
    CustomMessage::TrendsData     mTrends {};
    CustomMessage::RegularityData mReg {};
    CustomMessage::SettingsData   mSettings {};
};

#endif // XENERGY_GUI_MODEL_HPP
