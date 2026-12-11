cmake_minimum_required(VERSION 3.21)
project(x-energy-host-tests C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(MSVC)
    add_compile_options(/W4 /utf-8)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

# The Energy Probe's core is plain C++ with no kernel (x-energy/docs/PROBE.md). The SDK
# provides the pinned GoogleTest fetch.
if(NOT DEFINED ENV{UNA_SDK})
    message(FATAL_ERROR
        "UNA_SDK is not set. Point it at the una-sdk checkout, e.g.\n"
        "  export UNA_SDK=/path/to/workspace/una-sdk"
    )
endif()
set(UNA_SDK_ROOT "$ENV{UNA_SDK}")

include("${UNA_SDK_ROOT}/Tests/Host/cmake/FetchGoogleTest.cmake")

set(PROBE_CORE "${CMAKE_CURRENT_LIST_DIR}/../../Tools/Probe/Software/Libs/Core")

# X Energy's own core (SL1 on), the family's link library (Edwards zones), and the host-only
# replay of the probe's logs.
set(XE_CORE "${CMAKE_CURRENT_LIST_DIR}/../../Software/Libs/Core")
set(XE_LINK "${CMAKE_CURRENT_LIST_DIR}/../../Software/Libs/Link")
file(GLOB XE_CORE_SOURCES CONFIGURE_DEPENDS "${XE_CORE}/Sources/*.cpp")
add_library(xenergy-core STATIC ${XE_CORE_SOURCES} support/Replay.cpp)
target_include_directories(xenergy-core PUBLIC "${XE_CORE}/Header" "${XE_LINK}/Header" support)

add_executable(x-energy-host-tests
    ScheduleTest.cpp
    MinuteEpochTest.cpp
    NightSummaryTest.cpp
    StateFileTest.cpp
    FixedTest.cpp
    "${PROBE_CORE}/Sources/Schedule.cpp"
    "${PROBE_CORE}/Sources/MinuteEpoch.cpp"
    "${PROBE_CORE}/Sources/NightSummary.cpp"
    "${PROBE_CORE}/Sources/StateFile.cpp"
    # SL1
    MinuteBuilderTest.cpp
    SleepTest.cpp
    DayTest.cpp
    EnergyTest.cpp
    MorningTest.cpp
    ProbeWeekTest.cpp
    GoldenTest.cpp
    # SL2
    RecordTest.cpp
    TrackerTest.cpp
    HeartPlanTest.cpp
    HistoryTest.cpp
    StateCodecTest.cpp
    TextTest.cpp
    RecorderTest.cpp
    # SL3
    NowFileTest.cpp
    GlanceTest.cpp
)
# The probe's headers first for its tests; X Energy's core has its own names (XEnergy::).
target_include_directories(x-energy-host-tests PRIVATE "${PROBE_CORE}/Header")
target_link_libraries(x-energy-host-tests PRIVATE xenergy-core GTest::gtest_main)
target_compile_definitions(x-energy-host-tests PRIVATE
    XENERGY_FIXTURES="${CMAKE_CURRENT_LIST_DIR}/fixtures/probe-week"
    XENERGY_FIXTURES_ROOT="${CMAKE_CURRENT_LIST_DIR}/fixtures"
    XENERGY_GOLDEN="${CMAKE_CURRENT_LIST_DIR}/golden")

# The probe week through the core, for Jon's review (docs/experiments/review_charts.py).
add_executable(energy_replay tools/energy_replay.cpp)
target_link_libraries(energy_replay PRIVATE xenergy-core)

# A pretend watch for the simulator: the probe week through the app's Tracker and Recorder (SL2).
add_executable(make_watch tools/make_watch.cpp)
target_link_libraries(make_watch PRIVATE xenergy-core)

# SL3: the family's file (hybridx-link's EnergyNow, over the SDK's JSON reader and writer) and the
# glance's view and layout (pure; the glance's service alone talks to the kernel).
set(XE_GLANCE "${CMAKE_CURRENT_LIST_DIR}/../../Software/Libs/Glance")
add_library(xenergy-family STATIC
    "${XE_LINK}/Sources/EnergyNow.cpp"
    "${XE_GLANCE}/Sources/GlanceView.cpp"
    "${XE_GLANCE}/Sources/GlanceLayout.cpp"
    "${UNA_SDK_ROOT}/Libs/Source/JSON/JsonStreamReader.cpp"
    "${UNA_SDK_ROOT}/Libs/Source/JSON/JsonStreamWriter.cpp"
    "${UNA_SDK_ROOT}/ThirdParty/coreJSON/source/core_json.c")
target_include_directories(xenergy-family PUBLIC "${XE_LINK}/Header" "${XE_GLANCE}/Header" "${XE_CORE}/Header"
    "${UNA_SDK_ROOT}/Libs/Header" "${UNA_SDK_ROOT}/ThirdParty/coreJSON/source/include")
target_link_libraries(x-energy-host-tests PRIVATE xenergy-family)

# glance_preview: the glance's controls in every state, for docs/experiments/glance_preview.py.
add_executable(glance_preview tools/glance_preview.cpp)
target_link_libraries(glance_preview PRIVATE xenergy-family)

enable_testing()
add_test(NAME x-energy-host-tests COMMAND x-energy-host-tests)
