/**
 ******************************************************************************
 * @file    SettingsScreen.hpp
 * @brief   Settings (the SDK's wheel): Battery saver, Sleep need, About. The
 *          same two settings are on the phone (app_config.json, one file).
 ******************************************************************************
 */

#ifndef XENERGY_SETTINGS_SCREEN_HPP
#define XENERGY_SETTINGS_SCREEN_HPP

#include <memory>

#include "gui/screens/Screen.hpp"
#include "gui/widgets/Widgets.hpp"

class SettingsScreen : public Screen
{
public:
    explicit SettingsScreen(Model& model) : Screen(model) {}

    void onShow() override;
    void onHide() override;
    void onKey(uint8_t code) override;
    void onSettings() override;
    void onIdleTimeout() override;

protected:
    void build() override;

private:
    enum : uint8_t { kSaver, kNeed, kAbout, kCount };
    void fill();

    Widgets::Wheel::Item mItems[kCount] {};
    char mNeedTip[16]  = {};
    char mAboutTip[24] = {};
    std::unique_ptr<Widgets::Title>   mTitle;
    std::unique_ptr<Widgets::Wheel>   mMenu;
    std::unique_ptr<Widgets::Buttons> mButtons;
};

#endif // XENERGY_SETTINGS_SCREEN_HPP
