/* The FS library's host test build: the core's ArduinoCore-API copy and
 * nothing of the chip. */
#pragma once
#include <stddef.h>
#include <stdint.h>
#include "api/ArduinoAPI.h"
#include "ch32rv_log.h"   /* log_e() .. log_v(): empty at CORE_DEBUG_LEVEL 0 */
using namespace arduino;
