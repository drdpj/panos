/* A disc image in a file, for the tools in this folder. */
#ifndef IMAGE_H
#define IMAGE_H

#include "../../disc/filing.h"

/* There can be only one image. They return false if it fails. */
bool image_open(const char *name, struct block_device *device);
bool image_close(void);

/* From now on, only this many writes work. The rest are lost, as if the machine had stopped. */
void image_fail_after(long writes);

#endif
