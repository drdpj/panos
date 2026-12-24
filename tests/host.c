/* The tests as an ordinary program. There is no machine here, only the script. */
#include "script.h"
#include "tests.h"
#include <stdio.h>
#include <stdlib.h>

const struct script *script;
uint8_t *Machine_Base;

void Machine_WriteChar(uint8_t c)
{
    script->write(c);
}

result_t Machine_OSByte(uint32_t a, uint32_t *x, uint32_t *y, uint32_t *carry)
{
    return script->byte(a, x, y, carry);
}

/* The recordings don't have any. */
result_t Machine_OSWord(uint32_t a, uint8_t *block)
{
    (void)a;
    (void)block;
    return 0;
}

uint8_t *Machine_IOMemory(address_t address, uint32_t length)
{
    (void)address;
    (void)length;
    return 0;
}

uint32_t Machine_LastError(char *text, uint32_t size)
{
    return script->last_error(text, size);
}

void Machine_ReadClock(struct time_stamp *stamp)
{
    script->read_clock(stamp);
}

void Machine_SetClock(const struct time_stamp *stamp)
{
    script->set_clock(stamp);
}

result_t Machine_ReadFile(uint32_t file, uint32_t offset, uint32_t length, void *to, uint32_t *done)
{
    return script->read_file(file, offset, length, to, done);
}

result_t Machine_WriteFile(uint32_t file, uint32_t offset, uint32_t length, const void *from)
{
    return script->write_file(file, offset, length, from);
}

result_t Machine_FileLength(uint32_t file, uint32_t *length)
{
    return script->file_length(file, length);
}

result_t Machine_FlushFile(uint32_t file)
{
    return script->flush_file(file);
}

result_t Machine_CloseFile(uint32_t file)
{
    return script->close_file(file);
}

address_t Machine_StackPointer(void)
{
    return script->stack();
}

void Machine_Stop(void)
{
    if (script && script->stop) {
        script->stop();
    }
    abort();
}

static void put(const char *s)
{
    (void)fputs(s, stdout);
}

int main(void)
{
    return run_tests(put, EVERY_SHARE) ? EXIT_SUCCESS : EXIT_FAILURE;
}
