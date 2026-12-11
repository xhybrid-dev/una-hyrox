/**
 ******************************************************************************
 * @file    CheckInScreen.hpp
 * @brief   The optional check-in, in two steps: how do you feel (Very stressed
 *          to Calm, starting on OK), then anything to note (caffeine, alcohol,
 *          a late meal, unwell) and Save. What the wearer says, logged beside
 *          the numbers, never turned into a score.
 ******************************************************************************
 */

#ifndef XENERGY_CHECK_IN_SCREEN_HPP
#define XENERGY_CHECK_IN_SCREEN_HPP

#include <memory>

#include "gui/screens/Screen.hpp"
#include "gui/widgets/Widgets.hpp"

class CheckInScreen : public Screen
{
public:
    /// @param tags  false: the feel step; true: the tags step.
    CheckInScreen(Model& model, bool tags) : Screen(model), mTags(tags) {}

    void onShow() override;
    void onKey(uint8_t code) override;
    void onIdleTimeout() override;

protected:
    void build() override;

private:
    static constexpr uint8_t kFeels = 5;
    // The tags step: Save first, so a check-in with nothing to note is two presses.
    enum : uint8_t { kSave, kCaffeine, kAlcohol, kLateMeal, kUnwell, kTagItems };
    static uint8_t tagBit(uint8_t item);

    bool mTags;
    Widgets::Wheel::Item mItems[kTagItems] {};
    std::unique_ptr<Widgets::Title>   mTitle;
    std::unique_ptr<Widgets::Wheel>   mMenu;
    std::unique_ptr<Widgets::Buttons> mButtons;
};

#endif // XENERGY_CHECK_IN_SCREEN_HPP
