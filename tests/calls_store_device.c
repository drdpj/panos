/* Starts the device "store:" for the recorded calls. calls.h explains them. */
#include "../panos/store_device_private.h"
#include "calls.h"

bool calls_store_device(const struct call *call, uint32_t *result)
{
    if (call->procedure != P_StoreDevice_Start) {
        return false;
    }
    if (call->arguments[0] != 0) {
        store_device.sections = NIL; /* the store that they were in has gone */
    }
    *result = (uint32_t)StoreDevice_Start();
    return true;
}
