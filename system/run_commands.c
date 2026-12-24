/* The prompt's commands that run programs. prompt.c lists them. */
#include "../panos/program.h"
#include "prompt.h"

/* The argument is the name of a program, and perhaps a space and its arguments. What the program
   ends with is what this command ends with. */
void command_run(const char *argument)
{
    uint32_t end = 0;

    (void)String_FindS(argument, ' ', &end);
    result_t result =
        Program_Invoke(argument, end, argument + end, String_LengthS(argument + end) + 1);
    if (result != 0) {
        Program_Stop(result);
    }
}

/* Sets the directories to look in for programs. */
void command_set_path(const char *argument)
{
    Program_XSetKnownCommandsPath(argument, String_LengthS(argument) + 1);
}
