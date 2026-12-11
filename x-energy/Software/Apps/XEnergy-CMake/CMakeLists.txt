# X Energy (x-energy/docs/NOTES.md, "SL2"): automatic sleep and nap tracking, rest, and an
# all-day Energy score. A resident logger, as the Energy Probe it grew from: the service starts
# at boot, records a minute at a time all day and night through the core's Tracker, and never
# exits because its screen closed; the GUI (LVGL, HybridX Streak's layout) shows it.
# From the Energy Probe's CMakeLists.txt (../../../Tools/Probe/Software/Apps/EnergyProbe-CMake);
# the version from energy-v* tags (../../cmake/energy-version.cmake), as X Weigh-in's.
cmake_minimum_required(VERSION 3.21)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/build")

set(APP_NAME "XEnergy")
set(APP_USER_NAME "X Energy")           # 8 bytes; the app list shows at most 15
set(APP_FILE_NAME "XEnergy")
set(APP_TYPE "Utility")
# Started at boot and again after USB mode, with no screen (Docs/service-lifecycle.md 3.2),
# as the SDK's Alarm example: the logger must run all night with nobody looking.
set(APP_AUTOSTART On)
set(DEV_ID "HybridX")
set(APP_ID "6B7557C2775E08B8")          # development ID: first 16 hex of md5("XEnergy"); the portal issues the real one at SL5
set(RESOURCES_PATH "${CMAKE_CURRENT_SOURCE_DIR}/../../../Resources")
set(OUTPUT_PATH "${CMAKE_CURRENT_SOURCE_DIR}/../../../Output")
set(LIBS_PATH "${CMAKE_CURRENT_SOURCE_DIR}/../../Libs")
set(GUI_PATH "${CMAKE_CURRENT_SOURCE_DIR}/../LVGL-GUI")
# Output/ is git-ignored; the linker needs it to exist for its .map files.
file(MAKE_DIRECTORY "${OUTPUT_PATH}")

if("$ENV{UNA_SDK}" STREQUAL "")
    message(FATAL_ERROR "UNA_SDK environment variable is not set. Point it at the SDK root.")
endif()

include($ENV{UNA_SDK}/cmake/una-app.cmake)
include($ENV{UNA_SDK}/cmake/una-sdk.cmake)
include(${LIBS_PATH}/libs.cmake)
include(${GUI_PATH}/lvgl-gui.cmake)

project(${APP_NAME})

include(${CMAKE_CURRENT_SOURCE_DIR}/../../cmake/energy-version.cmake)
una_app_setup_version(BUILD_VERSION ${CMAKE_CURRENT_SOURCE_DIR})

# The service: the core, the files, the sensors. Its Service object (with the Tracker's 35 KB
# span) lives in the SDK's static storage, inside the default 500K of RAM.
set(SERVICE_SOURCES
    ${LIBS_SOURCES}
    ${UNA_SDK_SOURCES_COMMON}
    ${UNA_SDK_SOURCES_SERVICE}
)
set(SERVICE_INCLUDE_DIRS
    ${LIBS_INCLUDE_DIRS}
    ${UNA_SDK_INCLUDE_DIRS_COMMON}
    ${UNA_SDK_INCLUDE_DIRS_SERVICE}
)
una_app_build_service(${APP_NAME}Service.elf)

# The GUI sees the App and Core headers for the message contract and the header-only words
# (Text.hpp, CheckIn.hpp), but links none of their sources.
set(GUI_SOURCES
    ${GUI_APP_SOURCES}
    ${UNA_SDK_SOURCES_COMMON}
    ${UNA_SDK_SOURCES_GUI_LVGL}
)
set(GUI_INCLUDE_DIRS
    ${LIBS_INCLUDE_DIRS}
    ${UNA_SDK_INCLUDE_DIRS_COMMON}
    ${UNA_SDK_INCLUDE_DIRS_GUI_LVGL}
    ${GUI_APP_INCLUDE_DIRS}
)
set(GUI_COMPILE_DEFINITIONS
    ${UNA_SDK_DEFINES_GUI_LVGL}
)
set(GUI_STACK_SIZE "24*1024")
set(GUI_RAM_LENGTH "900K")
una_app_build_gui(${APP_NAME}GUI.elf)

una_app_build_app()
