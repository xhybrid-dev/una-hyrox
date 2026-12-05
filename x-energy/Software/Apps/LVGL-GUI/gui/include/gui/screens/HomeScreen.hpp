/**
 ******************************************************************************
 * @file    HomeScreen.hpp
 * @brief   Energy now: the number on a ring, what you are doing, the last 24
 *          hours as a line, and in the morning this morning's readiness.
 *
 * L1 and L2 turn to Today and Last night; R1 opens the menu; R2 leaves the
 * app (the service carries on recording).
 ******************************************************************************
 */

#ifndef XENERGY_HOME_SCREEN_HPP
#define XENERGY_HOME_SCREEN_HPP

#include <memory>

#include "gui/screens/Screen.hpp"
#include "gui/widgets/Widgets.hpp"

class HomeScreen : public Screen
{
public:
    explicit HomeScreen(Model& model) : Screen(model) {}

    void onShow() override;
    void onKey(uint8_t code) override;
    void onHome() override { update(); }

protected:
    void build() override;

private:
    void update();

    lv_obj_t* mTrack  = nullptr;
    lv_obj_t* mArc    = nullptr;
    lv_obj_t* mState  = nullptr;
    lv_obj_t* mNumber = nullptr;
    lv_obj_t* mWord   = nullptr;
    lv_obj_t* mBottom = nullptr;
    std::unique_ptr<Widgets::Curve>   mCurve;
    std::unique_ptr<Widgets::Buttons> mButtons;
};

#endif // XENERGY_HOME_SCREEN_HPP
