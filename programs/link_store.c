/* Panos's procedures for the heap. link.h explains these files. */
#include "link.h"
#include "../panos/panos.h"

/* ---- Store ---- */

VALUE(allocate, Store_Allocate(P(0), (int32_t)a[1]))
VALUE(x_allocate, Store_XAllocate((int32_t)a[0]))
VALUE(allocate_with_tag, Store_AllocateWithTag(P(0), a[1], a[2]))
VALUE(x_allocate_with_tag, Store_XAllocateWithTag(a[0], a[1]))
VALUE(set_store_tag, Store_SetStoreTag(a[0]))
ACTION(x_set_store_tag, Store_XSetStoreTag(a[0]))
VALUE(deallocate, Store_Deallocate(a[0]))
ACTION(x_deallocate, Store_XDeallocate(a[0]))
VALUE(deallocate_group, Store_DeallocateGroup(a[0]))
ACTION(x_deallocate_group, Store_XDeallocateGroup(a[0]))
VALUE(get_new_tag, Store_GetNewTag())
VALUE(x_get_new_tag, Store_XGetNewTag())
VALUE(return_tag, Store_ReturnTag(a[0]))
ACTION(x_return_tag, Store_XReturnTag(a[0]))
VALUE(deallocate_top, Store_DeallocateTop(a[0], a[1]))
ACTION(x_deallocate_top, Store_XDeallocateTop(a[0], a[1]))
VALUE(deallocate_bottom, Store_DeallocateBottom(a[0], a[1]))
ACTION(x_deallocate_bottom, Store_XDeallocateBottom(a[0], a[1]))
VALUE(set_heap_end, Store_SetHeapEnd(a[0]))
ACTION(x_set_heap_end, Store_XSetHeapEnd(a[0]))
VALUE(reset_heap_end, Store_ResetHeapEnd())
ACTION(x_reset_heap_end, Store_XResetHeapEnd())
VALUE(get_store_information, Store_GetStoreInformation(P(0)))
ACTION(x_get_store_information, Store_XGetStoreInformation(P(0)))

static const struct link_procedure store_procedures[] = {
    {"Allocate", {allocate, 2}, {x_allocate, 1}},
    {"AllocateWithTag", {allocate_with_tag, 3}, {x_allocate_with_tag, 2}},
    {"SetStoreTag", {set_store_tag, 1}, {x_set_store_tag, 1}},
    {"Deallocate", {deallocate, 1}, {x_deallocate, 1}},
    {"DeallocateGroup", {deallocate_group, 1}, {x_deallocate_group, 1}},
    {"GetNewTag", {get_new_tag, 0}, {x_get_new_tag, 0}},
    {"ReturnTag", {return_tag, 1}, {x_return_tag, 1}},
    {"DeallocateTop", {deallocate_top, 2}, {x_deallocate_top, 2}},
    {"DeallocateBottom", {deallocate_bottom, 2}, {x_deallocate_bottom, 2}},
    {"SetHeapEnd", {set_heap_end, 1}, {x_set_heap_end, 1}},
    {"ResetHeapEnd", {reset_heap_end, 0}, {x_reset_heap_end, 0}},
    {"GetStoreInformation", {get_store_information, 1}, {x_get_store_information, 1}},
};

static const struct link_module modules[] = {
    LINK_MODULE("Store", store_procedures),
};

const struct link_file link_store = LINK_FILE(modules);
