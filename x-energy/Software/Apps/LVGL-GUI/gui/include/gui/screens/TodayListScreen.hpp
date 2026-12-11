/**
 ******************************************************************************
 * @file    TodayListScreen.hpp
 * @brief   Today's naps, rest and raised heart rate at rest, each with its time
 *          and length, five to a page (L1 and L2), then the check-in.
 ******************************************************************************
 */

#ifndef XENERGY_TODAY_LIST_SCREEN_HPP
#define XENERGY_TODAY_LIST_SCREEN_HPP

#include <memory>

#include "gui/screens/Screen.hpp"
#include "gui/widgets/Widgets.hpp"

class TodayListScreen : public Screen
{
public:
    explicit TodayListScreen(Model& model) : Screen(model) {}

    void onKey(uint8_t code) override;
    void onToday() override { update(); }
    void onIdleTimeout() override;

protected:
    void build() override;

private:
    static constexpr int kRows = 5;
    void update();
    uint8_t lines() const;   ///< spells plus the check-in
    uint8_t pages() const;

    Widgets::Row mRows[kRows];
    lv_obj_t*    mEmpty = nullptr;
    std::unique_ptr<Widgets::Title>   mTitle;
    std::unique_ptr<Widgets::Buttons> mButtons;
};

#endif // XENERGY_TODAY_LIST_SCREEN_HPP
