/* Store: the X versions. From Panos 1.40, module 55 (17284 to 173BC).
   Each does the same as the procedure without the X, but signals an error to the program and does
   not return it. */
#include "panos.h"

/* Signals a result if it is an error. "arguments" is how many words of arguments the program
   gave. */
static void signal_error(result_t result, uint32_t arguments)
{
    if (result < 0) {
        Handler_SystemSignal(result, arguments);
    }
}

/* Acorn: 17284 */
address_t Store_XAllocate(int32_t size)
{
    address_t address = NIL;

    signal_error(Store_Allocate(&address, size), 1);
    return address;
}

/* Acorn: 17319 */
address_t Store_XAllocateWithTag(uint32_t size, uint32_t tag)
{
    address_t address = NIL;

    signal_error(Store_AllocateWithTag(&address, size, tag), 2);
    return address;
}

/* Acorn: 172A2 */
void Store_XDeallocate(address_t address)
{
    signal_error(Store_Deallocate(address), 1);
}

/* Acorn: 172BA */
void Store_XDeallocateGroup(uint32_t tag)
{
    signal_error(Store_DeallocateGroup(tag), 1);
}

/* Acorn: 1733A */
void Store_XDeallocateTop(address_t address, address_t split)
{
    signal_error(Store_DeallocateTop(address, split), 2);
}

/* Acorn: 17355 */
void Store_XDeallocateBottom(address_t address, address_t split)
{
    signal_error(Store_DeallocateBottom(address, split), 2);
}

/* Acorn: 172EA */
uint32_t Store_XGetNewTag(void)
{
    result_t tag = Store_GetNewTag();

    signal_error(tag, 0);
    return (uint32_t)tag;
}

/* Acorn: 17301 */
void Store_XReturnTag(uint32_t tag)
{
    signal_error(Store_ReturnTag(tag), 1);
}

/* Unlike SetStoreTag, this does not return the old tag. Acorn: 172D2 */
void Store_XSetStoreTag(uint32_t tag)
{
    signal_error(Store_SetStoreTag(tag), 1);
}

/* Acorn: 17388 */
void Store_XSetHeapEnd(address_t end)
{
    signal_error(Store_SetHeapEnd(end), 1);
}

/* Acorn: 173A0 */
void Store_XResetHeapEnd(void)
{
    signal_error(Store_ResetHeapEnd(), 0);
}

/* Acorn: 17370 */
void Store_XGetStoreInformation(struct heap_information *information)
{
    signal_error(Store_GetStoreInformation(information), 1);
}
