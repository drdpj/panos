/* BBC: the BBC Micro's own calls, for programs. From Panos 1.40, module 45 (14560 to 146E3), and
   parts of module 24. */
#include "bbc.h"
#include "file.h"
#include "io.h"
#include "machine.h"

enum {
    BYTE_MASK = 0xFF,
    /* How many words of arguments the X versions have. */
    BYTE_ARGUMENTS = 5,
    WORD_ARGUMENTS = 2,
    FILE_ARGUMENTS = 4,
};

/* What OS_FILE can be asked to do. */
enum {
    OSFILE_SAVE = 0,
    OSFILE_SET_ALL = 1,
    OSFILE_SET_LOAD = 2,
    OSFILE_SET_EXECUTE = 3,
    OSFILE_SET_ATTRIBUTES = 4,
    OSFILE_READ = 5,
    OSFILE_DELETE = 6,
    OSFILE_LOAD = 255,
};

/* Acorn: 14560 */
result_t BBC_OSByte(uint32_t *x_after, uint32_t *y_after, uint32_t *carry, uint32_t a, uint32_t x,
                    uint32_t y)
{
    result_t result = Machine_OSByte(a & BYTE_MASK, &x, &y, carry);

    if (result < 0) {
        return result;
    }
    *x_after = x & BYTE_MASK;
    *y_after = y & BYTE_MASK;
    return 0;
}

/* The original allows for the first version of Pandora, which put the length of a block in front of
   it. Acorn: 145C3 */
result_t BBC_OSWord(uint32_t a, uint8_t *block)
{
    return Machine_OSWord(a & BYTE_MASK, block);
}

/* ---- OS_FILE ---- */

result_t BBC_FindAddress(address_t *address, uint32_t length, const char *name, uint32_t count)
{
    const address_t highest = 0xFFFFFF; /* the 32016 has addresses of 24 bits */

    if (*address <= highest) {
        return 0;
    }
    uint8_t *found = Machine_IOMemory(*address, length);
    if (!found) {
        return Error_WithText(FACILITY_IO, IO_WRONG_OPERATION, name, count);
    }
    *address = ADDRESS_OF(found);
    return 0;
}

static result_t save(const char *name, uint32_t count, const struct osfile_block *block)
{
    struct file_information information;
    struct time_stamp date;
    address_t start = block->start;
    const uint32_t length = block->end - block->start;
    result_t result = BBC_FindAddress(&start, length, name, count);

    if (result >= 0) {
        result = File_SaveFile(name, count, length, start);
    }
    if (result >= 0) {
        result = File_GetFileInformation(&information, &date, name, count);
    }
    if (result < 0) {
        return result;
    }
    information.load = block->load;
    information.execute = block->execute;
    result = File_SetFileInformation(name, count, &information, &date);
    return result < 0 ? result : FILE_IS_FILE;
}

/* If the lowest byte of the execution address is 0, the file goes where the block says, and
   otherwise to its own load address. */
static result_t load(const char *name, uint32_t count, const struct osfile_block *block,
                     const struct file_information *information)
{
    const bool here = (block->execute & BYTE_MASK) == 0;
    address_t address = here ? block->load : information->load;
    const result_t result = BBC_FindAddress(&address, information->length, name, count);

    return result < 0 ? result : File_LoadFile(name, count, information->length, address);
}

/* Changes some of what is known about a file. */
static result_t change(uint32_t action, const char *name, uint32_t count,
                       const struct osfile_block *block, struct file_information *information,
                       const struct time_stamp *date)
{
    if (action == OSFILE_SET_ALL || action == OSFILE_SET_LOAD) {
        information->load = block->load;
    }
    if (action == OSFILE_SET_ALL || action == OSFILE_SET_EXECUTE) {
        information->execute = block->execute;
    }
    if (action == OSFILE_SET_ALL || action == OSFILE_SET_ATTRIBUTES) {
        information->attributes = block->end;
    }
    return File_SetFileInformation(name, count, information, date);
}

/* Returns what the file is, or 0 if there is none.

   DIFFERENT: the original gives this to the BBC Micro's filing system, with the file's name as it
   is on the disc. This uses File instead, so it works with any kind of disc. Acorn: 07CFD, 14633 */
result_t BBC_OSFile(uint32_t action, const char *name, uint32_t count, struct osfile_block *block)
{
    struct file_information information = {0};
    struct time_stamp date;

    if (action == OSFILE_SAVE) {
        return save(name, count, block);
    }
    result_t kind = File_GetFileInformation(&information, &date, name, count);
    if (kind <= 0) {
        return kind;
    }
    result_t result = 0;
    if (action == OSFILE_LOAD) {
        result = load(name, count, block, &information);
    } else if (action == OSFILE_DELETE) {
        result = File_DeleteFile(name, count);
    } else if (action != OSFILE_READ) {
        result = change(action, name, count, block, &information, &date);
    }
    block->load = information.load;
    block->execute = information.execute;
    block->start = information.length;
    block->end = information.attributes;
    return result < 0 ? result : kind;
}

/* ---- Those that signal errors ---- */

/* Acorn: 14648 */
uint32_t BBC_XOSByte(uint32_t *x_after, uint32_t *y_after, uint32_t a, uint32_t x, uint32_t y)
{
    uint32_t carry = 0;
    result_t result = BBC_OSByte(x_after, y_after, &carry, a, x, y);

    if (result < 0) {
        Handler_SystemSignal(result, BYTE_ARGUMENTS);
    }
    return carry;
}

/* Acorn: 14674 */
void BBC_XOSWord(uint32_t a, uint8_t *block)
{
    result_t result = BBC_OSWord(a, block);

    if (result < 0) {
        Handler_SystemSignal(result, WORD_ARGUMENTS);
    }
}

/* Acorn: 1468F */
uint32_t BBC_XOSFile(uint32_t action, const char *name, uint32_t count, struct osfile_block *block)
{
    result_t result = BBC_OSFile(action, name, count, block);

    if (result < 0) {
        Handler_SystemSignal(result, FILE_ARGUMENTS);
    }
    return (uint32_t)result;
}
