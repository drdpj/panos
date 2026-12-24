/* The discs that the machine has when it starts. Each can be an ADFS disc or a FAT one. They
   become the drives of "adfs:" and "host:". */
#include "../disc/adfs.h"
#include "../disc/fat.h"
#include "../disc/filing_device.h"
#include "system.h"

struct disc {
    const char *kind; /* null if there is no disc, or it isn't of a kind that is known */
    struct adfs adfs;
    struct fat fat;
};

static struct disc discs[HARDWARE_MOST_DISCS];

/* Works out which kind of disc this is. */
static void open_disc(struct disc *disc, struct block_device *device)
{
    if (adfs_open(&disc->adfs, device) >= 0) {
        disc->kind = "ADFS";
        filing_device_add_adfs(&disc->adfs.volume);
    } else if (fat_open(&disc->fat, device) >= 0) {
        disc->kind = fat_kind(&disc->fat);
        filing_device_add_host(&disc->fat.volume);
    }
}

/* Finds the discs. IO must have been started. */
void discs_start(void)
{
    for (int i = 0; i < HARDWARE_MOST_DISCS; i++) {
        struct block_device *device = hardware_find_disc((uint32_t)i);

        if (device) {
            open_disc(&discs[i], device);
        }
    }
    (void)filing_device_start(); /* if it fails there are no files, and File says so */
}

/* Returns the kind of a disc, or null if it isn't there. */
const char *discs_kind(int number)
{
    return discs[number].kind;
}
