/* Program: what a program can find out about itself, and how it stops. From Panos 1.40, module 37
   (11268 to 11333). The other files are:
     program_run.c     runs a program
     program_find.c    finds a program by its name, and runs it
     program_wants.c   what the user wants of every program, such as help
     program_signal.c  the X procedures */
#include "program.h"
#include "handler.h"

const struct program *program_running;

/* Ends the program. This doesn't return. Acorn: 11268 */
void Program_Stop(result_t result)
{
    static const char message[] = "Program.Stop fails";

    Handler_Abandon(result);
    Debug_Panic(message, sizeof message - 1);
}

/* Copies a text and returns its length, or returns 0 if it doesn't fit. Acorn: 1127F */
static uint32_t copy(const char *from, uint32_t length, char *to, uint32_t count)
{
    if (length > count) {
        return 0;
    }
    for (uint32_t i = 0; i < length; i++) {
        to[i] = from[i];
    }
    if (length < count) {
        to[length] = 0;
    }
    return length;
}

/* Gets what the user typed after the program's name. Acorn: 112DE */
uint32_t Program_Arguments(char *text, uint32_t count)
{
    return copy(program_running->arguments, program_running->arguments_length, text, count);
}

/* Acorn: 112FB */
uint32_t Program_Name(char *text, uint32_t count)
{
    return copy(program_running->name, program_running->name_length, text, count);
}

/* Gets the name of the file that the program came from. Acorn: 11318 */
uint32_t Program_FileName(char *text, uint32_t count)
{
    return copy(program_running->file_name, program_running->file_name_length, text, count);
}
