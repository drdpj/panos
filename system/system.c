/* Starts Panos. If the machine's options have "tests", runs those first, or only some of them if
   they have "share1" too. If they have "prompt", starts the small prompt in prompt.c and not
   Panos's own. */
#include "../io/io_processor.h"
#include "../io/io_screen.h"
#include "../panos/command.h"
#include "../panos/port_devices.h"
#include "../panos/program_private.h"
#include "../panos/random.h"
#include "../panos/store_device.h"
#include "../programs/running.h"
#include "../tests/tests.h"
#include "programs.h"
#include "system.h"

enum {
    KILOBYTE = 1024,
    MEGABYTE = 1024 * KILOBYTE,
    MODULES_START = 4 * KILOBYTE,
    MODULES_END = 64 * KILOBYTE,
    HEAP_START = MEGABYTE,
    STACK_TOP = (16 * MEGABYTE) - 256,
    GLOBAL_STRINGS_SIZE = 4 * KILOBYTE,
};

static void put(const char *s)
{
    for (; *s; s++) {
        Console_Put((uint8_t)*s);
    }
}

static void put_greeting(const char *rest)
{
    put("Panos 1.40 in C, on ");
    put(hardware_name);
    put(rest);
}

/* Do the options contain a word? */
static bool was_asked_for(const char *options, const char *word)
{
    uint32_t length = String_LengthS(word);
    uint32_t start = 0;
    for (; String_FindS(options, word[0], &start); start++) {
        if (String_LengthS(options + start) >= length &&
            String_EqualCC(options + start, length, word, length)) {
            return true;
        }
    }
    return false;
}

/* Which tests to run: "share1" and so on, or all of them. */
static uint32_t share_asked_for(const char *options)
{
    char word[] = "share?";

    for (uint32_t share = 1; share <= SHARE_COUNT; share++) {
        word[sizeof word - 2] = (char)('0' + share);
        if (was_asked_for(options, word)) {
            return share;
        }
    }
    return EVERY_SHARE;
}

/* Gives Panos its 16 MB, which is all that programs in 32016 code can reach. The heap begins after
   the first megabyte, as a PC uses some of that. It grows up, and the stack of programs grows down
   to it. Module tables must be in the first 64 KB, but not at 0, as that means nothing. */
static void start_store(void)
{
    running_set_stack(STACK_TOP);
    Store_Initialise(MODULES_START, MODULES_END, HEAP_START, STACK_TOP);
}

/* Runs Panos's own prompt, again and again. If there is no "!Panos" to say where programs are, they
   are in the working directory and in the kernel. */
_Noreturn static void start_panos(void)
{
    static const char name[] = "CLI$Path";
    static const char path[] = "@,pc:";

    put_greeting("\n");
    put("Type .help for its own commands, and pc:dir pc: for the programs in the kernel\n\n");
    (void)GlobalString_SetGlobalString(name, sizeof name - 1, path, sizeof path - 1);
    (void)Program_SetKnownCommandsPath(path, sizeof path - 1);
    for (;;) {
        Command_Initialise();
        (void)Command_Main();
    }
}

_Noreturn void system_start(const char *options)
{
    io_start();
    io_vdu_start();
    /* The options may be in memory that Panos gets, so read them first. */
    const bool small_prompt = was_asked_for(options, "prompt");
    if (was_asked_for(options, "tests")) {
        hardware_end_tests(run_tests(put, share_asked_for(options)));
    }
    Error_Initialise();
    start_store();
    IO_Initialise();
    Error_LoadTexts();
    GlobalString_Initialise(GLOBAL_STRINGS_SIZE);
    programs_start();
    Random_Initialise();
    Program_Initialise();
    /* An error is reported with the modules of the program, so there must be room for some. */
    (void)Loader_PushEnvironment();
    pc_device_start();
    (void)StoreDevice_Start();
    Ports_Start();
    clock_start();
    discs_start();
    Device_ResetConsole();
    if (small_prompt) {
        put_greeting(": the small prompt\n");
        put("Type a number, such as 1986 or 16_7C2\n\n");
        prompt_run();
    }
    start_panos();
}
