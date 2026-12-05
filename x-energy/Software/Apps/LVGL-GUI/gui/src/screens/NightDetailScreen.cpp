/**
 ******************************************************************************
 * @file    NightDetailScreen.cpp
 * @brief   Last night in full (see the header).
 ******************************************************************************
 */

#include "gui/screens/NightDetailScreen.hpp"

#include <cstdio>

#include "Text.hpp"

#include "gui/screens/ScreenManager.hpp"

namespace
{
/// "54.2", or "-" when unknown.
void tenthsOr(uint16_t x10, char* out, size_t cap)
{
    if (x10 == 0) {
        std::snprintf(out, cap, "-");
    } else {
        XEnergy::Text::tenths(x10, out, cap);
    }
}
} // namespace

void NightDetailScreen::build()
{
    mTitle = std::make_unique<Widgets::Title>(mRoot, "");
    for (int i = 0; i < kRows; ++i) {
        mRows[i] = Widgets::row(mRoot, 56 + 26 * i);
    }
    mButtons = std::make_unique<Widgets::Buttons>(mRoot);
    mButtons->set(Widgets::Buttons::WHITE, Widgets::Buttons::WHITE, Widgets::Buttons::NONE,
                  Widgets::Buttons::WHITE);
    update();
}

void NightDetailScreen::update()
{
    using namespace XEnergy;
    const CustomMessage::NightData& n = mModel.night();
    char v[24], a[12];
    if (mModel.detailPage == 0) {
        mTitle->setText("Night: sleep");
        Text::duration(n.wasoMin, v, sizeof(v));
        mRows[0].set("Awake", v);
        std::snprintf(v, sizeof(v), "%u", static_cast<unsigned>(n.awakenings));
        mRows[1].set("Wakings", v);
        std::snprintf(v, sizeof(v), "%u%%", static_cast<unsigned>(n.efficiencyPct));
        mRows[2].set("Efficiency", v);
        if (n.energyBed != CustomMessage::kNoPoint && n.energyWake != CustomMessage::kNoPoint) {
            std::snprintf(v, sizeof(v), "%u to %u", static_cast<unsigned>(n.energyBed),
                          static_cast<unsigned>(n.energyWake));
        } else {
            std::snprintf(v, sizeof(v), "-");
        }
        mRows[3].set("Energy", v);
        Text::roughDuration(static_cast<uint32_t>(n.debt7 > 0 ? n.debt7 : 0), v, sizeof(v));
        mRows[4].set("7-day debt", v);
    } else {
        mTitle->setText("Night: heart");
        tenthsOr(n.sleepHrX10, v, sizeof(v));
        mRows[0].set("Asleep", v);
        tenthsOr(n.lowest30X10, v, sizeof(v));
        mRows[1].set("Lowest 30m", v);
        tenthsOr(n.normalX10, v, sizeof(v));
        mRows[2].set("Your normal", v);
        Text::duration(n.floorMin, v, sizeof(v));
        mRows[3].set("At 40 bpm", v);
        if (n.tempX10 != INT16_MIN) {
            Text::tenths(n.tempX10, a, sizeof(a));
            if (n.tempNormX10 != INT16_MIN) {
                int32_t diff = n.tempX10 - n.tempNormX10;
                diff = diff > 99 ? 99 : (diff < -99 ? -99 : diff);
                char s[12];
                Text::tenths(diff < 0 ? -diff : diff, s, sizeof(s));
                std::snprintf(v, sizeof(v), "%s%s", diff < 0 ? "-" : "+", s);
                mRows[4].set("Temp v normal", v);
            } else {
                mRows[4].set("Temperature", a);
            }
        } else {
            mRows[4].set("Temperature", "-");
        }
    }
}

void NightDetailScreen::onKey(uint8_t code)
{
    namespace Btn = SDK::GUI::Button;
    switch (code) {
        case Btn::L1:
        case Btn::L2:
            mModel.detailPage = static_cast<uint8_t>(mModel.detailPage == 0 ? 1 : 0);
            update();
            break;
        case Btn::R2:
            ScreenManager::instance().goTo(ScreenId::Night);
            break;
        default:
            break;
    }
}

void NightDetailScreen::onIdleTimeout()
{
    ScreenManager::instance().goTo(ScreenId::Home);
}
