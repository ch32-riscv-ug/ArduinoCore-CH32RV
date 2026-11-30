/* <pgmspace.h>, the name ESP8266 / ESP32 sketches and libraries include, for
 * compatibility: the same definitions as <avr/pgmspace.h> (ArduinoCore-API's
 * deprecated-avr-comp). Flash and RAM share one address space on CH32, so
 * PROGMEM places nothing specially and pgm_read_*() are plain reads.
 */
#pragma once

#include <avr/pgmspace.h>
