/* Dump: writing a program's memory to a file. From Panos 1.40, module 53 (16AC8 to 16F1B). */
#include "dump.h"
#include "io.h"
#include "loader.h"
#include "machine.h"

enum {
    DUMP_MAGIC = 0x6EA64E2A,
    MODULE_SIZE = 16,
    WORD_SIZE = 4,
    PART_SIZE = sizeof(struct dump_part),
    PIECE_SIZE = sizeof(struct dump_piece),
    X_ARGUMENTS = 4,
};

/* Where the table is being made. */
struct table {
    address_t next;
    uint32_t offset; /* in the file, of the next piece */
};

/* ---- Counting ---- */

static void count_block(address_t address, uint32_t size, void *argument)
{
    (void)address;
    (void)size;
    ++*(uint32_t *)argument;
}

static void count_module(uint32_t module, void *argument)
{
    (void)module;
    ++*(uint32_t *)argument;
}

/* How many pieces a part has. Acorn: 16C0F, 16C36 */
static uint32_t count_pieces(uint32_t part)
{
    uint32_t count = 0;

    if (part == DUMP_MODULES) {
        Loader_ForEachModule(count_module, &count);
    } else if (part == DUMP_HEAP) {
        Store_ForEachBlock(count_block, &count);
    } else {
        count = 1;
    }
    return count;
}

static bool is_wanted(uint32_t wanted, uint32_t part)
{
    return (wanted >> part & 1) != 0;
}

/* Finds how big the table will be, and how many pieces there are in each part. Acorn: 16C4C */
static uint32_t measure(uint32_t wanted, uint32_t *counts)
{
    uint32_t size = sizeof(struct dump_header);

    for (uint32_t part = 0; part < DUMP_PART_COUNT; part++) {
        counts[part] = 0;
        if (is_wanted(wanted, part)) {
            counts[part] = count_pieces(part);
            size += PART_SIZE + (counts[part] * PIECE_SIZE);
        }
    }
    return size;
}

/* ---- Making the table ---- */

/* Acorn: 16BA8 */
static void add_piece(struct table *table, address_t address, uint32_t length)
{
    struct dump_piece *piece = AT(table->next);

    piece->offset = table->offset;
    piece->address = address;
    piece->length = length;
    table->offset += length;
    table->next += sizeof *piece;
}

/* Acorn: 16BBD */
static void add_block(address_t address, uint32_t size, void *argument)
{
    add_piece(argument, address, size);
}

/* Acorn: 16BDD */
static void add_module(uint32_t module, void *argument)
{
    add_piece(argument, module, MODULE_SIZE);
}

/* Adds the pieces of a part. The place and the two words have no address of their own. */
static void add_pieces(struct table *table, uint32_t part,
                       const struct loader_information *information, address_t stack)
{
    switch (part) {
    case DUMP_PLACE:
        add_piece(table, NIL, sizeof(struct environment));
        break;
    case DUMP_ENTRY:
    case DUMP_CODE:
        add_piece(table, NIL, WORD_SIZE);
        break;
    case DUMP_STACK:
        add_piece(table, stack, information->stack - stack);
        break;
    case DUMP_MODULES:
        Loader_ForEachModule(add_module, table);
        break;
    case DUMP_HEAP:
        Store_ForEachBlock(add_block, table);
        break;
    default: {
        const struct program_section *section = &information->sections[part - DUMP_PURE];
        add_piece(table, section->address, section->size);
    }
    }
}

/* Makes the table in the heap. The pieces are counted before the table is allocated, so it has no
   piece itself. Acorn: 16CF7 */
static result_t make_table(address_t *address, uint32_t wanted,
                           const struct loader_information *information, address_t stack)
{
    static const char message[] = "Dump.ConstructHeader fails";
    uint32_t counts[DUMP_PART_COUNT];
    const uint32_t size = measure(wanted, counts);
    result_t result = Store_SystemAllocate(address, (int32_t)size);

    if (result < 0) {
        return result;
    }
    struct dump_header *header = AT(*address);
    header->magic = DUMP_MAGIC;
    header->wanted = wanted;
    header->size = size;
    struct table table = {.next = *address + (address_t)sizeof *header, .offset = size};
    for (uint32_t number = 0; number < DUMP_PART_COUNT; number++) {
        if (is_wanted(wanted, number)) {
            struct dump_part *part = AT(table.next);

            part->number = number;
            part->count = counts[number];
            table.next += sizeof *part;
            add_pieces(&table, number, information, stack);
        }
    }
    if (table.next != *address + size) {
        Debug_Panic(message, sizeof message - 1);
    }
    return 0;
}

/* ---- Writing the file ---- */

static result_t write_word(stream_t stream, uint32_t word) /* Acorn: 16AC8 */
{
    uint32_t done;

    return IO_SBlockWrite(&done, stream, sizeof word, &word);
}

static result_t write_piece(stream_t stream, uint32_t part, const struct dump_piece *piece,
                            const struct loader_information *information, address_t place)
{
    uint32_t done;

    switch (part) {
    case DUMP_PLACE:
        return IO_SBlockWrite(&done, stream, sizeof(struct environment), AT(place));
    case DUMP_ENTRY:
        return write_word(stream, information->entry);
    case DUMP_CODE:
        return write_word(stream, information->sections[SECTION_PURE].address);
    default:
        return IO_SBlockWrite(&done, stream, piece->length, AT(piece->address));
    }
}

/* Writes the table, and then what it says. Acorn: 16ADC */
static result_t write_file(stream_t stream, address_t table,
                           const struct loader_information *information, address_t place)
{
    const struct dump_header *header = AT(table);
    address_t next = table + (address_t)sizeof *header;
    uint32_t done;
    result_t result = IO_SBlockWrite(&done, stream, header->size, header);

    while (result >= 0 && next < table + header->size) {
        const struct dump_part *part = AT(next);

        next += sizeof *part;
        for (uint32_t i = 0; i < part->count && result >= 0; i++) {
            result = write_piece(stream, part->number, AT(next), information, place);
            next += sizeof(struct dump_piece);
        }
    }
    return result < 0 ? result : 0;
}

/* ---- For programs ---- */

/* FAULT: an error in closing the file is ignored, so the last of it may be missing. Acorn: 16E73 */
result_t Dump_Dump(const char *name, uint32_t count, uint32_t wanted, address_t place)
{
    struct loader_information information;
    address_t table;

    if (place == NIL) {
        wanted &= ~(1u << DUMP_PLACE);
    }
    Loader_GetProgramInfo(&information);
    result_t result = make_table(&table, wanted, &information, Machine_StackPointer());
    if (result < 0) {
        return result;
    }
    result = IO_FindOutput(name, count);
    if (result >= 0) {
        const stream_t stream = (stream_t)result;

        result = write_file(stream, table, &information, place);
        (void)IO_CloseStream(stream);
    }
    (void)Store_SystemDeallocate(table);
    return result;
}

/* Acorn: 16EE4 */
void Dump_XDump(const char *name, uint32_t count, uint32_t wanted, address_t place)
{
    result_t result = Dump_Dump(name, count, wanted, place);

    if (result < 0) {
        Handler_SystemSignal(result, X_ARGUMENTS);
    }
}
