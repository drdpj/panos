/* Panos 1.40 in freestanding C: the types, and the public procedures of each converted module.
   See STYLE.md for how names and comments work.

   Acorn wrote Panos in Modula-2. An open array is passed here as a pointer and a count of its
   elements, as Panos 1.4 does. (0.12 passed the highest index instead.) */
#ifndef PANOS_H
#define PANOS_H

#include <stdbool.h>
#include <stdint.h>

/* ---- Types ---- */

/* What most procedures return: negative for an error, and otherwise 0 or a useful number. */
typedef int32_t result_t;

/* An address inside Panos. It always has 32 bits. AT, in machine.h, makes a pointer from it. */
typedef uint32_t address_t;

/* The address that means "nothing". Acorn's Modula-2 used this and not 0. */
#define NIL ((address_t)0x80000000u)

/* ---- Errors ---- */

/* Each part of Panos that reports errors has a number. error_message.c has all their names. */
enum {
    FACILITY_CONVERT = 1,
    FACILITY_STORE = 2,
    FACILITY_IO = 3,
    FACILITY_LOADER = 4,
    FACILITY_TIME = 6,
    FACILITY_CONDITION = 7, /* Handler has two: this one for errors, */
    FACILITY_EVENT = 8,     /* and this one for events */
    FACILITY_GLOBAL_STRING = 9,
    FACILITY_CONTROL = 10, /* Program and Command */
    FACILITY_BBC = 12,
    FACILITY_KEY_STRING = 13,
    FACILITY_PARAMETER = 14,
    FACILITY_FILE = 15,
    FACILITY_PANOS = 16,
    FACILITY_ERROR = 18,
    FACILITY_WILD = 19,
    FACILITY_USER = 20,
};

/* An error's code holds the facility twice, as Acorn's does:
   F0000E00 + code + facility * 1000 + facility * 100000, all in hexadecimal. */
#define PANOS_ERROR(facility, code)                                                                \
    ((result_t)(0xF0000E00u + ((uint32_t)(code) & 0x1FFu) + ((uint32_t)(facility) << 12) +         \
                ((uint32_t)(facility) << 20)))

/* Panos's own error 1, "User string result buffer is too small". It can happen in any facility, so
   it holds that one too. The name is ours. Acorn: 004B9 */
#define PANOS_BUFFER_ERROR(facility)                                                               \
    ((result_t)(0xF0000E01u + ((uint32_t)FACILITY_PANOS << 12) + ((uint32_t)(facility) << 20)))

/* The errors of IO, the console and the other devices. The names are ours. */
enum {
    IO_NONE_SELECTED = 1,
    IO_BAD_STREAM = 2, /* it isn't open */
    IO_BAD_DEVICE = 3, /* there is no device with this name */
    IO_BAD_DATA = 4,
    IO_WRONG_OPERATION = 5, /* such as reading from the screen */
    IO_NO_STREAMS = 6,      /* this never happens: see open_stream in io.c */
    IO_WRONG_MODE = 7,      /* the device can't be opened in this way */
    IO_END_OF_FILE = 9,
    IO_PRINTER_FAILED = 10,
    IO_NO_ROOM = 12,
    IO_IN_USE = 17, /* the printer */
    IO_LINE_TOO_LONG = 18,
    IO_DEVICE_GONE = 19,
    IO_DEVICE_EXISTS = 20,
    IO_BAD_ALIAS = 22, /* it is a circle, or too long */
    IO_ESCAPE = 23,
};

/* The errors of the heap. The names are ours. */
enum {
    STORE_TOO_MANY_ENVIRONMENTS = 0,
    STORE_TOO_MANY_TAGS = 2,
    STORE_BAD_TAG = 3,
    STORE_FULL = 5,
    STORE_NO_LENGTH = 6,
    STORE_NOT_ALLOCATED = 7,
    STORE_BAD_SPLIT = 8,
    STORE_NO_MODULE_SPACE = 9,
    STORE_NOT_IN_HEAP = 10,
};

/* ---- Needed from modules that are not converted yet ---- */

/* Reports an index or value out of range, and stops the program. Acorn: 00145 */
void System_RangeError(uint32_t kind);

/* ---- Loader: loader.h has the rest ---- */

/* Calls a procedure for every module of the program that is running. Acorn: 04714 */
void Loader_ForEachModule(void (*procedure)(uint32_t module, void *argument), void *argument);

/* ---- Handler: handler.h has the rest ---- */

/* Signals an error to the program. "arguments" is how many words of arguments the caller had.
   Acorn: 0B1D4 */
void Handler_SystemSignal(result_t error, uint32_t arguments);

/* Whether an event is waiting to be given to the program, and the error that says so. Long work
   should end when one is. The names are ours. Acorn: +0C and +10 in module 32's variables */
extern uint32_t handler_event_waiting;
extern result_t handler_event_error;

/* ---- Error: numbers and messages for errors (error.c and others) ---- */

