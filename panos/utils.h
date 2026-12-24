/* Utils: small jobs on lines of text. 0.12 had a module with this name. */
#ifndef UTILS_H
#define UTILS_H

#include "panos.h"

bool Utils_ExtractElement(const char *text, uint32_t count, uint32_t *index, char *element,
                          uint32_t element_count);
bool Utils_HasExtension(const char *name, uint32_t count);
void Utils_AddExtension(const char *name, uint32_t count, const char *extension, char *to,
                        uint32_t to_count);

#endif
