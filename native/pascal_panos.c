/* The procedures of Panos that Pascal programs can import, with -extend. Acorn's modules for Pascal
   have them all, and here are those for streams, the clock and the BBC Micro's calls. */
#include "../panos/bbc.h"
#include "../panos/time_and_date.h"
#include "pascal_library.h"

/* The name's address and its length. The compiler passes the address, although it is an array. */
uint32_t pascal_find_input(const uint32_t *arguments)
{
    return (uint32_t)IO_FindInput(AT(arguments[0]), arguments[1]);
}

uint32_t pascal_find_output(const uint32_t *arguments)
{
    return (uint32_t)IO_FindOutput(AT(arguments[0]), arguments[1]);
}

uint32_t pascal_close_stream(const uint32_t *arguments)
{
    return (uint32_t)IO_CloseStream(arguments[0]);
}

uint32_t pascal_read_byte(const uint32_t *arguments)
{
    return (uint32_t)IO_SReadByte(arguments[0]);
}

uint32_t pascal_write_byte(const uint32_t *arguments)
{
    return (uint32_t)IO_SWriteByte(arguments[0], arguments[1]);
}

/* A place for the time, its size, and a place for the length. */
uint32_t pascal_time(const uint32_t *arguments)
{
    return (uint32_t)TimeAndDate_Time(AT(arguments[0]), arguments[1], AT(arguments[2]));
}

/* Places for Y and the carry, a boolean, and then A, X and Y. The result is X. */
uint32_t pascal_os_byte(const uint32_t *arguments)
{
    uint32_t x = 0;

    *(uint8_t *)AT(arguments[1]) =
        BBC_XOSByte(&x, AT(arguments[0]), arguments[2], arguments[3], arguments[4]) != 0;
    return x;
}

uint32_t pascal_os_word(const uint32_t *arguments)
{
    return (uint32_t)BBC_OSWord(arguments[0], AT(arguments[1]));
}
