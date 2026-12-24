/* Random: random numbers. From Panos 1.40, module 38 (11580 to 11608). */
#include "random.h"
#include "machine.h"

enum {
    FIRST_SEED = 17, /* so every program gets the same numbers, unless it sets another */
};

/* The numbers of one program, and those of the program that called it. */
struct random {
    address_t caller; /* a copy in the heap, or NIL */
    uint32_t last;
};

static struct random numbers = {NIL, FIRST_SEED};

/* Acorn: 115F7 */
void Random_Initialise(void)
{
    numbers.caller = NIL;
    numbers.last = FIRST_SEED;
}

/* A program is about to run. Acorn: 11580 */
result_t Random_PushEnvironment(void)
{
    address_t copy;
    result_t result = Store_SystemAllocateHere(&copy, sizeof(struct random));

    if (result < 0) {
        return result;
    }
    *(struct random *)AT(copy) = numbers;
    numbers.caller = copy;
    numbers.last = FIRST_SEED;
    return 0;
}

/* A program has ended. The copy goes with the program's store. Acorn: 115AD */
void Random_PopEnvironment(void)
{
    static const char message[] = "Random.PopEnvironment fails";

    if (numbers.caller == NIL) {
        Debug_Panic(message, sizeof message - 1);
        return;
    }
    numbers = *(const struct random *)AT(numbers.caller);
}

/* Returns the next number, which can be any of 32 bits. Acorn: 115CE */
uint32_t Random_Random(void)
{
    numbers.last = (numbers.last * 0x7FF8A3EDu) + 0x2AA01D31u;
    return numbers.last;
}

/* Acorn: 115EB */
void Random_SetRandomSeed(uint32_t seed)
{
    numbers.last = seed;
}
