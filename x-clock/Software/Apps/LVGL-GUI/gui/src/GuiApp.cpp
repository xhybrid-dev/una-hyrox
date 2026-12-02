/**
 ******************************************************************************
 * @file    GuiApp.cpp
 * @brief   Hybrid Clock's GUI entry point.
 ******************************************************************************
 */

#include <new>

#include "gui/Assets.hpp"
#include "gui/model/Model.hpp"
#include "gui/screens/FaceScreen.hpp"

#include "SDK/GUI/LVGL/Draw.hpp"

namespace
{
alignas(Model)      uint8_t sModelStorage[sizeof(Model)];
alignas(FaceScreen) uint8_t sScreenStorage[sizeof(FaceScreen)];
} // namespace

extern "C" const lv_font_t* una_lvgl_default_font(void)
{
    return &sg_medium_16;
}

extern "C" void una_lvgl_app_init(void)
{
    SDK::LVGL::Draw::init();
    Model*      model  = new (sModelStorage) Model();
    FaceScreen* screen = new (sScreenStorage) FaceScreen(*model);
    lv_screen_load(screen->root());
    // One firing per kernel tick (lv_timer_handler runs once a frame): the frame counter.
    lv_timer_create(&Model::frameTimerCb, 1, model);
}
