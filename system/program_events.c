/* Events for the program that is running. The interrupts say when something has happened. The
   program's handlers are called later, by programs_serve_events. */
#include "../io/io_ports.h"
#include "../io/io_screen.h"
#include "../io/io_sound.h"
#include "../panos/handler_private.h"
#include "programs.h"

enum {
    MOST_QUEUED = 32,
};

static volatile uint32_t enabled;
static volatile uint32_t signalled;

/* Those that have happened, and that handlers want to know about. The interrupts put them in. */
static struct {
    uint32_t event;
    uint32_t data[3];
} queue[MOST_QUEUED];

static volatile uint32_t next_in;
static volatile uint32_t next_out;

void programs_set_event(uint32_t event, uint32_t status)
{
    uint32_t bit = 1u << event;

    enabled = status != EVENT_OFF ? enabled | bit : enabled & ~bit;
    signalled = status == EVENT_SIGNALLED ? signalled | bit : signalled & ~bit;
}

uint32_t programs_enabled_events(void)
{
    return enabled;
}

uint32_t programs_signalled_events(void)
{
    return signalled;
}

/* It forgets all of them. A command ends only when it has dealt with its events, or doesn't want
   them. */
void programs_forget_events(uint32_t events)
{
    (void)events;
    next_out = next_in;
}

/* An event has happened. The interrupts call this. Returns false if the program doesn't want it. If
   there are too many to remember, the last is lost. */
bool programs_event(uint32_t event, uint32_t x, uint32_t y)
{
    if (!programs_running() || (enabled >> event & 1) == 0) {
        return false;
    }
    uint32_t after = (next_in + 1) % MOST_QUEUED;
    if (Handler_EventHappened(event) && (signalled >> event & 1) == 0 && after != next_out) {
        queue[next_in].event = event;
        queue[next_in].data[0] = event;
        queue[next_in].data[1] = x;
        queue[next_in].data[2] = y;
        next_in = after;
    }
    return true;
}

bool programs_event_is_queued(void)
{
    return next_out != next_in;
}

bool programs_next_event(uint32_t *event, uint32_t *data, struct environment *interrupted)
{
    (void)interrupted;
    if (next_out == next_in) {
        return false;
    }
    *event = queue[next_out].event;
    for (int i = 0; i < 3; i++) {
        data[i] = queue[next_out].data[i];
    }
    next_out = (next_out + 1) % MOST_QUEUED;
    return true;
}

/* Has the handlers called for the events that have happened. If one is waiting that is signalled as
   an error, that comes first, and Panos looks for it itself. */
void programs_serve_events(void)
{
    struct environment nowhere = {.valid = 0};

    if (programs_running() && handler_event_waiting == 0 && !handler_in_event &&
        programs_event_is_queued()) {
        Handler_ServeEvents(&nowhere);
    }
}

void system_tick(void)
{
    enum {
        TICKS_IN_FRAME = 2, /* a BBC Micro draws its screen 50 times in a second */
    };

    static uint32_t ticks;

    ticks++;
    io_sound_tick();
    if (ticks % TICKS_IN_FRAME == 0) {
        io_ports_tick();
        io_vdu_refresh();
        (void)programs_event(EVENT_VSYNC, 0, 0);
    }
}
