/* Panos's procedures for running programs, and what a program can find out about itself. link.h
 * explains these files. */
#include "link.h"
#include "../panos/command.h"
#include "../panos/program.h"
#include "../panos/random.h"

/* ---- Program ---- */

VALUE(call, Program_Call(P(0), a[1], P(2), a[3], P(4), a[5]))
VALUE(x_call, Program_XCall(P(0), a[1], P(2), a[3], P(4), a[5]))
VALUE(run, Program_Run(P(0), a[1], P(2), a[3]))
VALUE(x_run, Program_XRun(P(0), a[1], P(2), a[3]))
VALUE(obey, Program_Obey(P(0), a[1], P(2), a[3]))
VALUE(x_obey, Program_XObey(P(0), a[1], P(2), a[3]))
VALUE(invoke, Program_Invoke(P(0), a[1], P(2), a[3]))
VALUE(x_invoke, Program_XInvoke(P(0), a[1], P(2), a[3]))
VALUE(call_run_or_obey, Program_CallRunOrObey(P(0), a[1], P(2), a[3], P(4), a[5]))
VALUE(x_call_run_or_obey, Program_XCallRunOrObey(P(0), a[1], P(2), a[3], P(4), a[5]))
VALUE(call_procedure, Program_CallProcedure(P(0), P(1), a[2], P(3), a[4], P(5), a[6], P(7), a[8]))
VALUE(x_call_procedure, Program_XCallProcedure(P(0), a[1], P(2), a[3], P(4), a[5], P(6), a[7]))
VALUE(run_file, Program_RunFile(P(0), P(1), a[2], P(3), a[4], P(5), a[6]))
VALUE(x_run_file, Program_XRunFile(P(0), a[1], P(2), a[3], P(4), a[5]))
VALUE(obey_file, Program_ObeyFile(P(0), P(1), a[2], P(3), a[4], P(5), a[6]))
VALUE(x_obey_file, Program_XObeyFile(P(0), a[1], P(2), a[3], P(4), a[5]))
VALUE(execute, Program_Execute(P(0), P(1), a[2], P(3), a[4], P(5), a[6]))
VALUE(x_execute, Program_XExecute(P(0), a[1], P(2), a[3], P(4), a[5]))
VALUE(set_known_commands_path, Program_SetKnownCommandsPath(P(0), a[1]))
ACTION(x_set_known_commands_path, Program_XSetKnownCommandsPath(P(0), a[1]))
ACTION(stop, Program_Stop((int32_t)a[0]))
VALUE(name, Program_Name(P(0), a[1]))
VALUE(file_name, Program_FileName(P(0), a[1]))
VALUE(arguments, Program_Arguments(P(0), a[1]))
VALUE(verbosity, Program_Verbosity())
VALUE(identify_required, Program_IdentifyRequired(a[0], (int32_t)a[1]))
VALUE(help_required, Program_HelpRequired(a[0], (int32_t)a[1]))
VALUE(switch_required, Program_SwitchRequired(P(0), a[1], a[2], a[3]))
VALUE(verbosity_required, Program_VerbosityRequired(a[0]))

static const struct link_procedure program_procedures[] = {
    {"Call", {call, 6}, {x_call, 6}},
    {"Run", {run, 4}, {x_run, 4}},
    {"Obey", {obey, 4}, {x_obey, 4}},
    {"Invoke", {invoke, 4}, {x_invoke, 4}},
    {"CallRunOrObey", {call_run_or_obey, 6}, {x_call_run_or_obey, 6}},
    {"CallProcedure", {call_procedure, 9}, {x_call_procedure, 8}},
    {"RunFile", {run_file, 7}, {x_run_file, 6}},
    {"ObeyFile", {obey_file, 7}, {x_obey_file, 6}},
    {"Execute", {execute, 7}, {x_execute, 6}},
    {"SetKnownCommandsPath", {set_known_commands_path, 2}, {x_set_known_commands_path, 2}},
    {"Stop", {stop, 1}, {stop, 1}},
    {"Name", {name, 2}, {name, 2}},
    {"FileName", {file_name, 2}, {file_name, 2}},
    {"Arguments", {arguments, 2}, {arguments, 2}},
    {"Verbosity", {verbosity, 0}, {verbosity, 0}},
    {"IdentifyRequired", {identify_required, 2}, {identify_required, 2}},
    {"HelpRequired", {help_required, 2}, {help_required, 2}},
    {"SwitchRequired", {switch_required, 4}, {switch_required, 4}},
    {"VerbosityRequired", {verbosity_required, 1}, {verbosity_required, 1}},
};

/* ---- Command ---- */

VALUE(interpret_string, Command_InterpretString(P(0), a[1]))
VALUE(x_interpret_string, Command_XInterpretString(P(0), a[1]))
VALUE(interpret_commands, Command_InterpretCommands())
VALUE(x_interpret_commands, Command_XInterpretCommands())

static const struct link_procedure command_procedures[] = {
    {"InterpretString", {interpret_string, 2}, {x_interpret_string, 2}},
    {"InterpretCommands", {interpret_commands, 0}, {x_interpret_commands, 0}},
};

/* ---- Random ---- */

VALUE(random, Random_Random())
ACTION(set_random_seed, Random_SetRandomSeed(a[0]))

static const struct link_procedure random_procedures[] = {
    {"Random", {random, 0}, {random, 0}},
    {"SetRandomSeed", {set_random_seed, 1}, {set_random_seed, 1}},
};

static const struct link_module modules[] = {
    LINK_MODULE("Program", program_procedures),
    LINK_MODULE("Command", command_procedures),
    LINK_MODULE("Random", random_procedures),
};

const struct link_file link_program = LINK_FILE(modules);
