/* Handler: errors that are signalled, and events. The names of the procedures are Acorn's.

   Errors. A procedure whose name begins with X signals its errors. Then the condition handler of
   the module that called it is asked to deal with the error. If it doesn't, that module's caller is
   asked, and so on. If none does, the error is reported and the program ends.

   Events. An event is something like the Escape key. Its status says whether it is off, on, or
   signalled as an error too. A program can count events, or have a variable set by one, or declare
   procedures that are called for it. */
#ifndef HANDLER_H
#define HANDLER_H

#include "programs.h"

/* What a condition handler is asked to do. It returns HANDLED if it did, and CONDITION_NOT_HANDLED
   if not. If it returns an error, the program ends. */
enum {
    CONDITION_START = 0,
    CONDITION_STOP = 1,
    CONDITION_SIGNAL = 2,           /* deal with the error in "reason" */
    CONDITION_SIGNAL_PASSED_ON = 3, /* the same, but a module that this one called didn't */
    CONDITION_DIAGNOSE = 4,         /* report the error */
    CONDITION_DIAGNOSE_PASSED_ON = 5,
    CONDITION_DESCRIBE_FRAME = 6,  /* show this place, in a list of calls */
    CONDITION_DESCRIBE_MODULE = 7, /* show the module's variables */
    CONDITION_UNWIND = 8,          /* change "place" to where this procedure was called from */
    CONDITION_OTHER = 9,
};

enum {
    CONDITION_NOT_HANDLED = 0,
    CONDITION_HANDLED = 1,
};

/* The events. 10 and 11 are for the last two inside Panos. */
enum {
    EVENT_BUFFER_EMPTY = 0,
    EVENT_BUFFER_FULL = 1,
    EVENT_KEY = 2,
    EVENT_ADC = 3,
    EVENT_VSYNC = 4,
    EVENT_TIMER = 5,
    EVENT_ESCAPE = 6,
    EVENT_RS423 = 7,
    EVENT_NET = 8,
    EVENT_USER = 9,
    EVENT_LOST = 128,
    EVENT_OTHER = 255,
};

/* The status of an event. */
enum {
    EVENT_OFF = 0,
    EVENT_ON = 1,
    EVENT_SIGNALLED = 2,
};

/* What Handler_DeclareEventHandler does with the handlers that an event has already. */
enum {
    HANDLERS_ADD_LAST = 0,
    HANDLERS_ADD_FIRST = 1,
    HANDLERS_REPLACE = 2,
};

/* What Handler_ControlEventVariable does. */
enum {
    VARIABLE_SET = 0,     /* the event puts "value" in the variable */
    VARIABLE_COUNT = 1,   /* the event adds 1 to the variable */
    VARIABLE_UNSET = 2,   /* undoes VARIABLE_SET */
    VARIABLE_UNCOUNT = 3, /* undoes VARIABLE_COUNT */
    VARIABLE_TAKE = 4,    /* gets the count, and takes that many away from it */
};

/* Errors. (handler.c) */
result_t Handler_DeclareConditionHandler(address_t handler, uint32_t module);
result_t Handler_CallHandler(uint32_t request, uint32_t reason, struct environment *place,
                             struct environment *cause);

/* Events. (handler_events.c, handler_procedures.c, handler_variables.c) */
result_t Handler_DeclareEventHandler(address_t handler, uint32_t event, uint32_t action,
                                     uint32_t handle);
result_t Handler_RemoveEventHandler(address_t handler, uint32_t event, uint32_t handle);
result_t Handler_ControlEventVariable(uint32_t event, uint32_t action, address_t variable,
                                      uint32_t value);
result_t Handler_EventStatus(uint32_t event);
result_t Handler_SetEventStatus(uint32_t event, uint32_t status);

/* The same, but an error is signalled and not returned. (handler_signal.c) */
void Handler_XDeclareConditionHandler(address_t handler, uint32_t module);
void Handler_XDeclareEventHandler(address_t handler, uint32_t event, uint32_t action,
                                  uint32_t handle);
void Handler_XRemoveEventHandler(address_t handler, uint32_t event, uint32_t handle);
uint32_t Handler_XControlEventVariable(uint32_t event, uint32_t action, address_t variable,
                                       uint32_t value);
uint32_t Handler_XEventStatus(uint32_t event);
uint32_t Handler_XSetEventStatus(uint32_t event, uint32_t status);

/* For Panos itself. The names are ours, but PushEnvironment and PopEnvironment are from 0.12. */
void Handler_Start(void);
void Handler_Initialise(uint32_t event_stack_words);
result_t Handler_PushEnvironment(void);
void Handler_PopEnvironment(void);
void Handler_Signalled(result_t error, struct environment *cause);
void Handler_Abandon(result_t error);
bool Handler_EventHappened(uint32_t event);
void Handler_ServeEvents(struct environment *interrupted);

#endif
