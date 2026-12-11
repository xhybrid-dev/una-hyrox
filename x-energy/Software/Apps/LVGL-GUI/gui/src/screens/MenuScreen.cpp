/**
 ******************************************************************************
 * @file    MenuScreen.cpp
 * @brief   The menu (see the header).
 ******************************************************************************
 */

#include "gui/screens/MenuScreen.hpp"

#include <cstdio>

#include "CheckIn.hpp"

#include "gui/screens/ScreenManager.hpp"

using Style = Widgets::Wheel::Item::Style;

void MenuScreen::build()
{
    mItems[kTrends] = {Style::Tip, "Trends"};
    mItems[kTrends].tip = "Sleep and heart";
    mItems[kTrends].tipColor = Palette::kTextSoft;
    mItems[kCheckIn] = {Style::Tip, "Check-in"};
    mItems[kCheckIn].tip = mCheckTip;
    mItems[kCheckIn].tipColor = Palette::kTextSoft;
    mItems[kSettings] = {Style::Tip, "Settings"};
    mItems[kSettings].tip = mSettingsTip;
    mItems[kSettings].tipColor = Palette::kTextSoft;
    tips();
    mTitle = std::make_unique<Widgets::Title>(mRoot, "Energy");
    mMenu = std::make_unique<Widgets::Wheel>(mRoot, mItems, kCount);
    mButtons = std::make_unique<Widgets::Buttons>(mRoot);
    mButtons->set(Widgets::Buttons::WHITE, Widgets::Buttons::WHITE, Widgets::Buttons::AMBER,
                  Widgets::Buttons::WHITE);
}

void MenuScreen::tips()
{
    const CustomMessage::TodayData& t = mModel.today();
    if (t.flags & CustomMessage::kTodayCheckIn) {
        std::snprintf(mCheckTip, sizeof(mCheckTip), "Felt: %s", XEnergy::feelWord(t.feel));
    } else {
        std::snprintf(mCheckTip, sizeof(mCheckTip), "How do you feel?");
    }
    std::snprintf(mSettingsTip, sizeof(mSettingsTip), "Battery saver %s", mModel.settings().saver ? "on" : "off");
    if (mMenu) {
        mMenu->refresh();
    }
}

void MenuScreen::onShow()
{
    mMenu->select(mModel.menuAt < kCount ? mModel.menuAt : 0);
    mModel.resetIdleTimer();
}

void MenuScreen::onHide()
{
    mModel.menuAt = mMenu->selected();
}

void MenuScreen::onKey(uint8_t code)
{
    namespace Btn = SDK::GUI::Button;
    switch (code) {
        case Btn::L1: mMenu->prev(); break;
        case Btn::L2: mMenu->next(); break;
        case Btn::R1:
            switch (mMenu->selected()) {
                case kTrends:
                    mModel.trendsPage = 0;
                    ScreenManager::instance().goTo(ScreenId::Trends);
                    break;
                case kCheckIn:
                    mModel.checkFeel = 3;
                    mModel.checkTags = 0;
                    ScreenManager::instance().goTo(ScreenId::CheckIn);
                    break;
                default:
                    mModel.settingsAt = 0;
                    ScreenManager::instance().goTo(ScreenId::Settings);
                    break;
            }
            break;
        case Btn::R2:
            ScreenManager::instance().goTo(ScreenId::Home);
            break;
        default:
            break;
    }
}

void MenuScreen::onIdleTimeout()
{
    ScreenManager::instance().goTo(ScreenId::Home);
}
