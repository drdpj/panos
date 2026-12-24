/* What the files of this folder share. It has the parts of a machine that starts by itself which
   are the same on any machine: starting Panos, its programs and events, the discs, and a few
   commands. */
#ifndef SYSTEM_H
#define SYSTEM_H

#include "../hardware/hardware.h"
#include "../panos/machine.h"

/* clock.c */
void clock_start(void);

/* discs.c */
void discs_start(void);

enum {
    MOST_DISCS = HARDWARE_MOST_DISCS + 1, /* one can be a file on another */
};

const char *discs_kind(int number);

/* machine.c: remembers an error, for Machine_LastError. */
void system_set_error(uint32_t number);

/* prompt.c */
void prompt_run(void);

#endif
