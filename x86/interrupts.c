/* The timer and the interrupt controllers.
   Interrupts 0 to 31 are exceptions. The 16 from the hardware follow. boot.S has their entries. */
#include "pc.h"

enum {
    INTERRUPT_COUNT = 48,
    FIRST_HARDWARE_INTERRUPT = 32,
    TIMER_INTERRUPT = FIRST_HARDWARE_INTERRUPT,
    KEYBOARD_INTERRUPT = FIRST_HARDWARE_INTERRUPT + 1,
    FIRST_ON_SECOND_CONTROLLER = FIRST_HARDWARE_INTERRUPT + 8,
};

/* The two interrupt controllers. */
enum {
    CONTROLLER_1 = 0x20,
    CONTROLLER_1_DATA = 0x21,
    CONTROLLER_2 = 0xA0,
    CONTROLLER_2_DATA = 0xA1,
    END_OF_INTERRUPT = 0x20,
};

enum {
    TIMER_CLOCK = 1193182, /* cycles in a second */
    TIMER_CHANNEL_0 = 0x40,
    TIMER_CONTROL = 0x43,
};

/* An entry of the processor's interrupt table. */
struct gate {
    uint16_t offset_low;
    uint16_t selector;
    uint16_t type;
    uint16_t offset_high;
};

enum {
    CODE_SELECTOR = 8,
    INTERRUPT_GATE = 0x8E00,
};

static volatile uint32_t ticks;

uint32_t hardware_ticks(void)
{
    return ticks;
}

extern const uint32_t interrupt_entries[INTERRUPT_COUNT]; /* in boot.S */
static struct gate table[INTERRUPT_COUNT];

void interrupt(struct interrupt_frame *frame); /* NOLINT(misc-use-internal-linkage) */

/* boot.S calls this for every interrupt. */
void interrupt(struct interrupt_frame *frame)
{
    if (frame->number < FIRST_HARDWARE_INTERRUPT) {
        exception(frame);
        return;
    }
    if (frame->number == TIMER_INTERRUPT) {
        ticks++;
        system_tick();
    } else if (frame->number == KEYBOARD_INTERRUPT) {
        keyboard_interrupt();
    }
    if (frame->number >= FIRST_ON_SECOND_CONTROLLER) {
        outb(CONTROLLER_2, END_OF_INTERRUPT);
    }
    outb(CONTROLLER_1, END_OF_INTERRUPT);
    frame->eip = system_after_interrupt(frame->eip);
}

/* Tells the processor where the entries are. */
static void set_table(void)
{
    struct {
        uint16_t limit;
        uint32_t base;
    } __attribute__((packed)) pointer = {sizeof table - 1, (uint32_t)(uintptr_t)table};

    for (unsigned i = 0; i < INTERRUPT_COUNT; i++) {
        table[i].offset_low = (uint16_t)interrupt_entries[i];
        table[i].offset_high = (uint16_t)(interrupt_entries[i] >> 16);
        table[i].selector = CODE_SELECTOR;
        table[i].type = INTERRUPT_GATE;
    }
    __asm__ volatile("lidt %0" : : "m"(pointer));
}

/* Moves the hardware interrupts away from the exceptions, and allows only the timer's and the
   keyboard's. Each controller needs four bytes, in this order. */
static void set_controllers(void)
{
    outb(CONTROLLER_1, 0x11); /* start */
    outb(CONTROLLER_2, 0x11);
    outb(CONTROLLER_1_DATA, FIRST_HARDWARE_INTERRUPT);
    outb(CONTROLLER_2_DATA, FIRST_ON_SECOND_CONTROLLER);
    outb(CONTROLLER_1_DATA, 4); /* the second is on input 2 of the first */
    outb(CONTROLLER_2_DATA, 2);
    outb(CONTROLLER_1_DATA, 1); /* 8086 mode */
    outb(CONTROLLER_2_DATA, 1);
    outb(CONTROLLER_1_DATA, 0xFC); /* a 1 blocks an interrupt */
    outb(CONTROLLER_2_DATA, 0xFF);
}

static void set_timer(void)
{
    uint16_t divisor = TIMER_CLOCK / HARDWARE_TICKS_IN_SECOND;

    outb(TIMER_CONTROL, 0x34); /* channel 0, both bytes, repeating */
    outb(TIMER_CHANNEL_0, (uint8_t)divisor);
    outb(TIMER_CHANNEL_0, (uint8_t)(divisor >> 8));
}

void interrupts_start(void)
{
    set_table();
    set_controllers();
    set_timer();
    __asm__ volatile("sti");
}
