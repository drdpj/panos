/* What the files of Program share. The names are ours. */
#ifndef PROGRAM_PRIVATE_H
#define PROGRAM_PRIVATE_H

#include "program.h"

/* The errors of Program, which have FACILITY_CONTROL. */
enum {
    PROGRAM_NO_COMMANDS = 0, /* no path has been set */
    PROGRAM_NOT_FOUND = 2,
    PROGRAM_WRONG_FILE = 5, /* it is neither kind of program */
    PROGRAM_NO_CALLS = 6,   /* Program_CallProcedure doesn't work */
    PROGRAM_LONG_PATH = 8,
};

/* A text and the count of its array. */
struct program_text {
    const char *text;
    uint32_t count;
};

/* What to run, and what to tell it. */
struct program_request {
    struct program_text file;
    struct program_text name;
    struct program_text arguments;
    const struct file_information *information; /* about the file, or null if it isn't known */
};

/* Runs a program from its file. The Loader and Command each have one of these. */
typedef result_t (*program_action_t)(result_t *ended, const struct program_request *request);

/* Loader and Command. Acorn: 044F5, 11B3A, 045C2, 04612 */
result_t Loader_RunFile(result_t *ended, const struct program_request *request);
result_t Command_ObeyFile(result_t *ended, const struct program_request *request);
result_t Loader_PushEnvironment(void);
void Loader_PopEnvironment(void);

/* If a machine has programs of its own, this runs one, and returns true. The names are ours. */
extern bool (*loader_own_program)(result_t *ended, const struct program_request *request);
/* If it can run native code from a file, these say whether a file has some, and run it. */
extern bool (*loader_is_native)(const void *file, uint32_t length);
extern result_t (*loader_run_native)(result_t *ended, const void *file, uint32_t length,
                                     const struct program_request *request);

/* program_run.c */
result_t Program_Error(uint32_t code, const char *text, uint32_t count);
result_t Program_ThroughProgram(result_t error);
result_t Program_Perform(program_action_t action, result_t *ended,
                         const struct program_request *request);

#endif
