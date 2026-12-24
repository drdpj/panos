/* DecodeArg: strings and records in the heap. From Panos 1.40, module 35. Records hold the
   addresses of strings, and NIL for none. */
#include "decode_private.h"

/* The characters of a string. Those of NIL are none. */
const char *Decode_Text(address_t string)
{
    return string == NIL ? "" : AT(string);
}

/* The address of a new string. */
address_t Decode_Keep(char *string)
{
    return string ? ADDRESS_OF(string) : NIL;
}

/* Gives back a string, unless it is NIL, and sets the variable to NIL. Acorn: 0E905 */
void Decode_DisposeString(address_t *string)
{
    Decode_Dispose(string);
}

/* Allocates a record. If there is no room, sets *address to NIL and remembers the error, even if
   there was one already. Acorn: 0EB48 */
void Decode_New(address_t *address, uint32_t size)
{
    result_t result = Store_SystemAllocateHere(address, (int32_t)size);

    if (result < 0) {
        *address = NIL;
        scanner.error = result;
    }
}

/* Acorn: 0EB66 */
void Decode_Dispose(address_t *address)
{
    if (*address != NIL) {
        Store_SystemDeallocate(*address);
        *address = NIL;
    }
}
