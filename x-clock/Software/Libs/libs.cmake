# Sources and include directories of Hybrid Clock (x-clock/docs/NOTES.md, phases F1 and F2):
#   Core/     -- the face's own pure C++: the agreed activity-level rule, the week's grades, the voice (the
#                rule list), form zones, the face's own clock, every string, `face.txt`, the movement history.
#                Host-tested in ../../Tests/Host. What the GUI uses (FaceView.hpp, FaceClock.hpp, CivilDate.hpp,
#                Fixed.hpp) is header-only: the GUI links no library source.
#   Link/     -- a COPY of hybridx-link's activity link (hybridx-link/Utilities/check-link-copies.sh).
#   Training/ -- COPIES of X Training's training_today.json reader (x-clock/Utilities/check-copies.sh).
#   Vo2/      -- COPIES of HybridX Run's vo2max.json reader (the same script).
#   App/      -- the service: the sensors, the files, the light, the GUI messages.
# Started from the Clock Probe's (x-clock/Tools/Probe), which stays as it is.
file(GLOB HYBRIDCLOCK_CORE_SOURCES     CONFIGURE_DEPENDS ${CMAKE_CURRENT_LIST_DIR}/Core/Sources/*.cpp)
file(GLOB HYBRIDCLOCK_LINK_SOURCES     CONFIGURE_DEPENDS ${CMAKE_CURRENT_LIST_DIR}/Link/Sources/*.cpp)
file(GLOB HYBRIDCLOCK_TRAINING_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_LIST_DIR}/Training/Sources/*.cpp)
file(GLOB HYBRIDCLOCK_VO2_SOURCES      CONFIGURE_DEPENDS ${CMAKE_CURRENT_LIST_DIR}/Vo2/Sources/*.cpp)
file(GLOB HYBRIDCLOCK_APP_SOURCES      CONFIGURE_DEPENDS ${CMAKE_CURRENT_LIST_DIR}/App/Sources/*.cpp)

set(LIBS_SOURCES
    ${HYBRIDCLOCK_CORE_SOURCES}
    ${HYBRIDCLOCK_LINK_SOURCES}
    ${HYBRIDCLOCK_TRAINING_SOURCES}
    ${HYBRIDCLOCK_VO2_SOURCES}
    ${HYBRIDCLOCK_APP_SOURCES}
)
set(LIBS_INCLUDE_DIRS
    ${CMAKE_CURRENT_LIST_DIR}/Core/Header
    ${CMAKE_CURRENT_LIST_DIR}/Link/Header
    ${CMAKE_CURRENT_LIST_DIR}/Training/Header
    ${CMAKE_CURRENT_LIST_DIR}/Vo2/Header
    ${CMAKE_CURRENT_LIST_DIR}/App/Header
)
