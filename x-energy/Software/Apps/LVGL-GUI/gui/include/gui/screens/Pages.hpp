/**
 ******************************************************************************
 * @file    Pages.hpp
 * @brief   The three pages L1 and L2 turn between: Energy, Last night, Today.
 ******************************************************************************
 */

#ifndef XENERGY_PAGES_HPP
#define XENERGY_PAGES_HPP

#include "SDK/GUI/Button.hpp"

#include "gui/screens/ScreenManager.hpp"

namespace Pages
{

/// L2 goes on (Energy, Last night, Today, Energy), L1 back. True if the key turned the page.
inline bool turn(ScreenId here, uint8_t code)
{
    namespace Btn = SDK::GUI::Button;
    constexpr ScreenId kOrder[3] = {ScreenId::Home, ScreenId::Night, ScreenId::Today};
    int at = 0;
    for (int i = 0; i < 3; ++i) {
        if (kOrder[i] == here) {
            at = i;
        }
    }
    if (code == Btn::L2) {
        ScreenManager::instance().goTo(kOrder[(at + 1) % 3]);
        return true;
    }
    if (code == Btn::L1) {
        ScreenManager::instance().goTo(kOrder[(at + 2) % 3]);
        return true;
    }
    return false;
}

} // namespace Pages

#endif // XENERGY_PAGES_HPP
