/* What the lib_*.c files share. A procedure of the library called x is lib_x here. Its arguments
   are words in a row. library.c lists them all. */
#ifndef LIBRARY_H
#define LIBRARY_H

#include "../disc/filing.h"
#include "../panos/io.h"
#include "run.h"

enum {
    FILE_READING = 01, /* these are the numbers in Acorn's stdio.h */
    FILE_WRITING = 02,
    FILE_AT_END = 0100,
    FILE_FAILED = 0200,
    NO_CHARACTER = -1,
};

struct library_file *library_file(uint32_t address);

double library_root(double x);
int32_t library_nearest(double x);

uint32_t lib_strlen(const uint32_t *arguments);

/* Where formatted text goes: to a file, or to memory. */
struct output {
    struct library_file *file;
    char *text;
    uint32_t count;
};

void output_put(struct output *output, char c);
/* Writes a text with values in it, as printf does. */
void output_format(struct output *output, const char *format, const uint32_t *values);
/* "format" is e, f or g. Returns the length. */
uint32_t output_real(uint64_t bits, char format, int32_t precision, char *text);

#define LIBRARY_WORDS(X)                                                                           \
    X(abs)                                                                                         \
    X(atoi)                                                                                        \
    X(calloc)                                                                                      \
    X(exit)                                                                                        \
    X(fclose)                                                                                      \
    X(fflush)                                                                                      \
    X(fgetc)                                                                                       \
    X(fgets) X(filbuf) X(flsbuf) X(fopen) X(fprintf) X(fputs) X(fread) X(free) X(freopen)          \
        X(fscanf) X(fseek) X(ftell) X(fwrite) X(getenv) X(gets) X(getw) X(index) X(malloc)         \
            X(monitor) X(perror) X(printf) X(fputc) X(puts) X(putw) X(rand) X(realloc) X(rewind)   \
                X(rindex) X(scanf) X(setbuf) X(sprintf) X(srand) X(sscanf) X(strcat) X(strcmp)     \
                    X(strcpy) X(strncat) X(strncmp) X(strncpy) X(system) X(tolower) X(toupper)     \
                        X(ungetc) X(unlink) X(getchar) X(putchar) X(ceil) X(floor)

#define LIBRARY_REALS(X)                                                                           \
    X(acos)                                                                                        \
    X(asin)                                                                                        \
    X(atan)                                                                                        \
    X(atan2)                                                                                       \
    X(atof)                                                                                        \
    X(cos)                                                                                         \
    X(cosh)                                                                                        \
    X(exp) X(fabs) X(frexp) X(hypot) X(ldexp) X(log) X(log10) X(modf) X(pow) X(sin) X(sinh)        \
        X(sqrt) X(tan) X(tanh)

#define DECLARE_WORD(name) uint32_t lib_##name(const uint32_t *arguments);
#define DECLARE_REAL(name) double lib_##name(const uint32_t *arguments);

LIBRARY_WORDS(DECLARE_WORD)
LIBRARY_REALS(DECLARE_REAL)

#endif
