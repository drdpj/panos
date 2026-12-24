/* Starts the Pi. boot32.S or boot64.S has started the processor. */
#include "pi.h"

uint8_t *Machine_Base;
uintptr_t pi_registers;
#ifdef __aarch64__
const char hardware_name[] = "Raspberry Pi (AArch64)";
#else
const char hardware_name[] = "Raspberry Pi (32-bit)";
#endif

/* NOLINTNEXTLINE(misc-use-internal-linkage) */
_Noreturn void pi_main(uint32_t registers);

/* The boot files call this, and say where the registers are. */
_Noreturn void pi_main(uint32_t registers)
{
    enum {
        LONGEST_OPTIONS = 1024,
    };

    static char options[LONGEST_OPTIONS];

    pi_registers = registers;
    Machine_Base = (uint8_t *)(uintptr_t)PANOS_MEMORY;
    memory_start(registers);
    serial_start();
    mailbox_get_options(options, sizeof options);
    keyboard_start();
    timer_start();
    hardware_allow_interrupts();
    system_start(options);
}

/* The Pi can't end, so this tells whoever reads the log. tests/pi_test.py does. */
void hardware_end_tests(bool passed)
{
    static const char text[2][16] = {"TESTS FAILED\n", "TESTS PASSED\n"};

    for (const char *s = text[passed]; *s; s++) {
        hardware_log((uint8_t)*s);
    }
}

_Noreturn void hardware_stop(void)
{
    hardware_hold_interrupts();
    for (;;) {
        hardware_wait();
    }
}

/* The Pi doesn't remember the date when it is off. This one makes no sense, so Panos's clock isn't
   set. */
void hardware_read_date(struct date *date)
{
    static const struct date none;

    *date = none;
}

/* ---- Interrupts ---- */

void hardware_hold_interrupts(void)
{
#ifdef __aarch64__
    __asm__ volatile("msr daifset, #2" : : : "memory");
#else
    __asm__ volatile("cpsid i" : : : "memory");
#endif
}

void hardware_allow_interrupts(void)
{
#ifdef __aarch64__
    __asm__ volatile("msr daifclr, #2" : : : "memory");
#else
    __asm__ volatile("cpsie i" : : : "memory");
#endif
}

/* The ARM1176 has another way to wait, and takes the later one as nothing. */
void hardware_wait(void)
{
#ifndef __aarch64__
    enum {
        FIRST_PI = 0x20000000,
    };

    if (pi_registers == FIRST_PI) {
        __asm__ volatile("mcr p15, 0, %0, c7, c0, 4" : : "r"(0) : "memory");
        return;
    }
#endif
    __asm__ volatile("wfi" : : : "memory");
}

/* An instruction that will never be one. These processors don't mind a division by 0. */
void hardware_fail(void)
{
    __asm__ volatile("udf #0");
}
