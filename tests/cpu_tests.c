/* Compares the interpreter with the 32016 in Beebium. Each test is one instruction, from a state
   made with random numbers. cpu_original.py recorded what the state was afterwards. */
#include "cpu_state.h"
#include "cpu_vectors.h"
#include "tests.h"

void cpu_tests(struct report *report)
{
    static uint8_t window[CASE_WINDOW_SIZE];
    static struct cpu cpu;
    const struct report none = {.total = sizeof cases / sizeof *cases, .failed = 0, .first = 0};

    *report = none;
    for (uint32_t i = 0; i < report->total; i++) {
        cpu_state_make(&cpu, window, i, &cases[i]);
        cpu_state_obey(&cpu, window);
        if (cpu_state_sum(&cpu, window) != cases[i].sum) {
            report->first = report->failed == 0 ? i : report->first;
            report->failed++;
        }
    }
}
