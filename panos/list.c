/* Lists in the heap, and sorting. From Panos 1.40, modules 50 (16930 to 169E7) and 51 (169E8 to
   16AC7). The names are ours.

   The first word of each item is the address of the next, or NIL.

   Not here: taking an item out of a list (16985), which File did before it gave back each item of a
   list that was going anyway, and putting an item in its place in a sorted one (169AD), which only
   the part of File for DFS discs did. */
#include "list.h"
#include "machine.h"

/* Acorn: 16930 */
void List_AddFirst(address_t *list, address_t item)
{
    *(address_t *)AT(item) = *list;
    *list = item;
}

/* Sorts by Shell's method. "before" says whether its first item belongs before its second. The
   original has a limit of 100,000 items, which nothing can reach. Acorn: 169E8 */
void Sort_Items(address_t *items, uint32_t count, bool (*before)(address_t a, address_t b))
{
    uint32_t gap = count;

    if (count == 0) {
        return;
    }
    do {
        gap = (gap + 2) / 3;
        for (uint32_t i = gap; i < count; i++) {
            for (uint32_t j = i; j >= gap && !before(items[j - gap], items[j]); j -= gap) {
                address_t item = items[j];

                items[j] = items[j - gap];
                items[j - gap] = item;
            }
        }
    } while (gap > 1);
}
