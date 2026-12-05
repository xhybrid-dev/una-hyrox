/**
 ******************************************************************************
 * @file    NightScreen.hpp
 * @brief   Last night: asleep and woke, time asleep against the need, and
 *          readiness with what pulled it down. "So far" until the night is
 *          settled. R1 opens the detail.
 ******************************************************************************
 */

#ifndef XENERGY_NIGHT_SCREEN_HPP
#define XENERGY_NIGHT_SCREEN_HPP

#include <memory>

#include "gui/screens/Screen.hpp"
#include "gui/widgets/Widgets.hpp"

class NightScreen : public Screen
{
public:
    explicit NightScreen(Model& model) : Screen(model) {}

    void onKey(uint8_t code) override;
    void onNight() override { update(); }
    void onIdleTimeout() override;

protected:
    void build() override;

private:
    void update();

    lv_obj_t* mDate      = nullptr;
    lv_obj_t* mAsleep    = nullptr;
    lv_obj_t* mWindow    = nullptr;
    lv_obj_t* mNeed      = nullptr;
    lv_obj_t* mReadiness = nullptr;
    lv_obj_t* mDriver    = nullptr;
    std::unique_ptr<Widgets::Title>   mTitle;
    std::unique_ptr<Widgets::Buttons> mButtons;
};

#endif // XENERGY_NIGHT_SCREEN_HPP
