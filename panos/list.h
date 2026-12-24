/* Lists in the heap, and sorting. */
#ifndef LIST_H
#define LIST_H

#include "panos.h"

void List_AddFirst(address_t *list, address_t item);
void Sort_Items(address_t *items, uint32_t count, bool (*before)(address_t a, address_t b));

#endif
