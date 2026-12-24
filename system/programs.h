/* Running programs, and the prompt's commands as programs. programs.c says how. */
#ifndef SYSTEM_PROGRAMS_H
#define SYSTEM_PROGRAMS_H

#include "../panos/handler.h"
#include "system.h"

enum {
    PROGRAMS_MODULE = 0x100, /* there is only one */
};

/* The names of the things that are known about a place: all but the floating point registers. */
enum {
    PROGRAMS_KNOWN = 0x1FFF,
};

void programs_start(void);
void pc_device_start(void); /* pc_device.c */
result_t programs_run(void (*procedure)(const char *argument), const char *argument);
bool programs_running(void);

/* For commands. The handlers go when the command ends. handler.h says what a condition handler is
   given. An event handler is given three words, which depend on the event. */
typedef result_t (*condition_handler_t)(uint32_t request, uint32_t reason,
                                        struct environment *place, struct environment *cause);
typedef void (*event_handler_t)(const uint32_t *data);
result_t programs_declare_condition_handler(condition_handler_t handler);
result_t programs_declare_event_handler(event_handler_t handler, uint32_t event);
/* Returns the address of a procedure as Panos wants it. */
address_t programs_declare_procedure(void (*procedure)(void));

/* program_module.c */
void programs_start_module(void);
const struct module *programs_module(uint32_t number);
bool programs_is_address(address_t address);

/* program_events.c: what panos/programs.h says about events. */
void programs_set_event(uint32_t event, uint32_t status);
uint32_t programs_enabled_events(void);
uint32_t programs_signalled_events(void);
void programs_forget_events(uint32_t events);
bool programs_event_is_queued(void);
bool programs_next_event(uint32_t *event, uint32_t *data, struct environment *interrupted);

/* For the rest of the kernel. */
/* x and y say more about the event, as in the BBC Micro's registers. */
bool programs_event(uint32_t event, uint32_t x, uint32_t y);
void programs_serve_events(void);

#endif
