/* Makes the recorded calls of Program and Random. calls.h explains them. The programs do nothing:
   they only record what they are given. program_original.py has the same. */
#include "../panos/program_private.h"
#include "../panos/random.h"
#include "calls.h"

/* What comes of running a program, or of what the Loader does before it. */
static struct {
    result_t result;
    result_t ended;
    result_t event; /* that happens in the program, or 0 */
    result_t loader;
} outcome;

/* Sets that. Returns false if the recording isn't about this. */
bool calls_set_program(const struct call *call)
{
    const uint32_t *a = call->arguments;

    switch (call->procedure) {
    case P_START:
        outcome.result = 0;
        outcome.ended = 0;
        outcome.event = 0;
        outcome.loader = 0;
        return true;
    case P_ACTION:
        outcome.result = (result_t)a[0];
        outcome.ended = (result_t)a[1];
        outcome.event = (result_t)a[2];
        return true;
    case P_LOADER:
        outcome.loader = (result_t)a[0];
        return true;
    default:
        return false;
    }
}

/* ---- The programs ---- */

static void record_text(const char *text, uint32_t count)
{
    uint32_t length = String_LengthC(text, count);

    for (uint32_t i = 0; i < length; i++) {
        calls_write((uint8_t)text[i]);
    }
    calls_write('|');
}

static void record_word(uint32_t word)
{
    for (int i = 0; i < 4; i++) {
        calls_write((uint8_t)(word >> (8 * i)));
    }
}

static result_t act(char kind, result_t *ended, const struct program_request *request)
{
    const struct program *program = program_running;

    calls_write((uint8_t)kind);
    record_text(request->file.text, request->file.count);
    record_text(request->name.text, request->name.count);
    record_text(request->arguments.text, request->arguments.count);
    if (request->information) {
        record_word(request->information->load);
        record_word(request->information->execute);
        record_word(request->information->length);
        record_word(request->information->attributes);
    }
    record_text(program->name, program->name_length);
    record_text(program->file_name, program->file_name_length);
    record_text(program->arguments, program->arguments_length);
    record_word(Random_Random());
    if (outcome.event != 0) {
        handler_event_waiting = 1;
        handler_event_error = outcome.event;
    }
    if (outcome.result >= 0) {
        *ended = outcome.ended;
    }
    return outcome.result;
}

result_t calls_run_image(result_t *ended, const struct program_request *request)
{
    return act('G', ended, request);
}

result_t calls_obey_file(result_t *ended, const struct program_request *request)
{
    return act('O', ended, request);
}

result_t calls_push_loader(void)
{
    calls_write('l');
    return outcome.loader;
}

void calls_pop_loader(void)
{
    calls_write('p');
}

/* Those that return errors. */
/* NOLINTNEXTLINE(readability-function-size): it is a table */
static bool call_program(const struct call *call, uint32_t *result)
{
    const uint32_t *a = call->arguments;

    switch (call->procedure) {
    case P_Program_Initialise:
        Program_Initialise();
        break;
    case P_Program_RunFile:
        *result =
            (uint32_t)Program_RunFile(AT(a[0]), AT(a[1]), a[2], AT(a[3]), a[4], AT(a[5]), a[6]);
        break;
    case P_Program_ObeyFile:
        *result =
            (uint32_t)Program_ObeyFile(AT(a[0]), AT(a[1]), a[2], AT(a[3]), a[4], AT(a[5]), a[6]);
        break;
    case P_Program_CallProcedure:
        *result = (uint32_t)Program_CallProcedure(AT(a[0]), AT(a[1]), a[2], AT(a[3]), a[4],
                                                  AT(a[5]), a[6], AT(a[7]), a[8]);
        break;
    case P_Program_Call:
        *result = (uint32_t)Program_Call(AT(a[0]), a[1], AT(a[2]), a[3], AT(a[4]), a[5]);
        break;
    case P_Program_Run:
        *result = (uint32_t)Program_Run(AT(a[0]), a[1], AT(a[2]), a[3]);
        break;
    case P_Program_Obey:
        *result = (uint32_t)Program_Obey(AT(a[0]), a[1], AT(a[2]), a[3]);
        break;
    case P_Program_Execute:
        *result =
            (uint32_t)Program_Execute(AT(a[0]), AT(a[1]), a[2], AT(a[3]), a[4], AT(a[5]), a[6]);
        break;
    case P_Program_CallRunOrObey:
        *result = (uint32_t)Program_CallRunOrObey(AT(a[0]), a[1], AT(a[2]), a[3], AT(a[4]), a[5]);
        break;
    case P_Program_Invoke:
        *result = (uint32_t)Program_Invoke(AT(a[0]), a[1], AT(a[2]), a[3]);
        break;
    case P_Program_SetKnownCommandsPath:
        *result = (uint32_t)Program_SetKnownCommandsPath(AT(a[0]), a[1]);
        break;
    case P_Program_Name:
        *result = Program_Name(AT(a[0]), a[1]);
        break;
    case P_Random_Initialise:
        Random_Initialise();
        break;
    case P_Random_Random:
        *result = Random_Random();
        break;
    case P_Random_SetRandomSeed:
        Random_SetRandomSeed(a[0]);
        break;
    default:
        return false;
    }
    return true;
}

/* Those that signal errors. */
/* NOLINTNEXTLINE(readability-function-size): it is a table */
static bool call_program_signal(const struct call *call, uint32_t *result)
{
    const uint32_t *a = call->arguments;

    switch (call->procedure) {
    case P_Program_XRunFile:
        *result = (uint32_t)Program_XRunFile(AT(a[0]), a[1], AT(a[2]), a[3], AT(a[4]), a[5]);
        break;
    case P_Program_XObeyFile:
        *result = (uint32_t)Program_XObeyFile(AT(a[0]), a[1], AT(a[2]), a[3], AT(a[4]), a[5]);
        break;
    case P_Program_XCallProcedure:
        *result = (uint32_t)Program_XCallProcedure(AT(a[0]), a[1], AT(a[2]), a[3], AT(a[4]), a[5],
                                                   AT(a[6]), a[7]);
        break;
    case P_Program_XCall:
        *result = (uint32_t)Program_XCall(AT(a[0]), a[1], AT(a[2]), a[3], AT(a[4]), a[5]);
        break;
    case P_Program_XRun:
        *result = (uint32_t)Program_XRun(AT(a[0]), a[1], AT(a[2]), a[3]);
        break;
    case P_Program_XObey:
        *result = (uint32_t)Program_XObey(AT(a[0]), a[1], AT(a[2]), a[3]);
        break;
    case P_Program_XExecute:
        *result = (uint32_t)Program_XExecute(AT(a[0]), a[1], AT(a[2]), a[3], AT(a[4]), a[5]);
        break;
    case P_Program_XCallRunOrObey:
        *result = (uint32_t)Program_XCallRunOrObey(AT(a[0]), a[1], AT(a[2]), a[3], AT(a[4]), a[5]);
        break;
    case P_Program_XInvoke:
        *result = (uint32_t)Program_XInvoke(AT(a[0]), a[1], AT(a[2]), a[3]);
        break;
    case P_Program_XSetKnownCommandsPath:
        Program_XSetKnownCommandsPath(AT(a[0]), a[1]);
        break;
    default:
        return false;
    }
    return true;
}

bool calls_program(const struct call *call, uint32_t *result)
{
    return call_program(call, result) || call_program_signal(call, result);
}
