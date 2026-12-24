/* Makes the recorded calls of Store. calls.h explains them. */
#include "calls.h"

static void write_word(uint32_t word)
{
    for (int i = 0; i < 4; i++) {
        Machine_WriteChar((uint8_t)(word >> (8 * i)));
    }
}

/* ForEachBlock calls this. What it writes is compared, as all output is. */
static void write_block(address_t address, uint32_t size, void *argument)
{
    (void)argument;
    write_word(address);
    write_word(size);
}

/* Those that programs use to allocate and give back. */
static bool call_blocks(const struct call *call, uint32_t *result)
{
    const uint32_t *a = call->arguments;

    switch (call->procedure) {
    case P_Store_Allocate:
        *result = (uint32_t)Store_Allocate(AT(a[0]), (int32_t)a[1]);
        break;
    case P_Store_AllocateWithTag:
        *result = (uint32_t)Store_AllocateWithTag(AT(a[0]), a[1], a[2]);
        break;
    case P_Store_Deallocate:
        *result = (uint32_t)Store_Deallocate(a[0]);
        break;
    case P_Store_DeallocateGroup:
        *result = (uint32_t)Store_DeallocateGroup(a[0]);
        break;
    case P_Store_DeallocateTop:
        *result = (uint32_t)Store_DeallocateTop(a[0], a[1]);
        break;
    case P_Store_DeallocateBottom:
        *result = (uint32_t)Store_DeallocateBottom(a[0], a[1]);
        break;
    default:
        return false;
    }
    return true;
}

/* The others that programs use. */
static bool call_settings(const struct call *call, uint32_t *result)
{
    const uint32_t *a = call->arguments;

    switch (call->procedure) {
    case P_Store_GetNewTag:
        *result = (uint32_t)Store_GetNewTag();
        break;
    case P_Store_ReturnTag:
        *result = (uint32_t)Store_ReturnTag(a[0]);
        break;
    case P_Store_SetStoreTag:
        *result = (uint32_t)Store_SetStoreTag(a[0]);
        break;
    case P_Store_SetHeapEnd:
        *result = (uint32_t)Store_SetHeapEnd(a[0]);
        break;
    case P_Store_ResetHeapEnd:
        *result = (uint32_t)Store_ResetHeapEnd();
        break;
    case P_Store_GetStoreInformation:
        *result = (uint32_t)Store_GetStoreInformation(AT(a[0]));
        break;
    default:
        return false;
    }
    return true;
}

/* Those that Panos uses to allocate and give back. */
static bool call_system_blocks(const struct call *call, uint32_t *result)
{
    const uint32_t *a = call->arguments;

    switch (call->procedure) {
    case P_Store_Initialise:
        Store_Initialise(a[0], a[1], a[2], a[3]);
        break;
    case P_Store_SystemAllocate:
        *result = (uint32_t)Store_SystemAllocate(AT(a[0]), (int32_t)a[1]);
        break;
    case P_Store_SystemAllocateHere:
        *result = (uint32_t)Store_SystemAllocateHere(AT(a[0]), (int32_t)a[1]);
        break;
    case P_Store_SystemAllocateWithTag:
        *result = (uint32_t)Store_SystemAllocateWithTag(AT(a[0]), a[1], a[2]);
        break;
    case P_Store_SystemAllocateModule:
        *result = (uint32_t)Store_SystemAllocateModule(AT(a[0]));
        break;
    case P_Store_SystemDeallocate:
        *result = (uint32_t)Store_SystemDeallocate(a[0]);
        break;
    case P_Store_SystemDeallocateTop:
        Store_SystemDeallocateTop(a[0], a[1]);
        break;
    case P_Store_SystemDeallocateBottom:
        Store_SystemDeallocateBottom(a[0], a[1]);
        break;
    default:
        return false;
    }
    return true;
}

/* The others that Panos uses. */
static bool call_system_settings(const struct call *call, uint32_t *result)
{
    const uint32_t *a = call->arguments;

    switch (call->procedure) {
    case P_Store_GetNewSystemTag:
        *result = (uint32_t)Store_GetNewSystemTag();
        break;
    case P_Store_ReturnSystemTag:
        *result = (uint32_t)Store_ReturnSystemTag(a[0]);
        break;
    case P_Store_PushEnvironment:
        *result = (uint32_t)Store_PushEnvironment();
        break;
    case P_Store_PopEnvironment:
        Store_PopEnvironment();
        break;
    case P_Store_ForEachBlock:
        Store_ForEachBlock(write_block, 0);
        break;
    case P_Store_DescribeUsedChain:
        Store_DescribeUsedChain();
        break;
    default:
        return false;
    }
    return true;
}

/* Those that signal errors. */
static bool call_signalling(const struct call *call, uint32_t *result)
{
    const uint32_t *a = call->arguments;

    switch (call->procedure) {
    case P_Store_XAllocate:
        *result = Store_XAllocate((int32_t)a[0]);
        break;
    case P_Store_XAllocateWithTag:
        *result = Store_XAllocateWithTag(a[0], a[1]);
        break;
    case P_Store_XDeallocate:
        Store_XDeallocate(a[0]);
        break;
    case P_Store_XDeallocateGroup:
        Store_XDeallocateGroup(a[0]);
        break;
    case P_Store_XDeallocateTop:
        Store_XDeallocateTop(a[0], a[1]);
        break;
    case P_Store_XDeallocateBottom:
        Store_XDeallocateBottom(a[0], a[1]);
        break;
    case P_Store_XGetNewTag:
        *result = Store_XGetNewTag();
        break;
    case P_Store_XReturnTag:
        Store_XReturnTag(a[0]);
        break;
    case P_Store_XSetStoreTag:
        Store_XSetStoreTag(a[0]);
        break;
    case P_Store_XGetStoreInformation:
        Store_XGetStoreInformation(AT(a[0]));
        break;
    case P_Store_XSetHeapEnd:
        Store_XSetHeapEnd(a[0]);
        break;
    case P_Store_XResetHeapEnd:
        Store_XResetHeapEnd();
        break;
    default:
        return false;
    }
    return true;
}

bool calls_store(const struct call *call, uint32_t *result)
{
    return call_blocks(call, result) || call_settings(call, result) ||
           call_system_blocks(call, result) || call_system_settings(call, result) ||
           call_signalling(call, result);
}
