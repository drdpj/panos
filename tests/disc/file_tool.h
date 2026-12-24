/* What file_tool.c and stream_commands.c share. */
#ifndef FILE_TOOL_H
#define FILE_TOOL_H

#include "../../panos/panos.h"

enum {
    LINE_SIZE = 4096,
};

/* The first obeys "open". The second obeys the others, for the stream with this digit. */
result_t stream_open(char **part);
result_t stream_use(const char *command, char digit, const char *argument);

/* How much memory Panos has. (file_machine.c) */
enum {
    FILE_TOOL_MEMORY = 1024 * 1024,
};

#endif
