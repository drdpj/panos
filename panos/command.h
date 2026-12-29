/* Command: Panos's prompt, and command files. The names of the procedures are Acorn's.

   A line is a command and its arguments. A command that begins with a '.' is built in: ".help"
   lists those. Any other is the name of a program, or an alias: if there is a global string
   "Alias$name", that is put in its place. "<name>" in a line stands for a global string, or in a
   command file for an argument. A '~' at the end of a line joins the next one to it.

   In a command file each line begins with a '$'. The first can say what arguments the file has:

     $ .key Source/A/E-mod List/S

   Global strings change what happens. CLI$Prompt is the prompt, CLI$Path has the directories to
   find programs in, CLI$Echo says whether the lines of a command file are shown, and CLI$Stop which
   errors stop one. CLI$ResultCode is the result of the last command. */
#ifndef COMMAND_H
#define COMMAND_H

#include "panos.h"

/* Must be called before the others. */
void Command_Initialise(void);

/* Panos's own prompt. Opens the streams, obeys the file "!Panos" if there is one, and then obeys
   what the user types until ".quit". The name is ours. */
result_t Command_Main(void);

/* The first part of that: everything before the first prompt. */
void Command_Begin(void);

result_t Command_InterpretString(const char *line, uint32_t count);
result_t Command_InterpretCommands(void);

/* The same, but an error is signalled and not returned. */
result_t Command_XInterpretString(const char *line, uint32_t count);
result_t Command_XInterpretCommands(void);

#endif
