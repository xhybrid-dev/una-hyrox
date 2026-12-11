# Stamp BUILD_VERSION from this app's own tag family, energy-vX.Y.Z.
#
# una-app.cmake's una_app_setup_version() hard-codes the apps- prefix (line 149),
# which in this repository belongs to HybridX Race. It does honour a
# BUILD_VERSION defined before it is called (lines 141-143), so this sets one.
#
# una-version.sh normalises only apps-v / sdk-v / v, so "energy-v1.2.0" comes
# back verbatim and app_merging.py would reject it: strip the prefix here, and
# fall back for anything that is not X.Y.Z (untagged or dirty trees) to
# 0.0.0-dev, as Hybrid Clock's does, so pack-store-zip.sh treats such a build as
# a dry run. Until SL5 the fallback was 0.1.0 (NOTES "SL5").
#
# A -DBUILD_VERSION=... on the command line still wins.
if(NOT DEFINED BUILD_VERSION)
    execute_process(
        COMMAND bash $ENV{UNA_SDK}/Utilities/Scripts/build-cube/una-version.sh
                ${CMAKE_CURRENT_SOURCE_DIR} energy-
        OUTPUT_VARIABLE _energy_version_out
        ERROR_QUIET
        OUTPUT_STRIP_TRAILING_WHITESPACE)
    string(REGEX MATCH "BUILD_VERSION=([^\n]+)$" _unused "${_energy_version_out}")
    string(REGEX REPLACE "^energy-v" "" _energy_version "${CMAKE_MATCH_1}")
    if(NOT _energy_version MATCHES "^[0-9]+\\.[0-9]+\\.[0-9]+$")
        set(_energy_version "0.0.0-dev")
    endif()
    set(BUILD_VERSION "${_energy_version}")
    message("X Energy BUILD_VERSION: ${BUILD_VERSION} (from energy-v* tags)")
endif()
