/* A disc image in a file, for the tools in this folder. */
#include "image.h"
#include <stdio.h>

static FILE *image;
static long writes_left = -1; /* before they begin to be lost. Negative: never */

static bool read_sectors(struct block_device *device, uint32_t sector, uint32_t count, void *to)
{
    if (sector + count > device->sector_count) {
        return false;
    }
    (void)fseek(image, (long)sector * SECTOR_SIZE, SEEK_SET);
    return fread(to, SECTOR_SIZE, count, image) == count;
}

static bool write_sectors(struct block_device *device, uint32_t sector, uint32_t count,
                          const void *from)
{
    if (sector + count > device->sector_count) {
        return false;
    }
    if (writes_left == 0) {
        return true;
    }
    if (writes_left > 0) {
        writes_left--;
    }
    (void)fseek(image, (long)sector * SECTOR_SIZE, SEEK_SET);
    return fwrite(from, SECTOR_SIZE, count, image) == count;
}

void image_fail_after(long writes)
{
    writes_left = writes;
}

bool image_open(const char *name, struct block_device *device)
{
    const struct block_device sectors = {.read = read_sectors, .write = write_sectors};

    image = fopen(name, "r+b");
    if (!image) {
        return false;
    }
    *device = sectors;
    (void)fseek(image, 0, SEEK_END);
    device->sector_count = (uint32_t)(ftell(image) / SECTOR_SIZE);
    return true;
}

bool image_close(void)
{
    return fclose(image) == 0;
}
