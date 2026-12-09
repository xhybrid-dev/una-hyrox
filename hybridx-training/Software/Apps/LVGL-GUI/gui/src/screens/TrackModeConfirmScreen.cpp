/**
 ******************************************************************************
 * @file    TrackModeConfirmScreen.cpp
 * @brief   Treadmill or GPS run? Confirmed before every start.
 ******************************************************************************
 */

#include "gui/screens/TrackModeConfirmScreen.hpp"
#include "gui/screens/ScreenManager.hpp"
#include "gui/theme/Theme.hpp"
#include "gui/Assets.hpp"
#include "gui/Strings.hpp"

TrackModeConfirmScreen::TrackModeConfirmScreen(Model& model)
    : Screen(model)
{
}

void TrackModeConfirmScreen::build()
{
    const bool treadmill = mModel.getSettings().treadmill;
    mButtons = std::make_unique<Widgets::Buttons>(mRoot);
    mButtons->set(Widgets::Buttons::NONE, Widgets::Buttons::NONE,
                  Widgets::Buttons::AMBER, Widgets::Buttons::WHITE);
    // Two short lines, inside the round face: the mode, then what it means.
    Theme::label(mRoot, Theme::Font::SemiBold25, treadmill ? "Treadmill run" : "GPS run", 20, 92, 200);
    Theme::label(mRoot, Theme::Font::Medium18, treadmill ? "Indoors, no GPS" : "Outdoors", 20, 128, 200);
    Theme::imageTinted(mRoot, &img_tickgreen_22x17, 186, 60, SDK::GUI::Color::YELLOW_DARK);
    mTitle = std::make_unique<Widgets::Title>(mRoot, Strings::kAppNameUc);
}

void TrackModeConfirmScreen::onShow()
{
    mModel.resetIdleTimer();
}

void TrackModeConfirmScreen::onKey(uint8_t code)
{
    namespace Btn = SDK::GUI::Button;
    if (code == Btn::R1) {
        // The routing the Start item used to do on its own.
        const bool planned = mModel.getArmedWorkout() != Model::kNoWorkout;
        if (mModel.getSettings().treadmill) {
            // Indoors there is no GPS to wait for. Only today's planned session is
            // followed on a treadmill; a free run starts at once.
            if (mModel.getArmedWorkout() == Model::kPlanSession) {
                ScreenManager::instance().goTo(ScreenId::TrackIntervalsCountdown);
            } else {
                mModel.trackStart(false);
                ScreenManager::instance().goTo(ScreenId::Track);
            }
        } else if (!mModel.hasGpsFix()) {
            ScreenManager::instance().goTo(ScreenId::TrackStartConfirm);   // "Start before signal acquired?"
        } else if (planned) {
            ScreenManager::instance().goTo(ScreenId::TrackIntervalsCountdown);
        } else {
            mModel.trackStart(false);
            ScreenManager::instance().goTo(ScreenId::Track);
        }
    } else if (code == Btn::R2) {
        ScreenManager::instance().goTo(ScreenId::Main);
    }
}

void TrackModeConfirmScreen::onIdleTimeout()
{
    ScreenManager::instance().goTo(ScreenId::Main);
}
