/* Files that are open. Panos knows each by a number, from 1 up. The streams in panos/file_stream.c
   use these, through machine.h.

   Every write goes to the disc at once. A file that is open for writing can't be opened again, and
   nor can one that is being read be opened for writing. */
#ifndef FILING_OPEN_H
#define FILING_OPEN_H

#include "filing.h"

/* Opens a file that is there. Returns its number. */
result_t filing_open(struct volume *volume, const char *path, bool writes);

/* Is this file open, or any file inside this directory? */
bool filing_is_open(const struct volume *volume, const char *path);

/* These return errors in Panos's way. A read stops at the end of the file, and *done is how much
   it read. A write after the end puts zeros between. */
result_t filing_open_read(uint32_t number, uint32_t offset, uint32_t length, void *to,
                          uint32_t *done);
result_t filing_open_write(uint32_t number, uint32_t offset, uint32_t length, const void *from);
result_t filing_open_length(uint32_t number, uint32_t *length);
result_t filing_open_close(uint32_t number);

#endif
