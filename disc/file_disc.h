/* A disc that is a file on a FAT disc, such as an image of a hard disc for ADFS. */
#ifndef FILE_DISC_H
#define FILE_DISC_H

#include "fat.h"

enum {
    FILE_DISC_PIECES = 64,
};

struct file_disc {
    struct block_device device; /* first, so that a pointer to one is a pointer to the other */
    struct block_device *under; /* the disc that the file is on */
    /* The file can be in several places on that disc. */
    uint32_t piece_count;

    struct {
        uint32_t sector;
        uint32_t count; /* in sectors */
    } pieces[FILE_DISC_PIECES];
};

/* Finds the file by its path, such as "$.panos/dat". From then on the file is locked, as nothing
   may change where it is. Returns an error if the file isn't there, or is in too many pieces, or
   there are FAT_MOST_KEPT of these already. */
result_t file_disc_open(struct file_disc *disc, struct fat *fat, const char *path);

#endif
