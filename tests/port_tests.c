/* The recorded calls that use the devices for the printer and the serial port. */
#include "../panos/port_devices.h"
#include "calls.h"
#include "port_vectors.h"

bool calls_ports(const struct call *call)
{
    if (call->procedure != P_Ports_Start) {
        return false;
    }
    Ports_Start();
    return true;
}

void port_tests(struct report *report)
{
    static const struct call_set set = {
        .calls = port_calls,
        .count = sizeof port_calls / sizeof *port_calls,
        .io = true,
        .files = true,
    };

    calls_run(report, &set);
}
