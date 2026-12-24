/* Panos's procedures for errors and events, for giving names to things, and for reaching the
   machine. link.h explains these files. */
#include "link.h"
#include "../panos/bbc.h"
#include "../panos/dump.h"
#include "../panos/loader.h"
#include "running_private.h"

/* ---- Handler ---- */

/* The module that called. Its number is on the stack, after the return address. */
static uint32_t calling_module(void)
{
    return cpu_load(&running_cpu, running_cpu.sp + 4) & 0xFFFF;
}

ACTION(signal, running_signal((result_t)a[0], a[1]))
VALUE(call_handler, Handler_CallHandler(a[0], a[1], P(2), P(3)))
VALUE(declare_condition_handler, Handler_DeclareConditionHandler(a[0], calling_module()))
ACTION(x_declare_condition_handler, Handler_XDeclareConditionHandler(a[0], calling_module()))
VALUE(declare_event_handler, Handler_DeclareEventHandler(a[0], a[1], a[2], a[3]))
ACTION(x_declare_event_handler, Handler_XDeclareEventHandler(a[0], a[1], a[2], a[3]))
VALUE(remove_event_handler, Handler_RemoveEventHandler(a[0], a[1], a[2]))
ACTION(x_remove_event_handler, Handler_XRemoveEventHandler(a[0], a[1], a[2]))
VALUE(event_status, Handler_EventStatus(a[0]))
VALUE(x_event_status, Handler_XEventStatus(a[0]))
VALUE(set_event_status, Handler_SetEventStatus(a[0], a[1]))
VALUE(x_set_event_status, Handler_XSetEventStatus(a[0], a[1]))
VALUE(control_event_variable, Handler_ControlEventVariable(a[0], a[1], a[2], a[3]))
VALUE(x_control_event_variable, Handler_XControlEventVariable(a[0], a[1], a[2], a[3]))

static const struct link_procedure handler_procedures[] = {
    {"Signal", {signal, 2}, {signal, 2}},
    {"CallHandler", {call_handler, 4}, {call_handler, 4}},
    {"DeclareConditionHandler", {declare_condition_handler, 1}, {x_declare_condition_handler, 1}},
    {"DeclareEventHandler", {declare_event_handler, 4}, {x_declare_event_handler, 4}},
    {"RemoveEventHandler", {remove_event_handler, 3}, {x_remove_event_handler, 3}},
    {"EventStatus", {event_status, 1}, {x_event_status, 1}},
    {"SetEventStatus", {set_event_status, 2}, {x_set_event_status, 2}},
    {"ControlEventVariable", {control_event_variable, 4}, {x_control_event_variable, 4}},
};

/* ---- Loader ---- */

VALUE(declare_data, Loader_DeclareData(P(0), a[1], P(2), a[3], a[4]))
ACTION(x_declare_data, Loader_XDeclareData(P(0), a[1], P(2), a[3], a[4]))
VALUE(declare_proc, Loader_DeclareProc(P(0), a[1], P(2), a[3], a[4], a[5]))
ACTION(x_declare_proc, Loader_XDeclareProc(P(0), a[1], P(2), a[3], a[4], a[5]))

static const struct link_procedure loader_procedures[] = {
    {"DeclareData", {declare_data, 5}, {x_declare_data, 5}},
    {"DeclareProc", {declare_proc, 6}, {x_declare_proc, 6}},
};

/* ---- BBC ---- */

VALUE(os_byte, BBC_OSByte(P(0), P(1), P(2), a[3], a[4], a[5]))
VALUE(x_os_byte, BBC_XOSByte(P(0), P(1), a[2], a[3], a[4]))
VALUE(os_word, BBC_OSWord(a[0], P(1)))
ACTION(x_os_word, BBC_XOSWord(a[0], P(1)))
VALUE(os_file, BBC_OSFile(a[0], P(1), a[2], P(3)))
VALUE(x_os_file, BBC_XOSFile(a[0], P(1), a[2], P(3)))

static const struct link_procedure bbc_procedures[] = {
    {"OSByte", {os_byte, 6}, {x_os_byte, 5}},
    {"OSWord", {os_word, 2}, {x_os_word, 2}},
    {"OSFile", {os_file, 4}, {x_os_file, 4}},
};

/* ---- Dump ---- */

VALUE(dump, Dump_Dump(P(0), a[1], a[2], a[3]))
ACTION(x_dump, Dump_XDump(P(0), a[1], a[2], a[3]))

static const struct link_procedure dump_procedures[] = {
    {"Dump", {dump, 4}, {x_dump, 4}},
};

/* ---- All of them ---- */

static const struct link_module modules[] = {
    LINK_MODULE("Handler", handler_procedures),
    LINK_MODULE("Loader", loader_procedures),
    LINK_MODULE("BBC", bbc_procedures),
    LINK_MODULE("Dump", dump_procedures),
};

const struct link_file link_system = LINK_FILE(modules);
