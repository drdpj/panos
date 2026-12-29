/* A small prompt for trying out the modules that are converted. It isn't part of Panos, whose own
   prompt is in panos/command.c. The kernel starts this one if its command line has "prompt". The
   commands are also programs for Panos's prompt: pc_device.c says how.

   It reads and writes with IO, through a stream on "tt:". Each command runs as a program. An error
   that it signals ends it, and so does Escape. A number is shown in three bases.

   The commands are:
     allocate N    allocate N bytes from the heap
     free N        give back the block at address N
     store         describe the heap
     join TEXT     add the text to the end of all the text so far
     keys          show the code of each key, until Return
     vdu N N ...   write these bytes to the VDU drivers
     window        show the last row and column of the text window
     device NAME   show the type of a device: its flags, columns and rows
     type NAME     read a stream, such as kb: or a file, until its end, and write what it has
     set NAME TEXT set a global string, such as Context$me tt:
     unset NAME    delete a global string
     show NAME     show the value of a global string
     strings       show all the global strings
     clock         show the time
     clock TIME    set the time, such as 16 May 84 20:54:19
     signal N      signal an error, such as 16_F0303E05, that nothing deals with
     catch N       the same, with a condition handler that deals with it
     crash         divide by zero
     watch         show the events for keys, until Return
     run NAME TEXT find a program in the directories of the path, and run it with these arguments
     path NAMES    set those directories, such as @,$.Lib
     args KEYS ; TEXT
                   show the arguments that a program with this key string would get from the text,
                   such as: args Source/A/E-mod Lines/C[66] LISt/S ; hello -lis
     echo TEXT     show the text, with a global string in place of each <name>
     discs         show the discs, in the order of their drives
     cd DIRECTORY  choose the working directory, such as host:$ or adfs::1.$.Src
     dir           list the working directory
     dir NAME      list another, or the files that match a pattern, such as *-mod or $...a
     cat FILE      show a file, such as $.!Panos, by loading all of it
     save FILE TEXT
     append FILE TEXT
                   add a line to the end of a file that is there, through a stream
     copy FILE FILE
                   the names can be patterns, such as *-old and *-new
     rename FILE FILE
     delete FILE
     mkdir DIRECTORY
     native        have cc, pascal and link make native programs. "native off" is the opposite
     backend, nlink
                   the back end and the linker for that */
#include "prompt.h"
#include "programs.h"

/* ---- Writing ---- */

void prompt_put(const char *s)
{
    for (; *s; s++) {
        IO_WriteByte((uint8_t)*s);
    }
}

/* Writes a number and two spaces. */
void prompt_put_number(uint32_t number, uint32_t base)
{
    char s[40];
    uint32_t length;

    if (Convert_CardinalToString(s, sizeof s, &length, number, base) >= 0) {
        prompt_put(s);
    }
    prompt_put("  ");
}

/* Writes an error as "IO: No stream selected  16_F0303E01". If an event has ended the command, that
   is shown afterwards, and not this. */
void prompt_put_error(result_t error)
{
    char facility[20];
    char interface[20];
    char message[160];
    uint32_t length;

    if (handler_event_waiting != 0) {
        return;
    }
    Error_XGetErrorMessage(facility, sizeof facility, interface, sizeof interface, &length, message,
                           sizeof message - 1, &length, error);
    message[sizeof message - 1] = 0; /* a message that fills the array doesn't end with one */
    prompt_put(facility);
    prompt_put(": ");
    prompt_put(message);
    prompt_put("  ");
    prompt_put_number((uint32_t)error, 16);
    prompt_put("\n");
}

static const struct prompt_command commands[] = {
    {"allocate", command_allocate, true},
    {"free", command_give_back, true},
    {"store", command_describe_store, false},
    {"join", command_join, true},
    {"keys", command_show_keys, false},
    {"vdu", command_write_vdu, true},
    {"window", command_show_window, false},
    {"device", command_show_device, true},
    {"type", command_type_stream, true},
    {"set", command_set_string, true},
    {"unset", command_unset_string, true},
    {"show", command_show_string, true},
    {"strings", command_show_strings, false},
    {"clock", command_clock, false},
    {"signal", command_signal, true},
    {"catch", command_catch, true},
    {"crash", command_crash, false},
    {"watch", command_watch, false},
    {"run", command_run, true},
    {"path", command_set_path, true},
    {"args", command_args, true},
    {"echo", command_echo, true},
    {"discs", command_discs, false},
    {"cd", command_choose_directory, false},
    {"dir", command_dir, false},
    {"cat", command_show_file, true},
    {"save", command_save, true},
    {"append", command_append, true},
    {"copy", command_copy, true},
    {"rename", command_rename, true},
    {"delete", command_delete, true},
    {"mkdir", command_make_directory, true},
    {"native", command_native, false},
    {"backend", command_back_end, true},
    {"nlink", command_link, true},
};

