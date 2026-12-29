/* Runs programs in 32016 code, with the interpreter in cpu/. This does the work of Acorn's module
   29, which called programs from Panos and Panos from programs. All of it is ours.

   A program calls a procedure of Panos in the usual way, through a link to another module. There is
   a module for all of them, and its code is 32016 code too. For each procedure it has a supervisor
   call, and then a return that takes the arguments off the stack. The supervisor call stops the
   interpreter, and the C procedure is called.

   The procedures here with the names of members of struct program_runner do what programs.h says.
   They are for programs in 32016 code only. A machine that has other programs too must choose. */
#ifndef RUNNING_H
#define RUNNING_H

#include "../panos/handler.h"

/* The stack of the first program begins at this address. The heap needs to know, so this comes
   before Store_Initialise. (running.c) */
void running_set_stack(address_t top);

/* Makes the module, and tells the Loader the names of the procedures. Needs the heap.
   (running_links.c) */
void running_start(void);

/* The C of a procedure of Panos, by the name that programs have for it: "FindInput", or
   "XFindInput" for the one that signals its errors. It is given the arguments, which are words in a
   row. Returns null if there is none. (running_links.c) */
uint32_t (*running_find_procedure(const char *name))(const uint32_t *arguments);

/* Whatever runs programs can set this. It is called now and then, between two instructions of a
   program, to deal with events. "place" says where the program is, and can be changed. */
extern void (*running_serve_events)(struct environment *place);

/* The number of the module that has Panos's procedures. */
extern uint32_t running_panos_module;

/* Is the program that is running one in 32016 code? If it runs one of another kind, this is false
   until that ends. (running.c) */
bool running_is_active(void);

/* Where its stack has got to. If there is no program, that is the top. */
address_t running_stack_pointer(void);

/* Calls a procedure of Panos that does the work of a program of any kind. If something calls
   running_end before it returns, this returns the error that was given. */
result_t running_protect(result_t (*procedure)(const void *argument), const void *argument);
void running_end(result_t error);

result_t running_run_program(address_t entry, const struct program_request *request);
void running_call_procedure(address_t procedure);

/* Panos can have a procedure of its own called in the same way as those of programs. This gives it
   an address for that. Returns NIL if there are too many. (running_links.c) */
address_t running_own_procedure(void (*procedure)(void));

/* running_place.c */
const struct module *running_module(uint32_t number);
void running_get_caller(struct environment *place, uint32_t arguments);
void running_resume(const struct environment *place);
result_t running_call_condition_handler(address_t handler, uint32_t request, uint32_t reason,
                                        struct environment *place, struct environment *cause);
void running_call_event_handler(address_t handler, const uint32_t *data, uint32_t handle,
                                struct environment *interrupted);

#endif
