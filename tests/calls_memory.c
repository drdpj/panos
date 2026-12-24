/* The memory that the recorded calls use.

   Acorn's code and the C must leave the same bytes in it. The one exception is the address of a
   procedure, which can't be the same. So each address that is known is replaced by a number before
   the CRC is worked out.

   That can't be done for an address of which only a part is left, after its record was given back
   and the store was used again for something shorter. So after each call of IO, the free blocks of
   the heap are cleared. */
#include "../panos/port_devices.h"
#include "../panos/store_device_private.h"
#include "calls.h"

enum {
    MEMORY_BASE = 0x60000, /* its address in the 32016 */
    MEMORY_SIZE = 0x4000,
    HEAP = 0x60400, /* the first block. calls_original.py has these two */
    HEAP_END = 0x62C00,
    FIRST_PROCEDURE = 0x0ACE0000, /* what replaces the first of the procedures */
};

static union {
    uint8_t bytes[MEMORY_SIZE];
    uint32_t words[MEMORY_SIZE / 4];
} memory __attribute__((aligned(16)));

/* The procedures, and two variables of Handler, whose addresses may be in the memory.
   io_original.py, stream_original.py and handler_original.py have the same list. */
enum {
    PROCEDURE_COUNT = 24,
};

static address_t procedures[PROCEDURE_COUNT];
static address_t lowest_procedure;
static address_t highest_procedure;

static void find_procedures(void)
{
    const address_t found[PROCEDURE_COUNT] = {
        ADDRESS_OF(IO_NotOpen),          ADDRESS_OF(IO_DeviceGone),
        ADDRESS_OF(Null_Driver),         ADDRESS_OF(Null_Stream),
        ADDRESS_OF(Console_Driver),      ADDRESS_OF(Console_Stream),
        ADDRESS_OF(Console_RefuseRead),  ADDRESS_OF(Console_ReadEnd),
        ADDRESS_OF(Console_RefuseWrite), ADDRESS_OF(Console_Get),
        ADDRESS_OF(Console_GetRaw),      ADDRESS_OF(Console_Put),
        ADDRESS_OF(Console_PutRaw),      ADDRESS_OF(calls_driver),
        ADDRESS_OF(calls_stream),        ADDRESS_OF(File_Stream),
        ADDRESS_OF(&handler_unused),     ADDRESS_OF(&handler_first_frame),
        ADDRESS_OF(StoreDevice_Driver),  ADDRESS_OF(StoreDevice_Stream),
        ADDRESS_OF(Printer_Driver),      ADDRESS_OF(Printer_Stream),
        ADDRESS_OF(Serial_Driver),       ADDRESS_OF(Serial_Stream),
    };

    lowest_procedure = found[0];
    highest_procedure = found[0];
    for (uint32_t i = 0; i < PROCEDURE_COUNT; i++) {
        procedures[i] = found[i];
        lowest_procedure = found[i] < lowest_procedure ? found[i] : lowest_procedure;
        highest_procedure = found[i] > highest_procedure ? found[i] : highest_procedure;
    }
}

/* Replaces the address of a procedure. Nearly every word is outside the range of them all. */
static uint32_t translate(uint32_t word)
{
    if (word < lowest_procedure || word > highest_procedure) {
        return word;
    }
    for (uint32_t i = 0; i < PROCEDURE_COUNT; i++) {
        if (word == procedures[i]) {
            return FIRST_PROCEDURE + i;
        }
    }
    return word;
}

/* Makes Panos's addresses reach the memory, or puts them back as they were. */
void calls_use_memory(bool use)
{
    static uint8_t *old_base;

    if (use) {
        old_base = Machine_Base;
        Machine_Base = (uint8_t *)((uintptr_t)&memory - MEMORY_BASE);
        find_procedures();
    } else {
        Machine_Base = old_base;
    }
}

/* Fills the memory with a pattern, so that a byte that is changed by mistake shows. */
void calls_fill_memory(void)
{
    for (uint32_t i = 0; i < MEMORY_SIZE; i++) {
        memory.bytes[i] = (uint8_t)((i * 167) + ((i >> 8) * 13));
    }
}

void calls_poke(address_t address, const char *bytes, uint32_t count)
{
    char *to = AT(address);

    for (uint32_t i = 0; i < count; i++) {
        to[i] = bytes[i];
    }
}

/* Clears every free block of the heap, but not its header. */
void calls_clear_free_blocks(void)
{
    address_t block = HEAP;

    while (block != NIL) {
        const uint32_t *header = AT(block); /* the next block, and bit 0 is set if it is used */
        address_t end = header[0] == NIL ? (address_t)HEAP_END : header[0];

        for (address_t i = block + 8; (header[1] & 1) == 0 && i < end; i++) {
            *(uint8_t *)AT(i) = 0;
        }
        block = header[0];
    }
}

/* The CRC-32 of one byte. */
static uint32_t crc_of_byte(uint32_t byte)
{
    uint32_t crc = byte;

    for (int bit = 0; bit < 8; bit++) {
        crc = (crc & 1) != 0 ? crc >> 1 ^ 0xEDB88320u : crc >> 1;
    }
    return crc;
}

/* Goes on with a CRC for one more word. This does four bytes at once, with a table for each, as
   there are gigabytes to do. */
static uint32_t add_word(uint32_t crc, uint32_t word)
{
    static uint32_t tables[4][256];

    if (tables[0][1] == 0) {
        for (uint32_t i = 0; i < 256; i++) {
            tables[0][i] = crc_of_byte(i);
        }
        for (uint32_t i = 0; i < 3 * 256; i++) {
            uint32_t before = tables[i / 256][i % 256];

            tables[(i / 256) + 1][i % 256] = tables[0][before & 255] ^ before >> 8;
        }
    }
    crc ^= word;
    return tables[3][crc & 255] ^ tables[2][crc >> 8 & 255] ^ tables[1][crc >> 16 & 255] ^
           tables[0][crc >> 24];
}

/* The CRC-32 of the memory, as Python's zlib works it out. It can also have IO's variables, as if
   they came after the memory. */
uint32_t calls_crc(bool with_io)
{
    const uint32_t variables[] = {
        io_environment, io_input, io_output, io_control, io_error, io_null_stream,
    };
    uint32_t crc = 0xFFFFFFFFu;

    for (uint32_t i = 0; i < MEMORY_SIZE / 4; i++) {
        crc = add_word(crc, translate(memory.words[i]));
    }
    for (uint32_t i = 0; with_io && i < sizeof variables / sizeof *variables; i++) {
        crc = add_word(crc, variables[i]);
    }
    return ~crc;
}
