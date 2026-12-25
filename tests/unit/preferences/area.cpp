/* The area libraries/Preferences works on, where the driver can change it: in a sketch it is a constant, so this file
 * does not include the header that says so. */
#include <stdint.h>

extern "C" {
struct {
    void *unit;
    uint32_t units;
} ch32rv_preferences_area;

void set_area(void *unit, uint32_t units)
{
    ch32rv_preferences_area.unit = unit;
    ch32rv_preferences_area.units = units;
}
}
