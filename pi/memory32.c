/* The table that says what kind of memory each megabyte is, for 32-bit code. Without it the
   processor doesn't use its caches, and is very slow. Every address stays the same. */
#include "pi.h"

enum {
    MEGABYTE = 0x100000,
    MEGABYTES = 4096,
};

/* What an entry has, beside the address of its megabyte. */
enum {
    SECTION = 0x00002,
    ANY_USE = 0x00C00,
    NO_CODE = 0x00010,
    CACHED = 0x0100C,     /* and what is written goes to memory later */
    NOT_CACHED = 0x01000, /* but it is ordinary memory */
    REGISTERS = 0x00004,  /* each read and write happens once, and in order */
};

/* In the processor's control register. */
enum {
    USE_TABLE = 1u << 0,
    USE_DATA_CACHE = 1u << 2,
    USE_PREDICTION = 1u << 11,
    USE_CODE_CACHE = 1u << 12,
    USE_ANY_ADDRESS = 1u << 22, /* a word needn't be at a multiple of 4 */
    USE_NEW_TABLE = 1u << 23,   /* the ARM1176 has an older kind too */
};

static uint32_t table[MEGABYTES] __attribute__((aligned(16384)));

static void set(uint32_t megabyte, uint32_t kind)
{
    table[megabyte] = (megabyte * MEGABYTE) | SECTION | ANY_USE | kind;
}

/* Has the processor forget what it knew of the table. */
static void forget(void)
{
    pi_barrier();
    __asm__ volatile("mcr p15, 0, %0, c8, c7, 0\n\t"
                     "mcr p15, 0, %0, c7, c5, 0\n\t"
                     "mcr p15, 0, %0, c7, c10, 4\n\t"
                     "mcr p15, 0, %0, c7, c5, 4"
                     :
                     : "r"(0)
                     : "memory");
}

/* Writes back what the cache has of some memory, and forgets it. Each line has 32 bytes or more. */
static void clean(uintptr_t address, uint32_t size)
{
    enum {
        LINE = 32,
    };

    for (uint32_t done = 0; done < size; done += LINE) {
        __asm__ volatile("mcr p15, 0, %0, c7, c14, 1" : : "r"(address + done) : "memory");
    }
    pi_barrier();
}

void memory_share(uintptr_t address, uint32_t size)
{
    const uint32_t first = (uint32_t)address / MEGABYTE;
    const uint32_t last = ((uint32_t)address + size - 1) / MEGABYTE;

    clean(address, size);
    for (uint32_t i = first; i <= last; i++) {
        set(i, NOT_CACHED | NO_CODE);
    }
    clean((uintptr_t)&table[first], (last - first + 1) * (uint32_t)sizeof *table);
    forget();
}

void memory_start(uint32_t registers)
{
    uint32_t control;

    for (uint32_t i = 0; i < MEGABYTES; i++) {
        set(i, i < registers / MEGABYTE ? CACHED : REGISTERS | NO_CODE);
    }
    forget();
    __asm__ volatile("mcr p15, 0, %0, c2, c0, 0\n\t"
                     "mcr p15, 0, %1, c2, c0, 2\n\t"
                     "mcr p15, 0, %2, c3, c0, 0"
                     :
                     : "r"(table), "r"(0), "r"(1));
    __asm__ volatile("mrc p15, 0, %0, c1, c0, 0" : "=r"(control));
    control |= USE_TABLE | USE_DATA_CACHE | USE_PREDICTION | USE_CODE_CACHE | USE_ANY_ADDRESS |
               USE_NEW_TABLE;
    __asm__ volatile("mcr p15, 0, %0, c1, c0, 0" : : "r"(control));
    forget();
    memory_share(SHARED_MEMORY, SHARED_SIZE);
}
