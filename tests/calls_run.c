/* Runs the recorded sessions of calls, and compares what the C does with what Acorn's code did.
   calls.h explains the recordings. */
#include "calls.h"
#include "script.h"

static const struct call_set *set;
static address_t stack_pointer;

static const struct call *call;
static bool wrong;
static uint32_t written;
static uint32_t result;
static uint32_t signal_arguments;

/* A call can end without returning. Then it goes back to make_call from here. The compiler's own
   setjmp needs no C library. */
static void *way_out[5];
static enum ending ending;

/* ---- The script ---- */

static void leave(enum ending how)
{
    ending = how;
    __builtin_longjmp(way_out, 1);
}

void calls_write(uint8_t c)
{
    if (written >= call->text_length || (uint8_t)call->text[written] != c) {
        wrong = true;
    }
    written++;
}

static address_t test_stack(void)
{
    return stack_pointer;
}

static void test_stop(void)
{
    result = 0;
    leave(STOPPED);
}

static void test_signal(result_t error, uint32_t arguments)
{
    result = (uint32_t)error;
    signal_arguments = arguments;
    leave(SIGNALLED);
}

static void test_range_error(void)
{
    result = 0;
    leave(RANGE_ERROR);
}

/* A program goes on, or ends. */
void calls_resume(const struct environment *place)
{
    (void)place;
    result = 0;
    leave(RESUMED);
}

/* A program stops in one of its own procedures. */
void calls_leave(void)
{
    result = 0;
    leave(RETURNED);
}

/* A program that is run by another part of Panos ends there, and the call goes on. */
static void **inner_way_out;
static result_t inner_ending;

result_t calls_run_protected(result_t (*procedure)(const void *argument), const void *argument)
{
    void **const outer = inner_way_out;
    void *here[5];
    result_t inner_result;

    inner_way_out = here;
    if (__builtin_setjmp(here) == 0) {
        inner_result = procedure(argument);
    } else {
        inner_result = inner_ending;
    }
    inner_way_out = outer;
    return inner_result;
}

void calls_end(result_t error)
{
    if (inner_way_out) {
        inner_ending = error;
        __builtin_longjmp(inner_way_out, 1);
    }
    result = (uint32_t)error;
    leave(ENDED);
}

static const struct script calls_script = {
    .write = calls_write,
    .stack = test_stack,
    .stop = test_stop,
    .signal = test_signal,
    .range_error = test_range_error,
    .for_each_module = calls_for_each_module,
    .byte = calls_byte,
    .last_error = calls_last_error,
    .read_clock = calls_read_clock,
    .set_clock = calls_set_clock,
    .file_information = calls_file_information,
    .load_file = calls_load_file,
    .check_name = calls_check_name,
};

/* The same, but File is not replaced. */
static const struct script file_script = {
    .write = calls_write,
    .stack = test_stack,
    .stop = test_stop,
    .signal = test_signal,
    .range_error = test_range_error,
    .for_each_module = calls_for_each_module,
    .byte = calls_byte,
    .last_error = calls_last_error,
    .read_clock = calls_read_clock,
    .set_clock = calls_set_clock,
    .read_file = calls_read_file,
    .write_file = calls_write_file,
    .file_length = calls_file_length,
    .flush_file = calls_flush_file,
    .close_file = calls_close_file,
    .run_image = calls_run_image,
    .obey_file = calls_obey_file,
    .push_loader = calls_push_loader,
    .pop_loader = calls_pop_loader,
};

/* The same, but Command isn't replaced either. */
static struct script command_script;

/* Or Loader isn't. */
static struct script loader_script;

static void make_scripts(void)
{
    command_script = file_script;
    command_script.obey_file = 0;
    loader_script = file_script;
    loader_script.for_each_module = 0;
    loader_script.run_image = 0;
    loader_script.push_loader = 0;
    loader_script.pop_loader = 0;
}

/* ---- Calls ---- */

/* The recordings also have things to do that aren't calls. Returns false if this isn't one. */
static bool prepare(void)
{
    switch (call->procedure) {
    case P_START:
        calls_fill_memory();
        calls_start_io();
        calls_start_system();
        calls_forget_tree();
        calls_forget_open_file();
        calls_forget_programs();
        (void)calls_set_program(call);
        (void)calls_set_loader(call);
        return true;
    case P_STACK:
        stack_pointer = call->arguments[0];
        return true;
    case P_POKE:
        calls_poke(call->arguments[0], call->text, call->text_length);
        written = call->text_length;
        return true;
    case P_DEFAULT:
        Device_SetDefault(call->arguments[0]);
        return true;
    case P_KEYS:
        calls_set_keys(call->text, call->text_length);
        written = call->text_length;
        return true;
    default:
        written = call->text_length;
        return calls_set_system(call) || calls_set_tree(call) || calls_set_open_file(call) ||
               calls_set_programs(call) || calls_set_decode(call) || calls_set_program(call) ||
               calls_set_command(call) || calls_set_loader(call);
    }
}

static void make_call(void)
{
    inner_way_out = 0;
    ending = RETURNED;
    if (__builtin_setjmp(way_out) == 0 && !calls_string(call, &result) &&
        !calls_store(call, &result) && !calls_error(call, &result) && !calls_time(call, &result) &&
        !calls_io(call, &result) && !calls_file(call, &result) && !calls_handler(call, &result) &&
        !calls_decode(call, &result) && !calls_program(call, &result) &&
        !calls_command(call, &result) && !calls_store_device(call, &result) &&
        !calls_loader(call, &result) && !calls_ports(call)) {
        wrong = true;
    }
}

/* Is "extra" what it should be? */
static bool extra_is_same(void)
{
    if (ending == RETURNED) {
        return Store_CurrentHeapEnd == call->extra;
    }
    return signal_arguments == call->extra;
}

/* Makes the call, and returns true if everything was the same. */
static bool passes(void)
{
    wrong = false;
    written = 0;
    result = 0;
    signal_arguments = 0;
    if (!prepare()) {
        written = 0;
        make_call();
        if (call->procedure > P_END) {
            calls_clear_free_blocks();
        }
        if (!extra_is_same()) {
            wrong = true;
        }
        if (ending != call->ending) {
            wrong = true;
        }
    }
    return !wrong && result == call->result && written == call->text_length &&
           calls_crc(set->io) == call->crc;
}

void calls_run(struct report *report, const struct call_set *calls)
{
    bool skipping = false;

    set = calls;
    make_scripts();
    report->total = set->count;
    report->failed = 0;
    const struct program_runner *old_runner = program_runner;
    program_runner = &calls_programs;
    script = set->files ? &file_script : &calls_script;
    if (set->commands) {
        script = &command_script;
    }
    if (set->loader) {
        script = &loader_script;
    }
    calls_use_memory(true);
    for (uint32_t i = 0; i < report->total; i++) {
        call = &set->calls[i];
        if (call->procedure == P_START) {
            skipping = false;
        }
        /* After a failure, the rest of the session would mean nothing. */
        if (!skipping && !passes()) {
            skipping = true;
            report_failure(report, i);
        }
    }
    script = 0;
    program_runner = old_runner;
    handler_event_waiting = 0;
    calls_use_memory(false);
}
