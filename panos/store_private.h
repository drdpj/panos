/* What the files of Store share.

   The heap is a chain of blocks, one after another in memory, that covers all of its space.
   Each block begins with a header of two words, and its contents follow. The last block is
   always free: it is the space that the heap can still grow into, up to the stack.

   The free blocks are also in a chain of their own, by address. That chain begins with a header
   that is a variable and not part of the heap.

     store.c           starting the heap, and allocating
     store_describe.c  finding out about the heap, and describing it when it goes wrong
     store_free.c      giving back blocks, and parts of blocks
     store_tags.c      tags and environments, and giving back all the blocks that have one
     store_modules.c   the separate space for module tables
     store_signal.c    the X versions, which signal errors */
#ifndef STORE_PRIVATE_H
#define STORE_PRIVATE_H

#include "machine.h"

struct header {
    address_t next; /* the next block, or NIL in the last one */
    uint32_t info;  /* in a free block, the next free block. In a used one, the fields below */
};

/* The fields of "info" in a used block. Bit 0 is 0 in a free one, as blocks are on whole words. */
enum {
    INFO_USED = 1u << 0,
    INFO_SYSTEM = 1u << 1, /* it belongs to Panos, and not to a program */
    INFO_ENVIRONMENT_SHIFT = 2,
    INFO_ENVIRONMENT_MASK = 0x1FFF, /* 13 bits */
    INFO_TAG_SHIFT = 15,            /* the other 17 bits */
};

enum {
    HEADER_SIZE = 8,
    /* Space left over from a block becomes a block only if it has this many bytes. */
    SMALLEST_REMAINDER = 20,
};

/* This "address" stands for the header that begins the chain of free blocks. */
#define FREE_LIST ((address_t)1)

/* The state of the heap, in store.c. */
extern address_t store_first_block;
extern uint32_t store_environment; /* the current one: how deep programs are nested */
extern uint32_t store_highest_tag;
extern address_t store_top; /* the end of its space */

/* Where a block is, in relation to the others. */
struct place {
    address_t block;
    address_t before;      /* the block before it, or NIL */
    address_t free_before; /* the free block before it, or FREE_LIST */
};

/* In store.c. */
struct header *store_header(address_t block);
bool store_is_used(address_t block);
bool store_is_system(address_t block);
uint32_t store_block_environment(address_t block);
uint32_t store_block_tag(address_t block);
result_t store_error(uint32_t code);

/* In store_describe.c. */
void store_measure(uint32_t *free, uint32_t *largest);
void store_check_order(address_t block);
void store_corrupted(void);

/* In store_free.c. */
address_t store_release(const struct place *place);

/* In store_modules.c. */
void store_modules_initialise(address_t base, address_t end);
result_t store_modules_deallocate(address_t address, bool system);
void store_modules_measure(uint32_t *free, uint32_t *largest);
void store_modules_describe(void);

/* For a message that is a literal: the text and its length. */
#define TEXT(literal) (literal), sizeof(literal) - 1

#endif
