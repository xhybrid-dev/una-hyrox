/**
 ******************************************************************************
 * @file    AppConfigFields.cpp
 * @brief   The AppConfig field table (see the header).
 ******************************************************************************
 */

#include "AppConfigFields.hpp"

using SDK::AppConfig;

namespace XEnergyConfig
{

// Every value here must match Resources/app-manifest.json exactly.
const AppConfig::Field kFields[] = {
    AppConfig::intField("sleepNeedMin", 480, 360, 600),
    AppConfig::boolField("batterySaver", false),
};

const size_t kFieldCount = sizeof(kFields) / sizeof(kFields[0]);

} // namespace XEnergyConfig
