/* What the test programs share. Each compares a part of the C with what Acorn's code did. */
#ifndef TESTS_H
#define TESTS_H

#include "../panos/panos.h"

struct report {
    uint32_t total;
    uint32_t failed;
    uint32_t first; /* the first that failed */
};

/* The tests are divided into shares, from 1. */
enum {
    EVERY_SHARE = 0,
    SHARE_COUNT = 3,
};

/* Runs a share of the tests, and writes a report with a procedure. Returns true if they passed. */
bool run_tests(void (*put)(const char *), uint32_t share);

void convert_tests(struct report *report);
void console_tests(struct report *report);
void calls_tests(struct report *report);
void error_tests(struct report *report);
void time_tests(struct report *report);
void io_tests(struct report *report);
void file_tests(struct report *report);
void stream_tests(struct report *report);
void handler_tests(struct report *report);
void decode_tests(struct report *report);
void program_tests(struct report *report);
void command_tests(struct report *report);
void store_device_tests(struct report *report);
void port_tests(struct report *report);
void loader_tests(struct report *report);
void cpu_tests(struct report *report);

/* How a call ended. The recordings use these numbers. */
enum ending {
    RETURNED = 0,
    RANGE_ERROR = 1,
    SIGNALLED = 2,
    STOPPED = 3,
    ENDED = 4,   /* the program */
    RESUMED = 5, /* the same */
};

/* Counts a failure. */
static inline void report_failure(struct report *report, uint32_t number)
{
    if (report->failed == 0) {
        report->first = number;
    }
    report->failed++;
}

#endif
