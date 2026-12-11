/**
 ******************************************************************************
 * @file    HomeScreen.cpp
 * @brief   Energy now (see the header).
 ******************************************************************************
 */

#include "gui/screens/HomeScreen.hpp"

#include <cstdio>

#include "Minute.hpp"
#include "Morning.hpp"
#include "Text.hpp"

#include "gui/screens/Pages.hpp"
#include "gui/Audit.hpp"
#include "gui/screens/ScreenManager.hpp"

namespace
{
// The ring: a 270-degree gauge with its gap at the bottom, inside the button arcs (radius 110).
constexpr int32_t kRingR     = 102;
constexpr int32_t kRingW     = 6;
constexpr int32_t kRingStart = -135;   // TouchGFX angles: 0 at 12 o'clock, clockwise
constexpr int32_t kRingSweep = 270;
} // namespace

void HomeScreen::build()
{
    using Theme::Font;
    mTrack = Theme::arc(mRoot, 120, 120, kRingR, kRingW, kRingStart, kRingStart + kRingSweep, Palette::kDim);
    mArc = Theme::arc(mRoot, 120, 120, kRingR, kRingW, kRingStart, kRingStart + 1, Palette::kEnergised);
    mState = Widgets::text(mRoot, Font::Regular14, "", 40, 56, 160, LV_TEXT_ALIGN_CENTER, Palette::kTextSoft);
    mNumber = Widgets::text(mRoot, Font::SemiBold60, "", 50, 62, 140);
    mWord = Widgets::text(mRoot, Font::Medium18, "", 30, 124, 180);
    mCurve = std::make_unique<Widgets::Curve>(mRoot, 60, 150, 120, 26);
    mBottom = Widgets::text(mRoot, Font::Medium18, "", 44, 180, 152);
    // Inside the ring's inner edge (96), with a pixel to spare; the bottom line is in its gap.
    Audit::setClear(mState, kRingR - kRingW - 1);
    Audit::setClear(mNumber, kRingR - kRingW - 1);
    Audit::setClear(mWord, kRingR - kRingW - 1);
    mButtons = std::make_unique<Widgets::Buttons>(mRoot);
    mButtons->set(Widgets::Buttons::WHITE, Widgets::Buttons::WHITE, Widgets::Buttons::AMBER,
                  Widgets::Buttons::WHITE);
    update();
}

void HomeScreen::onShow()
{
    mModel.resetIdleTimer();
}

void HomeScreen::update()
{
    using namespace XEnergy;
    const CustomMessage::HomeData& h = mModel.home();
    char buf[40];
    const bool started = (h.flags & CustomMessage::kHomeStarted) != 0 && h.energy != CustomMessage::kNoPoint;
    if (!h.valid) {
        lv_label_set_text(mState, "");
        lv_label_set_text(mNumber, "--");
        lv_label_set_text(mWord, "Starting");
        lv_label_set_text(mBottom, "");
        Theme::setHidden(mArc, true);
        mCurve->set(nullptr, 0);
        return;
    }
    if (!(h.flags & CustomMessage::kHomeClockOk)) {
        lv_label_set_text(mState, "");
        lv_label_set_text(mNumber, "--");
        lv_label_set_text(mWord, "Set the time");
        lv_label_set_text(mBottom, "");
        Theme::setHidden(mArc, true);
        mCurve->set(nullptr, 0);
        return;
    }
    lv_label_set_text(mState, Text::stateWord(static_cast<Label>(h.label), (h.flags & CustomMessage::kHomeCharging) != 0));
    if (!started) {
        lv_label_set_text(mState, "Recording");
        lv_label_set_text(mNumber, "--");
        lv_label_set_text(mWord, "First minute soon");
        Theme::setColor(mWord, Palette::kTextSoft);
        Theme::setHidden(mArc, true);
        mCurve->set(nullptr, 0);
    } else {
        std::snprintf(buf, sizeof(buf), "%u", static_cast<unsigned>(h.energy > 100 ? 100 : h.energy));
        lv_label_set_text(mNumber, buf);
        lv_label_set_text(mWord, Text::energyWord(h.energy));
        Theme::setColor(mWord, Palette::energy(h.energy));
        const int32_t end = kRingStart + (kRingSweep * (h.energy > 100 ? 100 : h.energy)) / 100;
        Theme::setHidden(mArc, h.energy == 0);
        Theme::setArc(mArc, kRingStart, end > kRingStart ? end : kRingStart + 1);
        Theme::setArcColor(mArc, Palette::energy(h.energy));
        mCurve->set(h.curve, CustomMessage::kCurvePoints);
    }
    // The bottom: this morning's readiness, or how far the learning has got.
    if (h.flags & CustomMessage::kHomeMorning) {
        std::snprintf(buf, sizeof(buf), "Readiness %u", static_cast<unsigned>(h.readiness));
        lv_label_set_text(mBottom, buf);
        Theme::setColor(mBottom, Palette::readiness(h.readiness));
    } else if (h.learnNights < CustomMessage::kLearnNights) {
        Text::learningShort(h.learnNights, CustomMessage::kLearnNights, buf, sizeof(buf));
        lv_label_set_text(mBottom, buf);
        Theme::setColor(mBottom, Palette::kTextSoft);
    } else {
        lv_label_set_text(mBottom, "");
    }
}

void HomeScreen::onKey(uint8_t code)
{
    namespace Btn = SDK::GUI::Button;
    if (Pages::turn(ScreenId::Home, code)) {
        return;
    }
    switch (code) {
        case Btn::R1:
            ScreenManager::instance().goTo(ScreenId::Menu);
            break;
        case Btn::R2:
            mModel.exitApp();
            break;
        default:
            break;
    }
}
