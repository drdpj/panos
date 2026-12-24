/* Most discs have blocks of 512 bytes, but Panos and Acorn's discs have sectors of 256. This makes
   the one from the other. A machine supplies the two procedures for blocks. */
#ifndef BLOCKS_H
#define BLOCKS_H

#include "filing.h"

enum {
    BLOCK_SIZE = 512,
    SECTORS_IN_BLOCK = BLOCK_SIZE / SECTOR_SIZE,
};

struct blocks {
    struct block_device device; /* first, so that a pointer to one is a pointer to the other */
    /* They return false if the disc fails. */
    bool (*read)(struct blocks *blocks, uint32_t block, uint32_t count, uint8_t *to);
    bool (*write)(struct blocks *blocks, uint32_t block, uint32_t count, const uint8_t *from);
};

/* Fills in the device, for a disc with some number of blocks. */
void blocks_start(struct blocks *blocks, uint32_t count);

#endif
