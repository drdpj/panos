/* The BBC Micro's sound. (io_sound.c) */
#ifndef IO_SOUND_H
#define IO_SOUND_H

#include "../panos/panos.h"

/* OS_WORD 7: the channel, the loudness, the pitch and the duration, in 2 bytes each. */
void io_sound(const uint8_t *block);
void io_sound_bell(void);
/* Stops a channel, by its number, and forgets what is waiting for it. */
void io_sound_flush(uint32_t number);
/* How many more notes can wait for a channel. */
uint32_t io_sound_room(uint32_t number);
/* The clock's interrupt calls this. */
void io_sound_tick(void);

#endif
