# Sources and include directories of X Energy (x-energy/docs/NOTES.md, "SL1" and "SL2"):
#   Core/ -- pure C++ with no SDK: the minute, the sleep, day and Energy rules, the live
#            Tracker, the files' formats (Record, StateCodec, History) and the Recorder. Host-
#            tested in ../../Tests/Host. What the GUI uses (Minute.hpp, Text.hpp, CheckIn.hpp,
#            Morning.hpp's enums) is header-only: the GUI links no library source.
#   Link/ -- a byte-identical copy of hybridx-link's code (hybridx-link/Utilities/check-link-copies.sh).
#            TrainingLoad.hpp (effort's zones, a header) and, from SL3, EnergyNow (the family's
#            energy_now.json, which the service writes).
#   App/  -- the service: the sensors, the Tracker, the files, the settings, the GUI messages.
#   Glance/ -- the glance (SL3), its own .uapp: reads energy_now.json, never writes. Its view and
#            layout are pure and host-tested; it uses Core's CivilDate.hpp, a header.
file(GLOB XENERGY_CORE_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_LIST_DIR}/Core/Sources/*.cpp)
file(GLOB XENERGY_APP_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_LIST_DIR}/App/Sources/*.cpp)

set(LIBS_SOURCES ${XENERGY_CORE_SOURCES} ${XENERGY_APP_SOURCES}
    ${CMAKE_CURRENT_LIST_DIR}/Link/Sources/EnergyNow.cpp)
set(LIBS_INCLUDE_DIRS
    ${CMAKE_CURRENT_LIST_DIR}/Core/Header
    ${CMAKE_CURRENT_LIST_DIR}/Link/Header
    ${CMAKE_CURRENT_LIST_DIR}/App/Header
)

# The glance (Apps/XEnergyGlance-CMake).
file(GLOB XENERGY_GLANCE_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_LIST_DIR}/Glance/Sources/*.cpp)
list(APPEND XENERGY_GLANCE_SOURCES ${CMAKE_CURRENT_LIST_DIR}/Link/Sources/EnergyNow.cpp)
set(XENERGY_GLANCE_INCLUDE_DIRS
    ${CMAKE_CURRENT_LIST_DIR}/Glance/Header
    ${CMAKE_CURRENT_LIST_DIR}/Link/Header
    ${CMAKE_CURRENT_LIST_DIR}/Core/Header
)
