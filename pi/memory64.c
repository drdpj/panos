/* The tables that say what kind of memory each 2 MB is, for AArch64 code. Without them the
   processor doesn't use its caches, and is very slow. Every address stays the same. */
#include "pi.h"

enum {
    ENTRIES = 512, /* in a table */
};

/* What an entry has, beside an address. */
enum {
    TABLE = 0x003,
    BLOCK = 0x401, /* and it has been used, or the processor would say so */
    KIND_SHIFT = 2,
    INNER = 0x300, /* shared by the four processors */
};

static const uint64_t NO_CODE = 3ull << 53;

/* The kinds of memory. These are numbers of the bytes in KINDS. */
enum {
    REGISTERS = 0,
    CACHED = 1,
    NOT_CACHED = 2,
};

static const uint64_t KINDS = 0x44FF00;

/* 32-bit addresses, with tables of 4 KB in cached memory. */
static const uint64_t LAYOUT = 0x00803520;

enum {
    USE_TABLE = 1u << 0,
    USE_DATA_CACHE = 1u << 2,
    USE_CODE_CACHE = 1u << 12,
};

/* The first gigabyte has what matters: memory and registers. */
static uint64_t top[ENTRIES] __attribute__((aligned(4096)));
static uint64_t blocks[ENTRIES] __attribute__((aligned(4096)));

static void set(uint32_t block, uint64_t kind)
{
    blocks[block] = ((uint64_t)block * MEMORY_BLOCK) | BLOCK | INNER | kind << KIND_SHIFT |
                    (kind == CACHED ? 0 : NO_CODE);
}

static void forget(void)
{
    __asm__ volatile("dsb sy\n\ttlbi vmalle1\n\tdsb sy\n\tisb" : : : "memory");
}

/* Writes back what the cache has of some memory, and forgets it. Each line has 64 bytes. */
static void clean(uintptr_t address, uint32_t size)
{
    enum {
        LINE = 64,
    };

    for (uint32_t done = 0; done < size; done += LINE) {
        __asm__ volatile("dc civac, %0" : : "r"(address + done) : "memory");
    }
    pi_barrier();
}

void memory_share(uintptr_t address, uint32_t size)
{
    const uint32_t first = (uint32_t)(address / MEMORY_BLOCK);
    const uint32_t last = (uint32_t)((address + size - 1) / MEMORY_BLOCK);

    clean(address, size);
    for (uint32_t i = first; i <= last; i++) {
        set(i, NOT_CACHED);
    }
    forget();
}

void memory_start(uint32_t registers)
{
    uint64_t control;

    for (uint32_t i = 0; i < ENTRIES; i++) {
        set(i, i < registers / MEMORY_BLOCK ? CACHED : REGISTERS);
    }
    top[0] = (uintptr_t)blocks | TABLE;
    __asm__ volatile("msr mair_el1, %0\n\tmsr tcr_el1, %1\n\tmsr ttbr0_el1, %2\n\tisb"
                     :
                     : "r"(KINDS), "r"(LAYOUT), "r"(top));
    forget();
    __asm__ volatile("mrs %0, sctlr_el1" : "=r"(control));
    control |= USE_TABLE | USE_DATA_CACHE | USE_CODE_CACHE;
    __asm__ volatile("ic iallu\n\tdsb sy\n\tisb\n\tmsr sctlr_el1, %0\n\tisb" : : "r"(control));
    memory_share(SHARED_MEMORY, SHARED_SIZE);
}
