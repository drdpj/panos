/* What the files that run programs share. */
#ifndef RUNNING_PRIVATE_H
#define RUNNING_PRIVATE_H

#include "../cpu/cpu.h"
#include "../panos/machine.h"
#include "../panos/device.h"
#include "../panos/loader.h"
#include "../panos/program_private.h"
#include "running.h"

/* ---- The processor (running.c) ---- */

extern struct cpu running_cpu;

/* Set when a program is to go on from another place than where it called Panos. */
extern bool running_resumed;

/* What the program is doing. Its events wait until it isn't in a handler. */
enum running_level {
    LEVEL_PROGRAM,
    LEVEL_PROCEDURE, /* Panos has called one of its procedures */
    LEVEL_HANDLER,   /* it is dealing with an error or an event */
};

/* Calls a procedure in 32016 code, and returns its result. The first argument has the lowest
   address. */
uint32_t running_call(address_t procedure, const uint32_t *arguments, uint32_t count,
                      enum running_level level);

/* Takes some bytes of the program's stack, and copies something to them if it isn't null. They are
   given back by setting the stack pointer. */
address_t running_push(const void *from, uint32_t size);
/* The same for a text. It gets a zero after it, as Acorn's library looks there if it is empty. */
address_t running_push_text(const char *text, uint32_t length);

/* ---- Places (running_place.c) ---- */

void running_get_place(struct environment *place);
/* An error that a program signals itself, with Handler.Signal. Acorn: 0BB87 */
void running_signal(result_t error, uint32_t second);
void running_exception(enum cpu_trap trap);

/* ---- Supervisor calls (running_supervisor.c) ---- */

/* The numbers that Panos's own module uses. Acorn's have other numbers. */
enum {
    CALL_PANOS = 0xFE,  /* obey one of Panos's procedures */
    CALL_RETURN = 0xFD, /* a procedure that Panos called has returned */
    CALL_OWN = 0xFC,    /* obey one of those from running_own_procedure */
};

void running_supervisor_call(uint32_t number);

/* ---- Panos's procedures (running_links.c) ---- */

/* Obey the procedure whose supervisor call the program is at. */
void running_call_panos(void);
void running_call_own(void);
/* Puts a copy of what Panos lets programs see of its variables where they can see it. */
void running_show_variables(void);
/* The address of the supervisor call that procedures return to. */
extern address_t running_return_address;

/* ---- Drivers (running_device.c) ---- */

/* Makes a C procedure from a program's own driver for a device. */
driver_t running_driver(address_t procedure);

#endif
