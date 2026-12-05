/**
 ******************************************************************************
 * @file    MenuScreen.hpp
 * @brief   The menu (the SDK's wheel): Trends, Check-in, Settings.
 ******************************************************************************
 */

#ifndef XENERGY_MENU_SCREEN_HPP
#define XENERGY_MENU_SCREEN_HPP

#include <memory>

#include "gui/screens/Screen.hpp"
#include "gui/widgets/Widgets.hpp"

class MenuScreen : public Screen
{
public:
    explicit MenuScreen(Model& model) : Screen(model) {}

    void onShow() override;
    void onHide() override;
    void onKey(uint8_t code) override;
    void onToday() override { tips(); }
    void onSettings() override { tips(); }
    void onIdleTimeout() override;

protected:
    void build() override;

private:
    enum : uint16_t { kTrends, kCheckIn, kSettings, kCount };
    void tips();

    Widgets::Wheel::Item mItems[kCount];
    char mCheckTip[24]    = {};
    char mSettingsTip[24] = {};
    std::unique_ptr<Widgets::Title>   mTitle;
    std::unique_ptr<Widgets::Wheel>   mMenu;
    std::unique_ptr<Widgets::Buttons> mButtons;
};

#endif // XENERGY_MENU_SCREEN_HPP
