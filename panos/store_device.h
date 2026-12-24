/* The device "store:", which keeps files and directories in the heap. The original is module 48,
   and the names are ours.

   Its paths are like those of ADFS: "$.Dir.File". '@' is the current directory and '^' the one
   outside it. Names can have up to 15 characters, and any "-ext" is only a part of the name. */
#ifndef STORE_DEVICE_H
#define STORE_DEVICE_H

#include "panos.h"

/* Adds the device, with no files. */
result_t StoreDevice_Start(void);

#endif
