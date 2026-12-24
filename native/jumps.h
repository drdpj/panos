/* The labels and jumps of a procedure, for every target. */
#ifndef JUMPS_H
#define JUMPS_H

#include <stdint.h>

struct jump {
    uint32_t at; /* where the distance goes */
    int32_t label;
    uint32_t to; /* filled in by jumps_get */
};

void jumps_start(void);
void jumps_place(int32_t label, uint32_t at);
void jumps_add(int32_t label, uint32_t at);
uint32_t jumps_count(void);
const struct jump *jumps_get(uint32_t number);

#endif
