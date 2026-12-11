/**
 ******************************************************************************
 * @file    NightDetailScreen.hpp
 * @brief   Last night in full, on two pages (L1 and L2): the sleep (awake in
 *          the night, wakings, efficiency, Energy at bed and on waking, sleep
 *          debt) and the heart (sleeping heart rate, its lowest 30 minutes
 *          against normal, minutes on the 40 bpm floor, temperature).
 ******************************************************************************
 */

#ifndef XENERGY_NIGHT_DETAIL_SCREEN_HPP
#define XENERGY_NIGHT_DETAIL_SCREEN_HPP

#include <memory>

#include "gui/screens/Screen.hpp"
#include "gui/widgets/Widgets.hpp"

class NightDetailScreen : public Screen
{
public:
    explicit NightDetailScreen(Model& model) : Screen(model) {}

    void onKey(uint8_t code) override;
    void onNight() override { update(); }
    void onIdleTimeout() override;

protected:
    void build() override;

private:
    static constexpr int kRows = 5;
    void update();

    Widgets::Row mRows[kRows];
    std::unique_ptr<Widgets::Title>   mTitle;
    std::unique_ptr<Widgets::Buttons> mButtons;
};

#endif // XENERGY_NIGHT_DETAIL_SCREEN_HPP
