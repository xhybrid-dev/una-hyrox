# Sources and include directories of X Energy (x-energy/docs/NOTES.md, "SL1" and "SL2"):
#   Core/ -- pure C++ with no SDK: the minute, the sleep, day and Energy rules, the live
#            Tracker, the files' formats (Record, StateCodec, History) and the Recorder. Host-
#            tested in ../../Tests/Host. What the GUI uses (Minute.hpp, Text.hpp, CheckIn.hpp,
#            Morning.hpp's enums) is header-only: the GUI links no library source.
#   Link/ -- a byte-identical copy of hybridx-link's code (hybridx-link/Utilities/check-link-copies.sh).
#            SL2 uses only TrainingLoad.hpp (effort's zones), a header; its sources join at SL3.
#   App/  -- the service: the sensors, the Tracker, the files, the settings, the GUI messages.
file(GLOB XENERGY_CORE_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_LIST_DIR}/Core/Sources/*.cpp)
file(GLOB XENERGY_APP_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_LIST_DIR}/App/Sources/*.cpp)

set(LIBS_SOURCES ${XENERGY_CORE_SOURCES} ${XENERGY_APP_SOURCES})
set(LIBS_INCLUDE_DIRS
    ${CMAKE_CURRENT_LIST_DIR}/Core/Header
    ${CMAKE_CURRENT_LIST_DIR}/Link/Header
    ${CMAKE_CURRENT_LIST_DIR}/App/Header
)
