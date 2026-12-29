/* What prompt.c and commands.c share. */
#ifndef PROMPT_H
#define PROMPT_H

#include "../panos/io.h"

struct prompt_command {
    const char *name;
    void (*procedure)(const char *argument);
    bool wants_argument; /* if not, what follows its name is given with the space in front, or empty
                          */
};

/* prompt.c */
/* Adds commands that another system has. They are found before those here with the same names. */
void prompt_add_commands(const struct prompt_command *more, uint32_t count);
const struct prompt_command *prompt_command(uint32_t number);
const struct prompt_command *prompt_find(const char *name, uint32_t count);
void prompt_put(const char *s);
void prompt_put_number(uint32_t number, uint32_t base);
void prompt_put_error(result_t error);
void prompt_open_console(stream_t old_stream);

/* commands.c. prompt.c says what each of them does. */
void command_show_number(const char *argument);
void command_allocate(const char *argument);
void command_give_back(const char *argument);
void command_describe_store(const char *argument);
void command_join(const char *argument);
void command_show_keys(const char *argument);
void command_write_vdu(const char *argument);
void command_show_window(const char *argument);
void command_show_device(const char *argument);
void command_type_stream(const char *argument);
void command_set_string(const char *argument);
void command_unset_string(const char *argument);
void command_show_string(const char *argument);
void command_show_strings(const char *argument);
void command_clock(const char *argument);

/* error_commands.c */
void command_signal(const char *argument);
void command_catch(const char *argument);
void command_crash(const char *argument);
void command_watch(const char *argument);

/* run_commands.c */
void command_run(const char *argument);
void command_set_path(const char *argument);

/* argument_commands.c */
void command_args(const char *argument);
void command_echo(const char *argument);

/* disc_commands.c */
void command_discs(const char *argument);
void command_choose_directory(const char *argument);
void command_dir(const char *argument);
void command_show_file(const char *argument);
void command_save(const char *argument);
void command_append(const char *argument);
void command_copy(const char *argument);
void command_rename(const char *argument);
void command_delete(const char *argument);
void command_make_directory(const char *argument);

/* native_commands.c */
void command_native(const char *argument);
void command_back_end(const char *argument);
void command_link(const char *argument);

#endif
