/* Starts the PC. boot.S has started the processor. */
#include "pc.h"

/* The parts of the boot loader's information that are used here (Multiboot 1). */
struct boot_information {
    uint32_t flags; /* which of the others are there */
    uint32_t lower_memory;
    uint32_t upper_memory; /* KB, from 1 MB up */
    uint32_t device;
    const char *command;
};

enum {
    HAS_COMMAND = 1u << 2,
};

/* Panos's memory begins at address 0. kernel.ld puts the kernel after it. */
uint8_t *Machine_Base;
const char hardware_name[] = "x86";

/* NOLINTNEXTLINE(misc-use-internal-linkage) */
void kernel_main(const struct boot_information *information);

/* boot.S calls this. */
void kernel_main(const struct boot_information *information)
{
    serial_start();
    ports_start();
    keyboard_start();
    interrupts_start();
    system_start((information->flags & HAS_COMMAND) != 0 ? information->command : "");
}

/* QEMU can have a device at this port that ends it, with an exit code made from the value. */
void hardware_end_tests(bool passed)
{
    const uint16_t result_port = 0xF4;

    outb(result_port, passed ? 0 : 1);
}

_Noreturn void hardware_stop(void)
{
    for (;;) {
        __asm__ volatile("cli; hlt");
    }
}

/* ---- Interrupts ---- */

void hardware_hold_interrupts(void)
{
    __asm__ volatile("cli");
}

void hardware_allow_interrupts(void)
{
    __asm__ volatile("sti");
}

void hardware_wait(void)
{
    __asm__ volatile("hlt");
}

/* Divides by 0. */
void hardware_fail(void)
{
    uint32_t result = 1;

    __asm__ volatile("xorl %%edx, %%edx; divl %%edx" : "+a"(result) : : "edx", "cc");
}
