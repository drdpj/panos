/* What the Pi's pins do. Some of them are only inside it. */
#include "pi.h"

/* Gives some pins, that are next to each other, a job. Each register has 3 bits for each of ten. */
void pins_set(uint32_t first, uint32_t last, uint32_t job)
{
    enum {
        PINS_IN_REGISTER = 10,
        BITS_FOR_PIN = 3,
    };

    for (uint32_t pin = first; pin <= last; pin++) {
        const uint32_t offset = PINS + (pin / PINS_IN_REGISTER * 4);
        const uint32_t shift = pin % PINS_IN_REGISTER * BITS_FOR_PIN;

        pi_write(offset, (pi_read(offset) & ~(7u << shift)) | job << shift);
    }
}
