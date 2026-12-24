/* Makes the recorded calls of String and Debug. calls.h explains them. */
#include "calls.h"

/* The original's null string is NIL. */
static uint32_t address_of(const char *s)
{
    return s ? ADDRESS_OF(s) : NIL;
}

/* Disposes of the string that a variable of the original points to. */
static void dispose(address_t variable)
{
    address_t *address = AT(variable);
    char *s = *address == NIL ? 0 : AT(*address);

    String_Dispose(&s);
    *address = address_of(s);
}

/* Making, copying and joining strings. */
static bool call_making(const struct call *call, uint32_t *result)
{
    const uint32_t *a = call->arguments;

    switch (call->procedure) {
    case P_String_New:
        *result = address_of(String_New(a[0]));
        break;
    case P_String_Dispose:
        dispose(a[0]);
        break;
    case P_String_CopyCC:
        String_CopyCC(AT(a[0]), a[1], AT(a[2]), a[3]);
        break;
    case P_String_CopySC:
        String_CopySC(AT(a[0]), AT(a[1]), a[2]);
        break;
    case P_String_CopyCS:
        *result = address_of(String_CopyCS(AT(a[0]), a[1]));
        break;
    case P_String_CopySS:
        *result = address_of(String_CopySS(AT(a[0])));
        break;
    case P_String_ConcatSS:
        *result = address_of(String_ConcatSS(AT(a[0]), AT(a[1])));
        break;
    case P_String_ConcatCS:
        *result = address_of(String_ConcatCS(AT(a[0]), a[1], AT(a[2])));
        break;
    case P_String_ConcatSC:
        *result = address_of(String_ConcatSC(AT(a[0]), AT(a[1]), a[2]));
        break;
    case P_String_ConcatCC:
        String_ConcatCC(AT(a[0]), a[1], AT(a[2]), a[3], AT(a[4]), a[5]);
        break;
    default:
        return false;
    }
    return true;
}

/* Comparing strings. */
static bool call_comparing(const struct call *call, uint32_t *result)
{
    const uint32_t *a = call->arguments;

    switch (call->procedure) {
    case P_String_EqualCC:
        *result = (uint32_t)String_EqualCC(AT(a[0]), a[1], AT(a[2]), a[3]);
        break;
    case P_String_EqualSS:
        *result = (uint32_t)String_EqualSS(AT(a[0]), AT(a[1]));
        break;
    case P_String_EqualCS:
        *result = (uint32_t)String_EqualCS(AT(a[0]), a[1], AT(a[2]));
        break;
    case P_String_EqualNoCaseCC:
        *result = (uint32_t)String_EqualNoCaseCC(AT(a[0]), a[1], AT(a[2]), a[3]);
        break;
    case P_String_CompareCC:
        *result = (uint32_t)String_CompareCC(AT(a[0]), a[1], AT(a[2]), a[3], a[4] != 0);
        break;
    case P_String_CompareSS:
        *result = (uint32_t)String_CompareSS(AT(a[0]), AT(a[1]), a[2] != 0);
        break;
    case P_String_CompareCS:
        *result = (uint32_t)String_CompareCS(AT(a[0]), a[1], AT(a[2]), a[3] != 0);
        break;
    default:
        return false;
    }
    return true;
}

/* Finding out about strings, and extracting. */
static bool call_finding(const struct call *call, uint32_t *result)
{
    const uint32_t *a = call->arguments;

    switch (call->procedure) {
    case P_String_LengthC:
        *result = String_LengthC(AT(a[0]), a[1]);
        break;
    case P_String_LengthS:
        *result = String_LengthS(AT(a[0]));
        break;
    case P_String_FindC:
        *result = (uint32_t)String_FindC(AT(a[0]), a[1], (char)a[2], AT(a[3]));
        break;
    case P_String_FindS:
        *result = (uint32_t)String_FindS(AT(a[0]), (char)a[1], AT(a[2]));
        break;
    case P_String_ExtractCC:
        String_ExtractCC(AT(a[0]), a[1], a[2], a[3], AT(a[4]), a[5]);
        break;
    case P_String_ExtractSS:
        *result = address_of(String_ExtractSS(AT(a[0]), a[1], a[2]));
        break;
    default:
        return false;
    }
    return true;
}

/* Debug. None of these has a result. */
static bool call_debug(const struct call *call)
{
    const uint32_t *a = call->arguments;

    switch (call->procedure) {
    case P_Debug_WriteS:
        Debug_WriteS(AT(a[0]), a[1]);
        break;
    case P_Debug_WriteHex:
        Debug_WriteHex(a[0], (int32_t)a[1]);
        break;
    case P_Debug_WriteInt:
        Debug_WriteInt((int32_t)a[0], (int32_t)a[1]);
        break;
    case P_Debug_Writeln:
        Debug_Writeln();
        break;
    case P_Debug_Panic:
        Debug_Panic(AT(a[0]), a[1]);
        break;
    default:
        return false;
    }
    return true;
}

bool calls_string(const struct call *call, uint32_t *result)
{
    return call_making(call, result) || call_comparing(call, result) ||
           call_finding(call, result) || call_debug(call);
}
