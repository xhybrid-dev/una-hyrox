/**
 ******************************************************************************
 * @file    TrackModeConfirmScreen.hpp
 * @brief   "Treadmill run" or "GPS run": shown after Start, before anything
 *          begins, so the Treadmill switch cannot be missed. R1 continues,
 *          R2 goes back.
 ******************************************************************************
 */

#ifndef TRACK_MODE_CONFIRM_SCREEN_HPP
#define TRACK_MODE_CONFIRM_SCREEN_HPP

#include <memory>

#include "gui/screens/Screen.hpp"
#include "gui/widgets/Widgets.hpp"

class TrackModeConfirmScreen : public Screen
{
public:
    explicit TrackModeConfirmScreen(Model& model);

    void onShow() override;
    void onKey(uint8_t code) override;
    void onIdleTimeout() override;

protected:
    void build() override;

private:
    std::unique_ptr<Widgets::Title>   mTitle;
    std::unique_ptr<Widgets::Buttons> mButtons;
};

#endif // TRACK_MODE_CONFIRM_SCREEN_HPP
