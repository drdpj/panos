/* The labels and jumps of a procedure. */
#include "jumps.h"
#include "native.h"

enum {
    MOST_LABELS = 16384,
    MOST_JUMPS = 32768,
};

static uint32_t labels[MOST_LABELS];
static struct jump jumps[MOST_JUMPS];
static uint32_t count;

void jumps_start(void)
{
    count = 0;
}

void jumps_place(int32_t label, uint32_t at)
{
    if (label >= MOST_LABELS) {
        native_fail("a procedure has too many labels");
        return;
    }
    labels[label] = at;
}

void jumps_add(int32_t label, uint32_t at)
{
    if (count == MOST_JUMPS || label >= MOST_LABELS) {
        native_fail("a procedure has too many jumps");
        return;
    }
    jumps[count] = (struct jump){.at = at, .label = label};
    count++;
}

uint32_t jumps_count(void)
{
    return count;
}

const struct jump *jumps_get(uint32_t number)
{
    jumps[number].to = labels[jumps[number].label];
    return &jumps[number];
}
