/**
 ******************************************************************************
 * @file    TodayScreen.hpp
 * @brief   Today so far: Energy's low and high, resting heart rate against
 *          normal, and the minutes of naps, rest and raised heart rate at rest.
 *          R1 opens the list of them, with the day's check-in.
 ******************************************************************************
 */

#ifndef XENERGY_TODAY_SCREEN_HPP
#define XENERGY_TODAY_SCREEN_HPP

#include <memory>

#include "gui/screens/Screen.hpp"
#include "gui/widgets/Widgets.hpp"

class TodayScreen : public Screen
{
public:
    explicit TodayScreen(Model& model) : Screen(model) {}

    void onKey(uint8_t code) override;
    void onToday() override { update(); }
    void onIdleTimeout() override;

protected:
    void build() override;

private:
    void update();

    lv_obj_t* mRangeName = nullptr;
    lv_obj_t* mRange     = nullptr;
    lv_obj_t* mResting   = nullptr;
    lv_obj_t* mValue[3]  = {};
    lv_obj_t* mName[3]   = {};
    lv_obj_t* mBottom    = nullptr;
    std::unique_ptr<Widgets::Title>   mTitle;
    std::unique_ptr<Widgets::Buttons> mButtons;
};

#endif // XENERGY_TODAY_SCREEN_HPP
