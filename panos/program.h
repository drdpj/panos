/* Program: running programs, and what a program can find out about itself. The names of the
   procedures are Acorn's.

   A program is given three texts: its own name, the name of the file that it came from, and what
   the user typed after its name. Its file can be a relocatable image, "prog-rif", which the Loader
   runs, or a command file, "prog-cmd", which Command obeys.

   In these, "ended" is for what the program ended with, which can be an error of its own. What the
   procedure returns is an error only if the program couldn't be run. */
#ifndef PROGRAM_H
#define PROGRAM_H

#include "file.h"

/* What is known about the program that is running. */
struct program {
    const char *name;
    uint32_t name_length;
    const char *file_name;
    uint32_t file_name_length;
    const char *arguments;
    uint32_t arguments_length;
};

/* Set by whatever runs the program, or null. The name is ours. Acorn: +18 in module 37's variables
 */
extern const struct program *program_running;

void Program_Initialise(void);

/* Run the program in a file. (program_run.c) */
result_t Program_RunFile(result_t *ended, const char *file, uint32_t file_count, const char *name,
                         uint32_t name_count, const char *arguments, uint32_t arguments_count);
result_t Program_ObeyFile(result_t *ended, const char *file, uint32_t file_count, const char *name,
                          uint32_t name_count, const char *arguments, uint32_t arguments_count);
result_t Program_Run(const char *file, uint32_t file_count, const char *arguments,
                     uint32_t arguments_count);
result_t Program_Obey(const char *file, uint32_t file_count, const char *arguments,
                      uint32_t arguments_count);

/* Call one procedure of a program. They always fail, as Acorn never wrote this part.
   (program_run.c) */
result_t Program_CallProcedure(result_t *ended, const char *file, uint32_t file_count,
                               const char *procedure, uint32_t procedure_count, const char *name,
                               uint32_t name_count, const char *arguments,
                               uint32_t arguments_count);
result_t Program_Call(const char *file, uint32_t file_count, const char *procedure,
                      uint32_t procedure_count, const char *arguments, uint32_t arguments_count);

/* Find a program, of either kind, in the directories of the path, and run it. (program_find.c) */
result_t Program_Execute(result_t *ended, const char *file, uint32_t file_count, const char *name,
                         uint32_t name_count, const char *arguments, uint32_t arguments_count);
result_t Program_CallRunOrObey(const char *name, uint32_t name_count, const char *file,
                               uint32_t file_count, const char *arguments,
                               uint32_t arguments_count);
result_t Program_Invoke(const char *name, uint32_t name_count, const char *arguments,
                        uint32_t arguments_count);
result_t Program_SetKnownCommandsPath(const char *path, uint32_t count);

/* About the program that is running. (program.c) */
void Program_Stop(result_t result);
uint32_t Program_Arguments(char *text, uint32_t count);
uint32_t Program_Name(char *text, uint32_t count);
uint32_t Program_FileName(char *text, uint32_t count);

/* What the user wants of every program. "error" is what DecodeInit returned. (program_wants.c) */
bool Program_HelpRequired(address_t arguments, result_t error);
bool Program_IdentifyRequired(address_t arguments, result_t error);
uint32_t Program_SwitchRequired(const char *name, uint32_t count, address_t arguments,
                                uint32_t otherwise);
uint32_t Program_VerbosityRequired(address_t arguments);
uint32_t Program_Verbosity(void);

/* The same as those above, but an error is signalled and not returned. (program_signal.c) */
result_t Program_XRunFile(const char *file, uint32_t file_count, const char *name,
                          uint32_t name_count, const char *arguments, uint32_t arguments_count);
result_t Program_XObeyFile(const char *file, uint32_t file_count, const char *name,
                           uint32_t name_count, const char *arguments, uint32_t arguments_count);
result_t Program_XCallProcedure(const char *file, uint32_t file_count, const char *procedure,
                                uint32_t procedure_count, const char *name, uint32_t name_count,
                                const char *arguments, uint32_t arguments_count);
result_t Program_XExecute(const char *file, uint32_t file_count, const char *name,
                          uint32_t name_count, const char *arguments, uint32_t arguments_count);
result_t Program_XCall(const char *file, uint32_t file_count, const char *procedure,
                       uint32_t procedure_count, const char *arguments, uint32_t arguments_count);
result_t Program_XRun(const char *file, uint32_t file_count, const char *arguments,
                      uint32_t arguments_count);
result_t Program_XObey(const char *file, uint32_t file_count, const char *arguments,
                       uint32_t arguments_count);
result_t Program_XCallRunOrObey(const char *name, uint32_t name_count, const char *file,
                                uint32_t file_count, const char *arguments,
                                uint32_t arguments_count);
result_t Program_XInvoke(const char *name, uint32_t name_count, const char *arguments,
                         uint32_t arguments_count);
void Program_XSetKnownCommandsPath(const char *path, uint32_t count);

#endif
