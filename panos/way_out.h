/* A way to leave several procedures at once, like the C library's setjmp and longjmp, which aren't
   here. The compiler has its own for this, but Clang's doesn't work for AArch64, so pi/boot64.S has
   procedures for that. The names are ours.

   WAY_OUT_SET returns 0. After WAY_OUT_TAKE it returns again, but then not 0. The procedure that
   had WAY_OUT_SET must not have returned. */
#ifndef WAY_OUT_H
#define WAY_OUT_H

#include <stdint.h>

#if defined(__aarch64__) && defined(__clang__)

typedef uint64_t way_out_t[13];

int32_t way_out_set(uint64_t *place) __attribute__((returns_twice));
_Noreturn void way_out_take(const uint64_t *place);

#define WAY_OUT_SET(place)  way_out_set(place)
#define WAY_OUT_TAKE(place) way_out_take(place)

#else

typedef void *way_out_t[5];

#define WAY_OUT_SET(place)  __builtin_setjmp(place)
#define WAY_OUT_TAKE(place) __builtin_longjmp(place, 1)

#endif

#endif