static const struct prompt_command *added;
static uint32_t added_count;

void prompt_add_commands(const struct prompt_command *more, uint32_t count)
{
    added = more;
    added_count = count;
}

/* ---- The prompt ---- */

static stream_t console;

/* A program's streams are closed when it ends, and that can be the console. */
static void use_console(void)
{
    if (IO_SelectUpdate(console) < 0) {
        console = IO_XFindUpdate("tt:", 4);
    }
    IO_XSelectUpdate(console);
    IO_XSetControlStream(console);
    IO_XSetErrorStream(console);
}

/* Selects a new stream on the console, and closes the one before. */
void prompt_open_console(stream_t old_stream)
{
    console = IO_XFindUpdate("tt:", 4);
    if (old_stream != NIL) {
        IO_XCloseStream(old_stream);
    }
    use_console();
}

/* Returns a command by its number, or null after the last one. */
const struct prompt_command *prompt_command(uint32_t number)
{
    if (number < added_count) {
        return &added[number];
    }
    number -= added_count;
    return number < sizeof commands / sizeof *commands ? &commands[number] : 0;
}

/* Finds a command by its name. */
const struct prompt_command *prompt_find(const char *name, uint32_t count)
{
    for (uint32_t i = 0; prompt_command(i); i++) {
        const struct prompt_command *command = prompt_command(i);

        if (String_EqualNoCaseCC(command->name, String_LengthS(command->name), name, count)) {
            return command;
        }
    }
    return 0;
}

/* Runs a command, and returns what it ended with. */
static result_t run(void (*procedure)(const char *argument), const char *argument)
{
    result_t result = programs_run(procedure, argument);

    /* A command can choose other streams, as with "-output null:". */
    use_console();
    return result;
}

/* Obeys a line, and returns what the command ended with. */
static result_t obey(const char *line)
{
    uint32_t end = 0;

    (void)String_FindS(line, ' ', &end);
    const struct prompt_command *command = prompt_find(line, end);
    if (!command || (command->wants_argument && line[end] == 0)) {
        return run(command_show_number, line);
    }
    return run(command->procedure, line + end + (command->wants_argument ? 1 : 0));
}

/* Shows what a command ended with. An error that still has some information hasn't been reported by
   Handler, so it is shown. A number that isn't negative is from the command itself. */
static void show_result(result_t result)
{
    if (result > 0) {
        prompt_put("The command ended with ");
        prompt_put_number((uint32_t)result, 10);
        prompt_put("\n");
    } else if (((uint32_t)result & 0x70000000) != 0) {
        prompt_put_error(result);
    }
}

/* Reads a line. A character that doesn't fit is lost. Returns an error for Escape and Ctrl-D. */
static result_t read_line(char *line, uint32_t size)
{
    uint32_t length = 0;
    result_t c = IO_ReadByte();

    while (c >= 0 && c != '\n') {
        if (length < size - 1) {
            line[length] = (char)c;
            length++;
        }
        c = IO_ReadByte();
    }
    line[length] = 0;
    return c;
}

/* Reads and obeys lines for ever. */
void prompt_run(void)
{
    char line[256];

    prompt_open_console(NIL);
    for (;;) {
        prompt_put("-> ");
        result_t result = read_line(line, sizeof line);
        if (result < 0) {
            /* Nothing more can be read from a stream after an error, or after its end. */
            prompt_open_console(IO_XInputStream());
        }
        if (result == PANOS_ERROR(FACILITY_IO, IO_ESCAPE)) {
            prompt_put("\nEscape\n");
        } else if (result < 0) {
            prompt_put("\nEnd of file\n");
        } else if (line[0]) {
            show_result(obey(line));
        }
    }
}
