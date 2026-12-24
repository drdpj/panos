/* Small things that every filing system needs. */
#include "filing.h"

/* Gets a number of 1 to 4 bytes. The lowest is first. */
uint32_t bytes_get(const uint8_t *from, int count)
{
    uint32_t value = 0;

    for (int i = count - 1; i >= 0; i--) {
        value = value << 8 | from[i];
    }
    return value;
}

void bytes_put(uint8_t *to, int count, uint32_t value)
{
    for (int i = 0; i < count; i++) {
        to[i] = (uint8_t)(value >> (8 * i));
    }
}

/* Copies bytes. If the two places overlap, "to" must be the lower. */
void bytes_copy(uint8_t *to, const uint8_t *from, uint32_t count)
{
    for (uint32_t i = 0; i < count; i++) {
        to[i] = from[i];
    }
}

void bytes_clear(uint8_t *to, uint32_t count)
{
    for (uint32_t i = 0; i < count; i++) {
        to[i] = 0;
    }
}

char bytes_capital(char c)
{
    return c >= 'a' && c <= 'z' ? (char)(c - 'a' + 'A') : c;
}

/* Reads bytes that are together on the disc, starting "from" bytes after the start of a sector.
   Whole sectors go straight to their place. */
bool bytes_read(struct block_device *device, uint32_t sector, uint32_t from, uint32_t length,
                uint8_t *to)
{
    uint8_t part[SECTOR_SIZE];

    sector += from / SECTOR_SIZE;
    from %= SECTOR_SIZE;
    while (length != 0) {
        uint32_t count = SECTOR_SIZE - from;

        if (from == 0 && length >= SECTOR_SIZE) {
            count = length - (length % SECTOR_SIZE);
            if (!device->read(device, sector, count / SECTOR_SIZE, to)) {
                return false;
            }
        } else {
            if (count > length) {
                count = length;
            }
            if (!device->read(device, sector, 1, part)) {
                return false;
            }
            bytes_copy(to, part + from, count);
        }
        sector += (from + count) / SECTOR_SIZE;
        from = 0;
        to += count;
        length -= count;
    }
    return true;
}

/* Writes bytes in the same way. What is around them in their first and last sectors is kept. */
bool bytes_write(struct block_device *device, uint32_t sector, uint32_t from, uint32_t length,
                 const uint8_t *data)
{
    uint8_t part[SECTOR_SIZE];

    sector += from / SECTOR_SIZE;
    from %= SECTOR_SIZE;
    while (length != 0) {
        uint32_t count = SECTOR_SIZE - from;

        if (from == 0 && length >= SECTOR_SIZE) {
            count = length - (length % SECTOR_SIZE);
            if (!device->write(device, sector, count / SECTOR_SIZE, data)) {
                return false;
            }
        } else {
            if (count > length) {
                count = length;
            }
            if (!device->read(device, sector, 1, part)) {
                return false;
            }
            bytes_copy(part + from, data, count);
            if (!device->write(device, sector, 1, part)) {
                return false;
            }
        }
        sector += (from + count) / SECTOR_SIZE;
        from = 0;
        data += count;
        length -= count;
    }
    return true;
}
