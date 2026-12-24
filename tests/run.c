/* Runs the tests and reports on them. This needs no C library, so it runs in the kernel too. */
#include "tests.h"

static void put_number(void (*put)(const char *), uint32_t number)
{
    char s[12];
    uint32_t length;

    Convert_CardinalToString(s, sizeof s, &length, number, 10);
    put(s);
}

/* Writes a line such as "Console: 249 sessions, 0 failed". Returns true if none failed. */
static bool put_report(void (*put)(const char *), const char *name, const char *unit,
                       const char *unit_that_failed, const struct report *report)
{
    put(name);
    put(": ");
    put_number(put, report->total);
    put(unit);
    put(", ");
    put_number(put, report->failed);
    put(unit_that_failed);
    put(" failed\n");
    if (report->failed != 0) {
        put("The first was number ");
        put_number(put, report->first);
        put("\n");
    }
    return report->failed == 0;
}

/* The share is only for the kernel, where the tests take minutes. Each share takes about as long.
 */
struct group {
    uint32_t share;
    void (*run)(struct report *report);
    const char *name;
    const char *unit;
    const char *unit_that_failed;
};

static const struct group groups[] = {
    {1, convert_tests, "Convert", " calls", ""},
    {1, console_tests, "Console", " sessions", ""},
    {1, calls_tests, "String, Store and Debug", " calls", " sessions"},
    {1, error_tests, "Error and GlobalString", " calls", " sessions"},
    {1, time_tests, "TimeAndDate", " calls", " sessions"},
    {1, io_tests, "IO", " calls", " sessions"},
    {1, file_tests, "File and Wild", " calls", " sessions"},
    {2, stream_tests, "Streams on files", " calls", " sessions"},
    {2, handler_tests, "Handler", " calls", " sessions"},
    {2, decode_tests, "DecodeArg", " calls", " sessions"},
    {3, program_tests, "Program and Random", " calls", " sessions"},
    {3, command_tests, "Command", " calls", " sessions"},
    {3, store_device_tests, "Store device", " calls", " sessions"},
    {2, port_tests, "Printer and serial port", " calls", " sessions"},
    {2, loader_tests, "Loader", " calls", " sessions"},
    {1, cpu_tests, "32016 interpreter", " instructions", ""},
};

bool run_tests(void (*put)(const char *), uint32_t share)
{
    bool passed = true;

    for (uint32_t i = 0; i < sizeof groups / sizeof *groups; i++) {
        const struct group *group = &groups[i];
        struct report report;

        if (share != EVERY_SHARE && share != group->share) {
            continue;
        }
        group->run(&report);
        passed &= put_report(put, group->name, group->unit, group->unit_that_failed, &report);
    }
    return passed;
}
