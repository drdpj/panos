/* What Panos needs from the machine under it. In 1.4 these were calls to Pandora and, through it,
   to the BBC Micro. x86/ supplies them for a PC, and tests/ has versions of its own. */
#ifndef MACHINE_H
#define MACHINE_H

#include "time_and_date.h"

/* Writes a character to the VDU drivers, which obey the BBC Micro's control codes. */
void Machine_WriteChar(uint8_t c);

/* OS_BYTE number a. x and y are given, and returned, as bytes. *carry is set to 0 or 1.
   Returns a negative number if the call fails. */
result_t Machine_OSByte(uint32_t a, uint32_t *x, uint32_t *y, uint32_t *carry);

/* OS_WORD number a, with its block. Only programs use this. Returns a negative number if the call
   fails. */
result_t Machine_OSWord(uint32_t a, uint8_t *block);

/* The I/O processor's memory, at an address with 16_FFFF above it. Returns null if some of it isn't
   there. */
uint8_t *Machine_IOMemory(address_t address, uint32_t length);

/* Gets the message of the last error that the machine reported, without a zero byte after it.
   Returns its length. */
uint32_t Machine_LastError(char *text, uint32_t size);

/* The clock counts hundredths of a second, in 5 bytes. Until it is set it can hold anything. The
   original uses OS_WORD 1 and 2. Acorn: 00D5F, 00D7D */
void Machine_ReadClock(struct time_stamp *stamp);
void Machine_SetClock(const struct time_stamp *stamp);

/* Files that are open. A driver opens them, and gives each a number. panos/file_stream.c does the
   rest. A read stops at the end of the file, and *done is how much was read. A write can go past
   the end. The original used OS_GBPB, OS_ARGS and OS_FIND. Acorn: 0BF59, 0BE7E, 0BE52 */
result_t Machine_ReadFile(uint32_t file, uint32_t offset, uint32_t length, void *to,
                          uint32_t *done);
result_t Machine_WriteFile(uint32_t file, uint32_t offset, uint32_t length, const void *from);
result_t Machine_FileLength(uint32_t file, uint32_t *length);
result_t Machine_FlushFile(uint32_t file);
result_t Machine_CloseFile(uint32_t file);

/* The lowest address of the program's stack. The heap must stay below it. */
address_t Machine_StackPointer(void);

/* Panos can't go on. This does not return. */
void Machine_Stop(void);

/* Where Panos's address 0 is. It is a null pointer on x86. The tests also run as an ordinary
   program with 64-bit pointers, where a 32-bit address can't reach everything by itself. */
extern uint8_t *Machine_Base;

/* The address is taken as a signed number, so that the tests can reach their own procedures, which
   may be below Machine_Base. On x86 that makes no difference. */
#define AT(address) ((void *)((uintptr_t)Machine_Base + (uintptr_t)(intptr_t)(int32_t)(address)))
#define ADDRESS_OF(pointer) ((address_t)((uintptr_t)(pointer) - (uintptr_t)Machine_Base))

#endif