void Error_Initialise(void);
void Error_LoadTexts(void);
void Error_ForgetTexts(void);
result_t Error_WithText(uint32_t facility, uint32_t code, const char *text, uint32_t count);
result_t Error_FromBBC(uint32_t bbc_error);
result_t Error_FromBBCWithText(uint32_t bbc_error, const char *text, uint32_t count);
result_t Error_SetErrorInformation(result_t error, const char *text, uint32_t count);
result_t Error_GetErrorInformation(char *text, uint32_t count, uint32_t *length, result_t error);
void Error_ClearErrorInformationCache(void);
result_t Error_GetErrorMessage(char *facility, uint32_t facility_count, uint32_t *facility_length,
                               char *interface, uint32_t interface_count,
                               uint32_t *interface_length, char *message, uint32_t message_count,
                               uint32_t *message_length, result_t error);

/* The same, but an error is signalled and not returned. */
uint32_t Error_XGetErrorInformation(char *text, uint32_t count, result_t error);
uint32_t Error_XGetErrorMessage(char *facility, uint32_t facility_count, char *interface,
                                uint32_t interface_count, uint32_t *interface_length, char *message,
                                uint32_t message_count, uint32_t *message_length, result_t error);

/* ---- GlobalString: named strings that programs can set (global_string.c) ---- */

void GlobalString_Initialise(uint32_t size);
result_t GlobalString_GetGlobalString(char *value, uint32_t value_count, uint32_t *length,
                                      const char *name, uint32_t name_count);
result_t GlobalString_SetGlobalString(const char *name, uint32_t name_count, const char *value,
                                      uint32_t value_count);
result_t GlobalString_DeleteGlobalString(const char *name, uint32_t count);
result_t GlobalString_GetGlobalStringName(char *name, uint32_t count, uint32_t *length,
                                          uint32_t index);

/* The same, but an error is signalled and not returned. */
uint32_t GlobalString_XGetGlobalString(char *value, uint32_t value_count, const char *name,
                                       uint32_t name_count);
void GlobalString_XSetGlobalString(const char *name, uint32_t name_count, const char *value,
                                   uint32_t value_count);
void GlobalString_XDeleteGlobalString(const char *name, uint32_t count);
void GlobalString_XGetGlobalStringName(char *name, uint32_t count, uint32_t *length,
                                       uint32_t index);

/* ---- Storage: records for Panos itself (storage.c) ---- */

void Storage_Allocate(address_t *address, uint32_t size);
void Storage_Deallocate(address_t *address);

/* ---- String: strings and arrays of characters (string.c, string_compare.c) ---- */

/* The result of a comparison. There is no 1, as in the original. */
typedef enum {
    STRING_EQUAL = 0,
    STRING_LESS = 2,
    STRING_GREATER = 3,
} comparison_t;

char *String_New(uint32_t length);
void String_Dispose(char **s);
uint32_t String_LengthC(const char *s, uint32_t count);
uint32_t String_LengthS(const char *s);
void String_CopyCC(const char *from, uint32_t from_count, char *to, uint32_t to_count);
void String_CopySC(const char *from, char *to, uint32_t to_count);
char *String_CopyCS(const char *from, uint32_t count);
char *String_CopySS(const char *from);
char *String_ConcatSS(const char *a, const char *b);
char *String_ConcatCS(const char *a, uint32_t a_count, const char *b);
char *String_ConcatSC(const char *a, const char *b, uint32_t b_count);
void String_ConcatCC(const char *a, uint32_t a_count, const char *b, uint32_t b_count, char *to,
                     uint32_t to_count);
bool String_EqualCC(const char *a, uint32_t a_count, const char *b, uint32_t b_count);
bool String_EqualSS(const char *a, const char *b);
bool String_EqualCS(const char *a, uint32_t a_count, const char *b);
bool String_EqualNoCaseCC(const char *a, uint32_t a_count, const char *b, uint32_t b_count);
comparison_t String_CompareCC(const char *a, uint32_t a_count, const char *b, uint32_t b_count,
                              bool exact);
comparison_t String_CompareSS(const char *a, const char *b, bool exact);
comparison_t String_CompareCS(const char *a, uint32_t a_count, const char *b, bool exact);
bool String_FindC(const char *s, uint32_t count, char wanted, uint32_t *index);
bool String_FindS(const char *s, char wanted, uint32_t *index);
void String_ExtractCC(const char *s, uint32_t count, uint32_t from, uint32_t to, char *result,
                      uint32_t result_count);
char *String_ExtractSS(const char *s, uint32_t from, uint32_t to);

/* ---- Store: the heap (store.c and others) ---- */

struct heap_information {
    address_t base;             /* the first block */
    uint32_t size;              /* bytes in the whole heap, used or not */
    uint32_t free;              /* bytes free */
    uint32_t largest;           /* bytes in the largest free block */
    uint32_t free_module_space; /* the same two, for the space for module tables */
    uint32_t largest_module_space;
};

