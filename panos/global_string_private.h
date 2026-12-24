/* What the files of GlobalString share. The names are ours. */
#ifndef GLOBAL_STRING_PRIVATE_H
#define GLOBAL_STRING_PRIVATE_H

#include "machine.h"

/* global_string_store.c. "at" is the place of a name or value in the store. */
bool GlobalString_AllocateStore(uint32_t size);
bool GlobalString_BeginsWith(const char *name, uint32_t count, const char *beginning);
bool GlobalString_Lengthen(char *name, uint32_t count);
bool GlobalString_IsItem(uint32_t at);
uint32_t GlobalString_AfterItem(uint32_t at);
bool GlobalString_Find(const char *name, uint32_t count, uint32_t *at);
void GlobalString_Remove(uint32_t at);
bool GlobalString_Add(const char *name, uint32_t name_count, const char *value,
                      uint32_t value_count);
bool GlobalString_CopyItem(uint32_t at, char *to, uint32_t count);

#endif
