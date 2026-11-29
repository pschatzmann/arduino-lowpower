#pragma once

/// Automatically add using namespace
#ifndef LOW_POWER_USING_NS
#  define LOW_POWER_USING_NS 1
#endif

/// Logging is off by default. To activate it define LP_LOG before including
/// the library, e.g.: #define LP_LOG(x) { Serial.println(x); Serial.flush(); }
#ifndef LP_LOG
#  define LP_LOG(x)
#endif