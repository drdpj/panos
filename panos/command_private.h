/* What the files of Command share. The names are ours. */
#ifndef COMMAND_PRIVATE_H
#define COMMAND_PRIVATE_H

#include "command.h"
#include "file.h"

enum {
    FACILITY_COMMAND = 17,
};

/* The errors of Command. */
enum {
    COMMAND_NO_DOLLAR = 1, /* a line of a command file doesn't begin with '$' */
    COMMAND_ALIAS_TOO_DEEP = 2,
    COMMAND_ALIAS_NO_TILDE = 3,
    COMMAND_NAME_TOO_LONG = 4,
    COMMAND_NOT_BUILT_IN = 5,
};

enum {
    LINE_COUNT = 255,        /* the longest line */
    COMMAND_NAME_COUNT = 51, /* and the longest name of a command, with a zero byte */
    LONGEST_COMMAND_NAME = 50,
};

/* What is being obeyed now. */
struct command_state {
    bool interactive;    /* the user is typing, and it isn't a command file */
    bool finished;       /* there are no more lines to obey */
    result_t result;     /* of the line that is being obeyed */
    address_t arguments; /* those of the command file, from DecodeArg, or NIL */
};

extern struct command_state command_state;

/* ---- command_report.c: writing to the error stream ---- */

void Command_Put(const char *text, uint32_t count);
void Command_PutLine(const char *text, uint32_t count);
bool Command_Ok(void);
void Command_Check(result_t result);
void Command_CheckQuietly(result_t result);
result_t Command_Error(uint32_t code, const char *text, uint32_t count);
void Command_SetResultCode(result_t result);

/* For text that is in the program. */
#define COMMAND_PUT(text)      Command_Put(text, sizeof(text) - 1)
#define COMMAND_PUT_LINE(text) Command_PutLine(text, sizeof(text) - 1)

/* ---- command_line.c: lines ---- */

result_t Command_ReadLine(char *line, uint32_t count);
bool Command_TakeWord(const char *word, bool take_spaces, char *line, uint32_t count);
bool Command_Divide(const char *line, uint32_t count, char *name, uint32_t name_count,
                    char *arguments, uint32_t arguments_count);

/* ---- command_file.c ---- */

bool Command_IsShown(void);
bool Command_IsStoppedBy(result_t result);

/* ---- command_alias.c ---- */

result_t Command_ExpandAliases(char *name, uint32_t name_count, char *arguments, uint32_t count);

/* ---- The built-in commands. Each is given its arguments ---- */

bool Command_Decode(address_t *decoded, const char *keys, const char *arguments, uint32_t count);
bool Command_GetArgument(char *value, uint32_t value_count, const char *name, address_t decoded);

void Command_BuiltIn(const char *name, uint32_t name_count, const char *arguments, uint32_t count);
/* command_settings.c */
void Command_Set(const char *arguments, uint32_t count);
void Command_Delete(const char *arguments, uint32_t count);
void Command_SetDirectory(const char *arguments, uint32_t count);
void Command_ShowDirectory(const char *arguments, uint32_t count);
void Command_SetPath(const char *arguments, uint32_t count);
void Command_UsePath(const char *arguments, uint32_t count);
void Command_ForgetDebug(void);                            /* command_built_in.c */
void Command_Echo(const char *arguments, uint32_t count);  /* command_echo.c */
void Command_Cache(const char *arguments, uint32_t count); /* command_cache.c */

#endif
