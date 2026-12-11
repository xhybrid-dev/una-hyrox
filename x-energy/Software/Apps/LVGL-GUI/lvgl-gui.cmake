# Sources and include directories of X Energy's LVGL GUI process (HybridX Streak's
# layout). The generated font C files under assets/ are committed, so no converter
# is needed to build. The GUI links no library source: what it uses from Libs/Core
# (Text.hpp, CheckIn.hpp, ...) is header-only.
file(GLOB_RECURSE GUI_APP_SOURCES CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_LIST_DIR}/gui/src/*.cpp
    ${CMAKE_CURRENT_LIST_DIR}/assets/fonts/*.c
    ${CMAKE_CURRENT_LIST_DIR}/assets/images/*.c
)

set(GUI_APP_INCLUDE_DIRS
    ${CMAKE_CURRENT_LIST_DIR}/gui/include
)
