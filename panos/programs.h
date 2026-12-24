/* What Handler needs from whatever runs programs. Panos's programs are 32016 code, made of modules.
   In 1.4 the 32016 ran them, and module 29 did what is here. Now x86/programs.c does it for the
   kernel's own prompt. An interpreter for 32016 code could do it for real programs. The names are
   ours. */
#ifndef PROGRAMS_H
#define PROGRAMS_H

#include "panos.h"

struct program_request; /* program_private.h has it */

/* Everything about a place in a program where it was interrupted, or made a call. */
struct environment {
    uint32_t valid; /* a bit for each of the others that is known, in this order */
    address_t pc;
    address_t sp;
    address_t fp;
    uint32_t psr;
    uint32_t module;
    uint32_t r[8];
    uint32_t f[8];
    uint32_t fsr;
};

/* A module of a program. "links" is the address of its link table. The words before that say more
   about the module. handler_modules.c has them. */
struct module {
    address_t data;
    address_t links;
    address_t code;
};

/* For events there is a bit for each, from 0 to 11. handler.h says what they are. */
struct program_runner {
    /* Finds a module by its number. Returns null if there is no such module. Acorn: 031E3 */
    const struct module *(*module)(uint32_t module);
    /* The module that Panos itself runs programs from. Nothing called it. */
    uint32_t panos_module;
    /* Is this an address that a program can have a variable at? Acorn: 031C8 */
    bool (*is_address)(address_t address);

    /* Gets the place that called Panos. The caller had this many words of arguments.
       Acorn: 0BB54 */
    void (*get_caller)(struct environment *place, uint32_t arguments);
    /* Makes the program go on from a place, when Panos returns to it. Acorn: 0BAF8 */
    void (*resume)(const struct environment *place);
    /* Ends the program. This doesn't return. Acorn: 0BACB */
    void (*end)(result_t error);

    /* Calls a procedure of a program that deals with errors. handler.h says what it is given.
       Acorn: 0BBE1 */
    result_t (*call_condition_handler)(address_t handler, uint32_t request, uint32_t reason,
                                       struct environment *place, struct environment *cause);
    /* Calls a procedure of a program that deals with events. Acorn: 0BD2D */
    void (*call_event_handler)(address_t handler, const uint32_t *data, uint32_t handle,
                               struct environment *interrupted);

    /* Runs a program, and returns what it ended with. "entry" is the procedure that is the program,
       and the request has the texts for it. This is null if the machine can't do it yet.
       Acorn: 0B9D3 */
    result_t (*run_program)(address_t entry, const struct program_request *request);

    /* Calls a procedure of a program that is given nothing. Acorn: 0B8FF */
    void (*call_procedure)(address_t procedure);

    /* Gives a procedure of Panos an address that call_procedure can use. */
    address_t (*own_procedure)(void (*procedure)(void));
    /* Calls a procedure of Panos that does the work of a program. If that ends the program, it
       comes back to here. Returns its result, or what the program ended with. Acorn: 0BA99 */
    result_t (*run_protected)(result_t (*procedure)(const void *argument), const void *argument);

    /* Changes the status of an event. Acorn: 0BCB1 */
    void (*set_event)(uint32_t event, uint32_t status);
    /* The events that aren't off, and those that are signalled. Acorn: 0BCF3, 0BCFE */
    uint32_t (*enabled_events)(void);
    uint32_t (*signalled_events)(void);
    /* Forgets any of these events that have happened. Acorn: 0BD09 */
    void (*forget_events)(uint32_t events);
    /* Gets the next event that has happened, with its three words of data, and where the program
       was. Returns false if there is none. The original waited here instead. Acorn: 0BD15 */
    bool (*next_event)(uint32_t *event, uint32_t *data, struct environment *interrupted);
    /* Gives store to run event handlers in. Acorn: 0BC96 */
    void (*use_event_stack)(address_t address, uint32_t words);
};

/* Set this before Handler_Initialise. */
extern const struct program_runner *program_runner;

#endif
