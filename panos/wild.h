/* Wild: patterns with '*' and '?' that match names. */
#ifndef WILD_H
#define WILD_H

#include "panos.h"

result_t Wild_Match(uint32_t *matched, const char *pattern, uint32_t pattern_count,
                    const char *name, uint32_t name_count);
result_t Wild_Replace(char *text, uint32_t count, uint32_t *length, const char *old,
                      uint32_t old_count, const char *name, uint32_t name_count, const char *new,
                      uint32_t new_count);

/* The same, but an error is signalled and not returned. */
bool Wild_XMatch(const char *pattern, uint32_t pattern_count, const char *name,
                 uint32_t name_count);
uint32_t Wild_XReplace(char *text, uint32_t count, const char *old, uint32_t old_count,
                       const char *name, uint32_t name_count, const char *new, uint32_t new_count);

#endif
