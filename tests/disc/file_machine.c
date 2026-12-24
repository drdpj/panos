/* What Panos needs from the machine, for file_tool.c: only files and a clock. */
#include "../../disc/filing_open.h"
#include "../../panos/machine.h"
#include "../script.h"
#include "file_tool.h"
#include <stdio.h>
#include <stdlib.h>

static uint8_t memory[FILE_TOOL_MEMORY] __attribute__((aligned(16)));
const struct script *script;
uint8_t *Machine_Base = memory;

void Machine_WriteChar(uint8_t c)
{
    (void)fputc(c, stderr);
}

result_t Machine_OSByte(uint32_t a, uint32_t *x, uint32_t *y, uint32_t *carry)
{
    (void)a;
    (void)x;
    (void)y;
    *carry = 0;
    return 0;
}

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
    (void)text;
    (void)size;
    return 0;
}

/* It is always the same time, in 1986. */
void Machine_ReadClock(struct time_stamp *stamp)
{
    stamp->low = 0x8B4C1100;
    stamp->high = 0x3F;
}

void Machine_SetClock(const struct time_stamp *stamp)
{
    (void)stamp;
}

result_t Machine_ReadFile(uint32_t file, uint32_t offset, uint32_t length, void *to, uint32_t *done)
{
    return filing_open_read(file, offset, length, to, done);
}

result_t Machine_WriteFile(uint32_t file, uint32_t offset, uint32_t length, const void *from)
{
    return filing_open_write(file, offset, length, from);
}

result_t Machine_FileLength(uint32_t file, uint32_t *length)
{
    return filing_open_length(file, length);
}

result_t Machine_FlushFile(uint32_t file)
{
    (void)file;
    return 0;
}

result_t Machine_CloseFile(uint32_t file)
{
    return filing_open_close(file);
}

address_t Machine_StackPointer(void)
{
    return FILE_TOOL_MEMORY;
}

void Machine_Stop(void)
{
    exit(EXIT_FAILURE);
}
