/* Store: finding out about the heap. From Panos 1.40, module 11.
   store_private.h explains how the heap is laid out. */
#include "store_private.h"

enum {
    /* GetStoreInformation keeps back this many bytes below the stack. That is a little more than
       the heap needs, so that a program can allocate all that is reported. */
    ROOM_WHEN_REPORTING = 0x2400,
};

/* ---- Finding out about the heap ---- */

/* The bytes that a free block has for its contents, as GetStoreInformation reports them. */
static uint32_t reported_size(address_t block)
{
    address_t contents = block + HEADER_SIZE;
    address_t next = store_header(block)->next;

    if (next != NIL) {
        return next - contents;
    }
    uint32_t below_stack = Machine_StackPointer() - contents;
    return below_stack > ROOM_WHEN_REPORTING ? below_stack - ROOM_WHEN_REPORTING : 0;
}

/* Finds how many bytes are free in the heap, and how many are in its largest free block.
   Acorn: part of 01F69 */
void store_measure(uint32_t *free, uint32_t *largest)
{
    *free = 0;
    *largest = 0;
    for (address_t block = store_first_block; block != NIL; block = store_header(block)->next) {
        if (!store_is_used(block)) {
            uint32_t size = reported_size(block);

            *free += size;
            if (size > *largest) {
                *largest = size;
            }
        }
    }
}

/* Acorn: 01F48, 01F69 */
result_t Store_GetStoreInformation(struct heap_information *information)
{
    information->base = store_first_block;
    information->size = store_top - store_first_block;
    store_measure(&information->free, &information->largest);
    store_modules_measure(&information->free_module_space, &information->largest_module_space);
    return 0;
}

/* Calls a procedure for each block that the program in this environment has allocated.
   The name is ours. Acorn: 01E0F */
void Store_ForEachBlock(block_procedure_t procedure, void *argument)
{
    for (address_t block = store_first_block; block != NIL; block = store_header(block)->next) {
        if (store_is_used(block) && store_block_environment(block) == store_environment &&
            !store_is_system(block)) {
            address_t contents = block + HEADER_SIZE;

            procedure(contents, store_header(block)->next - contents, argument);
        }
    }
}

/* ---- Describing the heap, for when it goes wrong ---- */

/* The numbers of blocks of one kind, and of bytes in them. */
struct count {
    uint32_t blocks;
    uint32_t bytes;
};

/* Writes the rest of the line about a used block. */
static void describe_used(address_t block)
{
    Debug_WriteS(TEXT(" Used Env="));
    Debug_WriteInt((int32_t)store_block_environment(block), 1);
    if (store_is_system(block)) {
        Debug_WriteS(TEXT(" System"));
    }
    Debug_Writeln();
}

/* Writes the rest of the line about a free block. *expected is where the free chain says that the
   next free block is. If that isn't here, says so and returns false. */
static bool describe_free(address_t block, address_t *expected)
{
    Debug_WriteS(TEXT(" Free*N"));
    if (block != *expected) {
        Debug_WriteS(TEXT("Free chain CORRUPT*N"));
        return false;
    }
    *expected = store_header(block)->info;
    return true;
}

/* Writes a line about each block, and counts them. Stops at the last one, or at a fault. */
static void describe_blocks(struct count *used, struct count *free)
{
    address_t expected_free = store_header(FREE_LIST)->info;
    address_t block = store_first_block;

    while (block != NIL) {
        address_t contents = block + HEADER_SIZE;
        address_t next = store_header(block)->next;

        if (next == NIL) {
            Debug_WriteS(TEXT("Top of store at "));
            Debug_WriteHex(contents, 6);
            Debug_Writeln();
            return;
        }
        Debug_WriteS(TEXT("Base="));
        Debug_WriteHex(contents, 6);
        if (next <= contents) {
            Debug_WriteS(TEXT(" CORRUPT, next="));
            Debug_WriteHex(next, 8);
            Debug_WriteS(TEXT("*N"));
            return;
        }
        Debug_WriteS(TEXT(" Length="));
        Debug_WriteHex(next - contents, 6);

        struct count *kind = store_is_used(block) ? used : free;
        kind->blocks++;
        kind->bytes += next - contents;
        if (kind == used) {
            describe_used(block);
        } else if (!describe_free(block, &expected_free)) {
            return;
        }
        block = next;
    }
}

/* Writes a description of the heap and of the space for module tables. Acorn: 01FE7 */
void Store_DescribeUsedChain(void)
{
    struct count used = {0, 0};
    struct count free = {0, 0};

    store_modules_describe();
    Debug_WriteS(TEXT("Main Store:*N"));
    describe_blocks(&used, &free);
    Debug_WriteS(TEXT("Top of stack at "));
    Debug_WriteHex(Machine_StackPointer(), 6);
    Debug_WriteS(TEXT("*NFree memory within current bounds of heap: "));
    Debug_WriteInt((int32_t)free.bytes, 1);
    Debug_WriteS(TEXT(" bytes*NUsed memory within current bounds of heap: "));
    Debug_WriteInt((int32_t)used.bytes, 1);
    Debug_WriteS(TEXT(" bytes*NNumber of used fragments: "));
    Debug_WriteInt((int32_t)used.blocks, 1);
    Debug_WriteS(TEXT("*NNumber of free fragments: "));
    Debug_WriteInt((int32_t)free.blocks, 1);
    Debug_WriteS(TEXT("*N"));
}

/* Describes the heap, and stops Panos.
   FAULT: the first message should be "*NStore failure!*N", but the last '*' is a '!'.
   Acorn: 01CF0 */
void store_corrupted(void)
{
    Debug_WriteS(TEXT("*NStore failure!!N"));
    Store_DescribeUsedChain();
    Debug_Panic(TEXT("Store corrupted"));
}

/* Stops Panos if a block isn't below the next one. */
void store_check_order(address_t block)
{
    address_t next = store_header(block)->next;

    if (next != NIL && next <= block) {
        store_corrupted();
    }
}
