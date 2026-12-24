/* Random: random numbers. Each program that runs has its own. */
#ifndef RANDOM_H
#define RANDOM_H

#include "panos.h"

uint32_t Random_Random(void);
void Random_SetRandomSeed(uint32_t seed);

/* For Panos itself. The names are ours. */
void Random_Initialise(void);
result_t Random_PushEnvironment(void);
void Random_PopEnvironment(void);

#endif
