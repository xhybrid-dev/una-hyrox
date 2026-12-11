/**
 ******************************************************************************
 * @file    NeedScreen.cpp
 * @brief   The sleep need (see the header).
 ******************************************************************************
 */

#include "gui/screens/NeedScreen.hpp"

#include "Text.hpp"

#include "gui/screens/ScreenManager.hpp"

namespace
{
// AppConfigFields' limits (the service clamps again).
constexpr uint16_t kMin  = 360;
constexpr uint16_t kMax  = 600;
constexpr uint16_t kStep = 15;
} // namespace

void NeedScreen::build()
{
    mTitle = std::make_unique<Widgets::Title>(mRoot, "Sleep need");
    mValue = Widgets::text(mRoot, Theme::Font::SemiBold30, "", 30, 92, 180, LV_TEXT_ALIGN_CENTER, Palette::kSleep);
    mNote = Widgets::text(mRoot, Theme::Font::Regular16, "A night's sleep for you", 30, 140, 180,
                          LV_TEXT_ALIGN_CENTER, Palette::kTextSoft);
    mButtons = std::make_unique<Widgets::Buttons>(mRoot);
    mButtons->set(Widgets::Buttons::WHITE, Widgets::Buttons::WHITE, Widgets::Buttons::GREEN,
                  Widgets::Buttons::WHITE);
    if (mModel.needDraft < kMin || mModel.needDraft > kMax) {
        mModel.needDraft = 480;
    }
    update();
}

void NeedScreen::update()
{
    char v[16];
    XEnergy::Text::duration(mModel.needDraft, v, sizeof(v));
    lv_label_set_text(mValue, v);
}

void NeedScreen::onKey(uint8_t code)
{
    namespace Btn = SDK::GUI::Button;
    switch (code) {
        case Btn::L1:
            if (mModel.needDraft + kStep <= kMax) {
                mModel.needDraft = static_cast<uint16_t>(mModel.needDraft + kStep);
                update();
            }
            break;
        case Btn::L2:
            if (mModel.needDraft >= kMin + kStep) {
                mModel.needDraft = static_cast<uint16_t>(mModel.needDraft - kStep);
                update();
            }
            break;
        case Btn::R1:
            mModel.setNeed(mModel.needDraft);
            ScreenManager::instance().goTo(ScreenId::Settings);
            break;
        case Btn::R2:
            ScreenManager::instance().goTo(ScreenId::Settings);
            break;
        default:
            break;
    }
}

void NeedScreen::onIdleTimeout()
{
    ScreenManager::instance().goTo(ScreenId::Home);
}
