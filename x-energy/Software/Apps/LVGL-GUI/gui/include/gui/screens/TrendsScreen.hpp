/**
 ******************************************************************************
 * @file    TrendsScreen.hpp
 * @brief   The last fortnight, four pages (L1 and L2): time asleep over seven
 *          nights against the need, the lowest 30 minutes' heart rate over
 *          fourteen against its normal, Energy on waking, and regularity with
 *          sleep debt.
 ******************************************************************************
 */

#ifndef XENERGY_TRENDS_SCREEN_HPP
#define XENERGY_TRENDS_SCREEN_HPP

#include <memory>

#include "gui/screens/Screen.hpp"
#include "gui/widgets/Widgets.hpp"

class TrendsScreen : public Screen
{
public:
    explicit TrendsScreen(Model& model) : Screen(model) {}

    void onKey(uint8_t code) override;
    void onTrends() override { update(); }
    void onRegularity() override { update(); }
    void onIdleTimeout() override;

protected:
    void build() override;

private:
    static constexpr uint8_t kPages = 4;
    static constexpr int     kRows  = 5;
    static constexpr uint8_t kWeek  = 7;
    void update();
    void sleepPage();
    void heartPage();
    void wakePage();
    void regularityPage();
    void showGraph(bool on);
    /// The trends' newest night is last night (settled this morning), by Today's date.
    bool isLastNight(const CustomMessage::TrendsData& t) const;

    std::unique_ptr<Widgets::Title>   mTitle;
    std::unique_ptr<Widgets::Bars>    mBars;
    lv_obj_t*    mDays[kWeek] = {};   ///< weekday letters under the sleep bars
    lv_obj_t*    mLine1 = nullptr;    ///< under the graph
    lv_obj_t*    mLine2 = nullptr;
    Widgets::Row mRows[kRows];
    std::unique_ptr<Widgets::Buttons> mButtons;
};

#endif // XENERGY_TRENDS_SCREEN_HPP
