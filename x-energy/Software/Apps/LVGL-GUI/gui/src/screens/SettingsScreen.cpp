/**
 ******************************************************************************
 * @file    SettingsScreen.cpp
 * @brief   Settings (see the header).
 ******************************************************************************
 */

#include "gui/screens/SettingsScreen.hpp"

#include <cstdio>

#include "Text.hpp"

#include "gui/screens/ScreenManager.hpp"

using Style = Widgets::Wheel::Item::Style;

void SettingsScreen::fill()
{
    const CustomMessage::SettingsData& s = mModel.settings();
    // Two lines in SemiBold 20 when selected: the toggle shares the line (as Streak's).
    mItems[kSaver] = {Style::Toggle, "Battery\nsaver", "Battery saver", Theme::font(Theme::Font::SemiBold20)};
    mItems[kSaver].toggleState = s.saver != 0;
    XEnergy::Text::duration(s.needMin, mNeedTip, sizeof(mNeedTip));
    mItems[kNeed] = {Style::Tip, "Sleep need"};
    mItems[kNeed].tip = mNeedTip;
    mItems[kNeed].tipColor = Palette::kTextSoft;
    std::snprintf(mAboutTip, sizeof(mAboutTip), "Version %s", s.version[0] ? s.version : "-");
    mItems[kAbout] = {Style::Tip, "About"};
    mItems[kAbout].tip = mAboutTip;
    mItems[kAbout].tipColor = Palette::kTextSoft;
}

void SettingsScreen::build()
{
    fill();
    mTitle = std::make_unique<Widgets::Title>(mRoot, "Settings");
    mMenu = std::make_unique<Widgets::Wheel>(mRoot, mItems, kCount);
    mButtons = std::make_unique<Widgets::Buttons>(mRoot);
    mButtons->set(Widgets::Buttons::WHITE, Widgets::Buttons::WHITE, Widgets::Buttons::AMBER,
                  Widgets::Buttons::WHITE);
}

void SettingsScreen::onShow()
{
    mMenu->select(mModel.settingsAt < kCount ? mModel.settingsAt : 0);
    mModel.resetIdleTimer();
}

void SettingsScreen::onHide()
{
    mModel.settingsAt = mMenu->selected();
}

void SettingsScreen::onSettings()
{
    fill();
    mMenu->refresh();
}

void SettingsScreen::onKey(uint8_t code)
{
    namespace Btn = SDK::GUI::Button;
    switch (code) {
        case Btn::L1: mMenu->prev(); break;
        case Btn::L2: mMenu->next(); break;
        case Btn::R1:
            switch (mMenu->selected()) {
                case kSaver: {
                    const bool on = !mItems[kSaver].toggleState;
                    mModel.setSaver(on);
                    mItems[kSaver].toggleState = on;   // shown now; the service confirms
                    mMenu->refresh();
                    break;
                }
                case kNeed:
                    mModel.needDraft = mModel.settings().needMin;
                    ScreenManager::instance().goTo(ScreenId::Need);
                    break;
                default:
                    ScreenManager::instance().goTo(ScreenId::About);
                    break;
            }
            break;
        case Btn::R2:
            ScreenManager::instance().goTo(ScreenId::Menu);
            break;
        default:
            break;
    }
}

void SettingsScreen::onIdleTimeout()
{
    ScreenManager::instance().goTo(ScreenId::Home);
}
