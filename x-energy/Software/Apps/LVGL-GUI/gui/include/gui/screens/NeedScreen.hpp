/**
 ******************************************************************************
 * @file    NeedScreen.hpp
 * @brief   The sleep need: 6 to 10 hours in 15-minute steps (L1 up, L2 down),
 *          R1 saves, R2 leaves it as it was.
 ******************************************************************************
 */

#ifndef XENERGY_NEED_SCREEN_HPP
#define XENERGY_NEED_SCREEN_HPP

#include <memory>

#include "gui/screens/Screen.hpp"
#include "gui/widgets/Widgets.hpp"

class NeedScreen : public Screen
{
public:
    explicit NeedScreen(Model& model) : Screen(model) {}

    void onKey(uint8_t code) override;
    void onIdleTimeout() override;

protected:
    void build() override;

private:
    void update();

    lv_obj_t* mValue = nullptr;
    lv_obj_t* mNote  = nullptr;
    std::unique_ptr<Widgets::Title>   mTitle;
    std::unique_ptr<Widgets::Buttons> mButtons;
};

#endif // XENERGY_NEED_SCREEN_HPP
