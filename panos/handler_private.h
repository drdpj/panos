/* What the files of Handler share. The names are ours. */
#ifndef HANDLER_PRIVATE_H
#define HANDLER_PRIVATE_H

#include "handler.h"

/* The errors of errors, which belong to facility 7. */
enum {
    HANDLER_IN_HANDLER = 2, /* an error while another was being dealt with */
    HANDLER_IN_EVENT = 3,   /* or while an event was */
    HANDLER_BAD_MODULE = 4,
};

/* The errors of events, which belong to facility 8. */
enum {
    EVENT_BAD_NUMBER = 0,
    EVENT_BAD_ACTION = 1,
    EVENT_NO_HANDLER = 2,
    EVENT_FATAL = 3, /* the event itself, signalled as an error */
    EVENT_BAD_STATUS = 4,
    EVENT_BAD_ADDRESS = 5,
    EVENT_NO_VARIABLE = 6,
    EVENT_TOO_MANY_VARIABLES = 7,
};

enum {
    EVENT_COUNT = 12,
};

/* A procedure that is called for an event. Those of one event are in a circle. */
struct event_handler {
    address_t handler;
    uint32_t handle; /* a number from the program, which the procedure is given */
    address_t next;
};

/* What a program wants done for an event. An address that isn't used is that of handler_unused, so
   that there is always something there. */
struct event {
    address_t last;     /* handler, or NIL. The first is the next after it */
    address_t count[2]; /* where to count the event */

    struct {
        address_t address;
        uint32_t value;
    } set[2]; /* the variables to set */
};

/* The events of one program, and what called it. */
struct event_frame {
    address_t previous;
    uint32_t enabled;   /* kept here while another program runs, */
    uint32_t signalled; /* with a bit for each event */
    struct event events[EVENT_COUNT];
};

/* handler.c */
result_t Handler_Error(uint32_t code);

/* handler_events.c */
extern uint32_t handler_unused;
extern struct event_frame handler_first_frame;
extern bool handler_in_event; /* an event handler is running */
result_t Handler_EventError(uint32_t code);
result_t Handler_WaitingEventError(void);
result_t Handler_EventNumber(uint32_t *number, uint32_t event);
struct event_frame *Handler_Frame(void);
struct event *Handler_Event(uint32_t number);
bool Handler_HasEvent(uint32_t events, uint32_t number);
void Handler_KeepEvent(uint32_t number);
result_t Handler_ThroughHandler(result_t error);
void Handler_InitialiseEvents(uint32_t stack_words);
result_t Handler_PushEvents(void);
void Handler_PopEvents(void);

/* handler_modules.c */
address_t Handler_ConditionHandlerOf(const struct environment *place);
address_t *Handler_ModuleDescribed(const struct module *module);
void Handler_ForgetDescribed(void);
void Handler_DescribeFrame(uint32_t depth, const struct environment *place);

/* handler_report.c */
bool Handler_Report(result_t error, const struct environment *cause);

/* error_output.c */
bool ErrorOutput_Start(void);
void ErrorOutput_Char(char c);
void ErrorOutput_Text(const char *text, uint32_t count);
void ErrorOutput_Hex(uint32_t number, uint32_t digits);
void ErrorOutput_Number(uint32_t number, uint32_t digits);
void ErrorOutput_Line(void);

/* Writes text that is in the program, without its zero byte. */
#define ERROR_OUTPUT(text) ErrorOutput_Text(text, sizeof(text) - 1)

#endif