typedef void (*block_procedure_t)(address_t address, uint32_t size, void *argument);

/* The address after the last block in use. Programs can read it. */
extern address_t Store_CurrentHeapEnd;

void Store_Initialise(address_t modules_base, address_t modules_end, address_t heap_base,
                      address_t heap_top);

/* For programs. */
result_t Store_Allocate(address_t *address, int32_t size);
result_t Store_AllocateWithTag(address_t *address, uint32_t size, uint32_t tag);
result_t Store_Deallocate(address_t address);
result_t Store_DeallocateGroup(uint32_t tag);
result_t Store_DeallocateTop(address_t address, address_t split);
result_t Store_DeallocateBottom(address_t address, address_t split);
result_t Store_GetNewTag(void);
result_t Store_ReturnTag(uint32_t tag);
result_t Store_SetStoreTag(uint32_t tag);
result_t Store_SetHeapEnd(address_t end);
result_t Store_ResetHeapEnd(void);
result_t Store_GetStoreInformation(struct heap_information *information);

/* For Panos itself. */
result_t Store_SystemAllocate(address_t *address, int32_t size);
result_t Store_SystemAllocateHere(address_t *address, int32_t size);
result_t Store_SystemAllocateWithTag(address_t *address, uint32_t size, uint32_t tag);
result_t Store_SystemAllocateModule(address_t *address);
result_t Store_SystemDeallocate(address_t address);
void Store_SystemDeallocateTop(address_t address, address_t split);
void Store_SystemDeallocateBottom(address_t address, address_t split);
result_t Store_GetNewSystemTag(void);
result_t Store_ReturnSystemTag(uint32_t tag);
result_t Store_PushEnvironment(void);
void Store_PopEnvironment(void);
void Store_ForEachBlock(block_procedure_t procedure, void *argument);
void Store_DescribeUsedChain(void);

/* The same as those for programs, but an error is signalled and not returned. */
address_t Store_XAllocate(int32_t size);
address_t Store_XAllocateWithTag(uint32_t size, uint32_t tag);
void Store_XDeallocate(address_t address);
void Store_XDeallocateGroup(uint32_t tag);
void Store_XDeallocateTop(address_t address, address_t split);
void Store_XDeallocateBottom(address_t address, address_t split);
uint32_t Store_XGetNewTag(void);
void Store_XReturnTag(uint32_t tag);
void Store_XSetStoreTag(uint32_t tag);
void Store_XSetHeapEnd(address_t end);
void Store_XResetHeapEnd(void);
void Store_XGetStoreInformation(struct heap_information *information);

/* ---- Convert: numbers and Booleans to and from strings (convert.c) ---- */

result_t Convert_StringToInteger(int32_t *number, const char *s, uint32_t count);
result_t Convert_StringToCardinal(uint32_t *number, const char *s, uint32_t count);
result_t Convert_StringToBoolean(uint32_t *value, const char *s, uint32_t count);
result_t Convert_IntegerToString(char *s, uint32_t count, uint32_t *length, int32_t number,
                                 uint32_t base);
result_t Convert_CardinalToString(char *s, uint32_t count, uint32_t *length, uint32_t number,
                                  uint32_t base);
result_t Convert_BooleanToString(char *s, uint32_t count, uint32_t *length, uint32_t value);

/* The same, but an error is signalled and not returned. */
int32_t Convert_XStringToInteger(const char *s, uint32_t count);
uint32_t Convert_XStringToCardinal(const char *s, uint32_t count);
uint32_t Convert_XStringToBoolean(const char *s, uint32_t count);
uint32_t Convert_XIntegerToString(char *s, uint32_t count, int32_t number, uint32_t base);
uint32_t Convert_XCardinalToString(char *s, uint32_t count, uint32_t number, uint32_t base);
uint32_t Convert_XBooleanToString(char *s, uint32_t count, uint32_t value);

/* ---- Console: the screen and keyboard (console.c) ----
   io.h has the streams that programs use to reach them. */

void Console_Initialise(void);
void Console_ForgetKey(void);
void Console_DiscardLine(void);
uint32_t Console_LineLeft(void);
result_t Console_Get(bool take);
result_t Console_Put(uint8_t c);
result_t Console_GetRaw(bool take);
result_t Console_PutRaw(uint8_t c);

/* ---- Debug: messages for when the rest of Panos can't be trusted (debug.c) ---- */

void Debug_SetOutput(void (*procedure)(uint8_t c));
void Debug_WriteS(const char *s, uint32_t count);
void Debug_WriteHex(uint32_t number, int32_t width);
void Debug_WriteInt(int32_t number, int32_t width);
void Debug_Writeln(void);
void Debug_Panic(const char *message, uint32_t count);
void Debug_InitialisationFails(const char *module, uint32_t module_count, const char *cause,
                               uint32_t cause_count);

#endif
