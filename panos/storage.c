/* Storage: allocating records for Panos itself. From Panos 1.40, module 10 (01CB0 to 01CEF).
   The names are those of 0.12. */
#include "panos.h"

/* Allocates a record that goes when the current program ends. Sets *address to NIL if there is no
   room. Acorn: 01CB0 */
void Storage_Allocate(address_t *address, uint32_t size)
{
    if (Store_SystemAllocateWithTag(address, size, 0) < 0) {
        *address = NIL;
    }
}

/* Gives back a record, and sets the variable to NIL. NIL is allowed. Acorn: 01CCD */
void Storage_Deallocate(address_t *address)
{
    if (*address != NIL) {
        Store_SystemDeallocate(*address);
    }
    *address = NIL;
}
