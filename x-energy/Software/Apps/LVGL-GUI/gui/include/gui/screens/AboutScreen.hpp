/**
 ******************************************************************************
 * @file    AboutScreen.hpp
 * @brief   About: the version, the days recorded, and what the app is not.
 ******************************************************************************
 */

#ifndef XENERGY_ABOUT_SCREEN_HPP
#define XENERGY_ABOUT_SCREEN_HPP

#include <memory>

#include "gui/screens/Screen.hpp"
#include "gui/widgets/Widgets.hpp"

class AboutScreen : public Screen
{
public:
    explicit AboutScreen(Model& model) : Screen(model) {}

    void onKey(uint8_t code) override;
    void onSettings() override { update(); }
    void onIdleTimeout() override;

protected:
    void build() override;

private:
    void update();

    lv_obj_t* mVersion = nullptr;
    lv_obj_t* mDays    = nullptr;
    std::unique_ptr<Widgets::Title>   mTitle;
    std::unique_ptr<Widgets::Buttons> mButtons;
};

#endif // XENERGY_ABOUT_SCREEN_HPP
