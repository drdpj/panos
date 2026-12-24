/* What Panos needs from the machine, for any machine that starts by itself. panos/machine.h
   describes the calls. Most go to the I/O processor in io/, and those for files to disc/. */
#include "../disc/filing_open.h"
#include "../hardware/hardware.h"
#include "../io/io_calls.h"
#include "../io/io_ports.h"
#include "../io/io_screen.h"
#include "../programs/running.h"
#include "../tests/script.h"
#include "system.h"

const struct script *script;

address_t Machine_StackPointer(void)
{
    if (script && script->stack) {
        return script->stack();
    }
    return running_stack_pointer();
}

void Machine_Stop(void)
{
    if (script && script->stop) {
        script->stop();
    }
    hardware_hold_interrupts();
    io_vdu_refresh(); /* the clock would have done this */
    hardware_stop();
}

void Machine_WriteChar(uint8_t c)
{
    if (script && script->write) {
        script->write(c);
    } else {
        io_write_character(c);
    }
}

result_t Machine_OSByte(uint32_t a, uint32_t *x, uint32_t *y, uint32_t *carry)
{
    if (script && script->byte) {
        return script->byte(a, x, y, carry);
    }
    return io_byte(a, x, y, carry);
}

result_t Machine_OSWord(uint32_t a, uint8_t *block)
{
    return io_word(a, block);
}

uint8_t *Machine_IOMemory(address_t address, uint32_t length)
{
    return io_find(address, length);
}

static uint32_t last_error; /* 0 if there has been none */

void system_set_error(uint32_t number)
{
    last_error = number;
}

/* The only errors here are those of the filing systems. */
uint32_t Machine_LastError(char *text, uint32_t size)
{
    if (script && script->last_error) {
        return script->last_error(text, size);
    }
    if (last_error == 0) {
        return 0;
    }

    const char *message = filing_error_text(last_error);
    uint32_t length = 0;
    for (; message[length] && length < size; length++) {
        text[length] = message[length];
    }
    return length;
}

/* ---- Files, which disc/ has ---- */

result_t Machine_ReadFile(uint32_t file, uint32_t offset, uint32_t length, void *to, uint32_t *done)
{
    return script ? script->read_file(file, offset, length, to, done)
                  : filing_open_read(file, offset, length, to, done);
}

result_t Machine_WriteFile(uint32_t file, uint32_t offset, uint32_t length, const void *from)
{
    return script ? script->write_file(file, offset, length, from)
                  : filing_open_write(file, offset, length, from);
}

result_t Machine_FileLength(uint32_t file, uint32_t *length)
{
    return script ? script->file_length(file, length) : filing_open_length(file, length);
}

result_t Machine_FlushFile(uint32_t file)
{ /* every write has gone to the disc */
    return script ? script->flush_file(file) : 0;
}

result_t Machine_CloseFile(uint32_t file)
{
    return script ? script->close_file(file) : filing_open_close(file);
}
