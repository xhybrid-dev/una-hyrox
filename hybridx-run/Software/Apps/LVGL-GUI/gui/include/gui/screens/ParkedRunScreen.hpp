/**
 ******************************************************************************
 * @file    ParkedRunScreen.hpp
 * @brief   Resume later: a run was parked last time. Resume it (it comes back
 *          paused, on its menu) or discard it (a hold, as for any discard).
 *
 * The service replays the run's journal on Resume, a slice at a time, so the
 * screen says "Resuming" until the run reports itself paused. Nothing else can
 * start while a parked run waits (NOTES, "Resume later").
 ******************************************************************************
 */

#ifndef PARKED_RUN_SCREEN_HPP
#define PARKED_RUN_SCREEN_HPP

#include <memory>

#include "gui/screens/Screen.hpp"
#include "gui/widgets/Widgets.hpp"
#include "gui/widgets/WheelMenu.hpp"

class ParkedRunScreen : public Screen
{
public:
    explicit ParkedRunScreen(Model& model);

    void onShow() override;
    void onKey(uint8_t code) override;

    // ModelListener
    void onTrackState(const Track::State& state) override;
    void onParkResult(uint8_t code) override;

protected:
    void build() override;

private:
    enum Item : uint16_t { ID_RESUME = 0, ID_DISCARD, ID_COUNT };

    WheelMenu::Item mItems[ID_COUNT] {};
    bool      mResuming = false;
    lv_obj_t* mInfo     = nullptr;   ///< "42 min run, 3 h ago", then "Resuming"

    std::unique_ptr<WheelMenu>        mMenu;
    std::unique_ptr<Widgets::Title>   mTitle;
    std::unique_ptr<Widgets::Buttons> mButtons;
};

#endif // PARKED_RUN_SCREEN_HPP
